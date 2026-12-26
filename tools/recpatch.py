#!/usr/bin/env python3
"""RecRoom iOS IPA patcher orchestrator.

Usage:
  recpatch.py <2025|2026> <ipa> <name-server> <photon-host|-> <tachyon-xml|-> [bundle-id|-]
"""
import hashlib
import os
import plistlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

BASE = Path(__file__).resolve().parent


def find_file(name: str) -> Path:
    for candidate in (BASE / name, BASE / "tools" / name, BASE / "src" / name, BASE.parent / name, BASE.parent / "tools" / name, BASE.parent / "src" / name):
        if candidate.exists():
            return candidate
    raise FileNotFoundError(f"missing asset: {name}")


PROFILES = {
    "2026": {
        "label": "2026 (2026032301)",
        "version": "2026032301",
        "version_prefix": "20260323",
        "static_build": "20260323",
        "macro": "RR_BUILD_20260323",
        "tachyon": True,
        "photon": False,
    },
    "2025": {
        "label": "2025 (2025071801)",
        "version": "2025071801",
        "version_prefix": "20250718",
        "static_build": "20250718",
        "macro": "RR_BUILD_20250718",
        "tachyon": False,
        "photon": True,
    },
}


def fail(msg: str):
    print(f"\nERROR: {msg}", flush=True)
    raise SystemExit(1)


def normalize_server(value: str, what: str, allow_port: bool = True) -> str:
    s = (value or "").strip().strip('"').strip("'")
    if not s:
        return ""
    if "://" in s:
        s = s.split("://", 1)[1]
    s = s.split("/", 1)[0].strip()
    if any(c in s for c in " \t\r\n'\"<>\\@?"):
        fail(f"invalid {what}: {value!r}")
    if ":" in s and not allow_port:
        fail(f"{what} must be a hostname without a port: {value!r}")
    if not s or len(s) > 200:
        fail(f"invalid {what}: {value!r}")
    return s.lower()


def server_domain(host: str) -> str:
    h = host.split(":", 1)[0].strip(".")
    if not h:
        return ""
    labels = h.split(".")
    if len(labels) > 2:
        return ".".join(labels[1:])
    return h


def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


# Current RecFlare 2026 Tachyon public key. Used when no custom key is supplied
# (pressing Enter at the Tachyon prompt); a pasted key still overrides it.
DEFAULT_TACHYON_KEY_2026 = (
    "<RSAKeyValue><Modulus>nu7lFZqLX+siEI2U8/JihESmm4JrBVLsCHdS8NoAipq2NdJqVouOHQoxtFfJTG6u/+kx4wocnsQ1Ydk5AISyy0GQeweQOTLKlkXsR6on/DL7LqKWxWp3M+MG4kkyZROWh2OELCAudC902p8VSaXmEyH8i1Sid9YiKe0FaNsyzWE=</Modulus><Exponent>AQAB</Exponent></RSAKeyValue>"
)


def clean_tachyon(value: str) -> str:
    s = (value or "").strip().strip('"').strip("'")
    if not s or s == "-":
        return ""
    s = "".join(s.split())
    if not (s.startswith("<RSAKeyValue>") and s.endswith("</RSAKeyValue>")):
        fail("Tachyon key must be one-line .NET <RSAKeyValue> XML")
    if "<Modulus>" not in s or "<Exponent>" not in s:
        fail("Tachyon key must contain Modulus and Exponent")
    for bad in ("<D>", "<P>", "<Q>", "<DP>", "<DQ>", "<InverseQ>"):
        if bad in s:
            fail("Tachyon key must be a PUBLIC key only (private fields found)")
    if len(s) > 4000:
        fail("Tachyon key is too long")
    return s


def clean_bundle_id(value: str) -> str:
    s = (value or "").strip().strip('"').strip("'")
    if not s or s == "-":
        return ""
    if len(s) > 155 or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.-]*", s) or "." not in s:
        fail(f"invalid bundle id: {value!r} (expected reverse-DNS like com.example.app)")
    if ".." in s or s.startswith(".") or s.endswith("."):
        fail(f"invalid bundle id: {value!r}")
    return s


def _replace_in_obj(obj, old: str, new: str):
    if isinstance(obj, str):
        return obj.replace(old, new), (old in obj)
    if isinstance(obj, list):
        changed = False
        out = []
        for v in obj:
            nv, c = _replace_in_obj(v, old, new)
            out.append(nv)
            changed = changed or c
        return out, changed
    if isinstance(obj, dict):
        changed = False
        out = {}
        for k, v in obj.items():
            nk = k.replace(old, new) if isinstance(k, str) else k
            if nk != k:
                changed = True
            nv, c = _replace_in_obj(v, old, new)
            out[nk] = nv
            changed = changed or c
        return out, changed
    return obj, False


def replace_bundle_references(app: Path, old_bundle: str, new_bundle: str):
    """Replace every occurrence of the old bundle ID across the app bundle.

    Plists are rewritten as plists, text/JSON gets a normal string replace,
    and fixed-layout binaries/assets are patched in place with NUL/space
    padding so file sizes and serialized lengths do not change.
    """
    old_b = old_bundle.encode("utf-8")
    new_b = new_bundle.encode("utf-8")
    if not old_b or old_b == new_b:
        return
    total_files = 0
    total_hits = 0

    # Plists (main Info.plist, extension Info.plist, GoogleService-Info.plist, ...)
    for p in sorted(app.rglob("*.plist")):
        if not p.is_file():
            continue
        data = p.read_bytes()
        if old_b not in data:
            continue
        try:
            obj = plistlib.loads(data)
        except Exception:
            continue
        new_obj, changed = _replace_in_obj(obj, old_bundle, new_bundle)
        if changed:
            fmt = plistlib.FMT_BINARY if data.startswith(b"bplist00") else plistlib.FMT_XML
            p.write_bytes(plistlib.dumps(new_obj, fmt=fmt, sort_keys=False))
            total_files += 1
            total_hits += 1
            print(f"      bundle refs: {p.relative_to(app)}", flush=True)

    # Text-like files (exact replace; length is allowed to change).
    text_exts = {".json", ".txt", ".xml", ".strings", ".conf", ".cfg", ".ini"}
    for p in sorted(app.rglob("*")):
        if not p.is_file() or p.suffix.lower() == ".plist":
            continue
        if p.suffix.lower() not in text_exts:
            continue
        data = p.read_bytes()
        if old_b not in data:
            continue
        count = data.count(old_b)
        p.write_bytes(data.replace(old_b, new_b))
        total_files += 1
        total_hits += count
        print(f"      bundle refs: {p.relative_to(app)} ({count})", flush=True)

    # Fixed-layout binaries and Unity assets (same-size padded replace).
    for p in sorted(app.rglob("*")):
        if not p.is_file():
            continue
        ext = p.suffix.lower()
        if ext == ".plist" or ext in text_exts:
            continue
        data = p.read_bytes()
        if old_b not in data:
            continue
        count = data.count(old_b)
        if len(new_b) > len(old_b):
            fail(f"new bundle id is longer than {old_bundle!r}, cannot patch in place: {p.relative_to(app)}")
        pad_char = b" " if ext in {".assets", ".ress", ".resource"} else b"\x00"
        pad = pad_char * (len(old_b) - len(new_b))
        p.write_bytes(data.replace(old_b, new_b + pad))
        total_files += 1
        total_hits += count
        print(f"      bundle refs: {p.relative_to(app)} ({count})", flush=True)

    # Verify nothing old remains anywhere in the bundle.
    remaining = []
    for p in app.rglob("*"):
        if p.is_file():
            try:
                if old_b in p.read_bytes():
                    remaining.append(str(p.relative_to(app)))
            except Exception:
                pass
    if remaining:
        fail("old bundle id still remains in: " + ", ".join(remaining[:10]))
    print(f"      bundle references replaced: {total_files} files, {total_hits} hits", flush=True)


def find_encrypted_macho(app: Path):
    encrypted = []
    for p in sorted(app.rglob("*")):
        if not p.is_file():
            continue
        try:
            with open(p, "rb") as f:
                hdr = f.read(32)
                if len(hdr) < 32 or hdr[:4] != b"\xcf\xfa\xed\xfe":
                    continue
                _, _, _, _, ncmds, sizeofcmds, _, _ = struct.unpack_from("<IiiIIIII", hdr, 0)
                f.seek(0)
                data = f.read(32 + sizeofcmds)
            off = 32
            for _ in range(ncmds):
                if off + 8 > len(data):
                    break
                cmd, cmdsize = struct.unpack_from("<II", data, off)
                if cmdsize < 8:
                    break
                if cmd in (0x21, 0x2C) and off + 20 <= len(data):
                    _, _, cryptid = struct.unpack_from("<III", data, off + 8)
                    if cryptid != 0:
                        encrypted.append((str(p.relative_to(app)), cryptid))
                        break
                off += cmdsize
        except Exception:
            continue
    return encrypted


def read_ipa_info(ipa: Path) -> dict:
    try:
        with zipfile.ZipFile(ipa) as z:
            names = set(z.namelist())
            if "Payload/RecRoom.app/Info.plist" not in names:
                fail("not a Rec Room IPA (missing Payload/RecRoom.app/Info.plist)")
            if "Payload/RecRoom.app/Frameworks/RecRoomRedirect.dylib" in names:
                fail("this IPA already contains RecRoomRedirect.dylib; use the original IPA")
            return plistlib.loads(z.read("Payload/RecRoom.app/Info.plist"))
    except zipfile.BadZipFile:
        fail(f"not a valid zip/IPA: {ipa}")


def run(cmd, cwd=None):
    print("+ " + " ".join(str(c) for c in cmd), flush=True)
    r = subprocess.run([str(c) for c in cmd], cwd=str(cwd) if cwd else None)
    if r.returncode != 0:
        fail(f"command failed ({r.returncode}): {cmd[0]}")


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def find_clang() -> str:
    candidates = []
    if os.environ.get("CLANG"):
        candidates.append(os.environ["CLANG"])
    candidates.append(r"C:\Program Files\LLVM\bin\clang.exe")
    candidates.append(shutil.which("clang") or "")
    for c in candidates:
        if c and Path(c).exists():
            return c
    fail("clang.exe not found (install LLVM or set CLANG)")


def main():
    if len(sys.argv) not in (6, 7):
        print(__doc__)
        return 2
    build_key = sys.argv[1].strip().lower()
    if build_key not in PROFILES:
        fail("build must be 2025 or 2026")
    prof = PROFILES[build_key]

    ipa = Path(sys.argv[2].strip().strip('"').strip("'")).expanduser().resolve()
    if not ipa.is_file():
        fail(f"IPA not found: {ipa}")

    name_host = normalize_server(sys.argv[3], "name server")
    if not name_host:
        fail("name server is required (e.g. ns.example.com)")
    target_domain = server_domain(name_host)
    if not target_domain:
        fail("could not derive domain from name server")

    photon_host = normalize_server(sys.argv[4], "photon host", allow_port=False)
    tachyon_raw = sys.argv[5]
    tachyon_xml = ""
    tachyon_label = "(unchanged)"
    if prof["tachyon"]:
        if tachyon_raw.strip() and tachyon_raw.strip() != "-":
            tachyon_xml = clean_tachyon(tachyon_raw)
            tachyon_label = "custom public key"
        else:
            tachyon_xml = clean_tachyon(DEFAULT_TACHYON_KEY_2026)
            tachyon_label = "default RecFlare public key"
    elif tachyon_raw.strip() and tachyon_raw.strip() != "-":
        print("Note: 2025 build does not use the Tachyon key override; ignoring supplied key.", flush=True)
    bundle_id = clean_bundle_id(sys.argv[6]) if len(sys.argv) == 7 else ""

    print(f"\nRecPatch: {prof['label']}", flush=True)
    print(f"  IPA:         {ipa}", flush=True)
    print(f"  Name server: {name_host} (domain {target_domain})", flush=True)
    print(f"  Photon:      {photon_host or '(unchanged)'}", flush=True)
    print(f"  Tachyon:     {tachyon_label}", flush=True)
    print(f"  Bundle ID:   {bundle_id or '(unchanged)'}", flush=True)

    info = read_ipa_info(ipa)
    ver = str(info.get("CFBundleShortVersionString", ""))
    if not ver.startswith(prof["version_prefix"]):
        fail(f"selected {prof['label']} but IPA version is {ver!r}")

    clang = find_clang()
    zsign = find_file("zsign.exe")
    static_patch = find_file("static_hook_patch.py")
    inject = find_file("inject_dylib.py")
    repack = find_file("repack_ipa.py")
    verify = find_file("verify_ipa.py")
    source = find_file("RecRoomRedirect.c")
    src_dir = source.parent

    work = Path(tempfile.mkdtemp(prefix=f"recpatch_{build_key}_", dir=os.environ.get("TEMP") or None))
    extracted = work / "extracted"
    print(f"\n[1/7] Extracting IPA...", flush=True)
    t0 = time.time()
    with zipfile.ZipFile(ipa) as z:
        z.extractall(extracted)
    print(f"      extracted in {time.time()-t0:.1f}s", flush=True)

    app = extracted / "Payload" / "RecRoom.app"
    uf = app / "Frameworks" / "UnityFramework.framework" / "UnityFramework"
    if not uf.is_file():
        fail("UnityFramework not found in extracted IPA")

    encrypted = find_encrypted_macho(app)
    if encrypted:
        names = ", ".join(name for name, _ in encrypted[:8])
        fail("source IPA has FairPlay-encrypted Mach-O binaries and will crash when sideloaded: "
             f"{names}. Use a fully decrypted IPA (cryptid 0 on every binary).")

    if bundle_id:
        old_bid = str(info.get("CFBundleIdentifier", "")) or "com.AgainstGravity.RecRoomBeta"
        if old_bid == bundle_id:
            print(f"      bundle id already {bundle_id}; nothing to replace", flush=True)
        else:
            print(f"      bundle id: {old_bid} -> {bundle_id}", flush=True)
            replace_bundle_references(app, old_bid, bundle_id)

    print(f"\n[2/7] Patching UnityFramework static entry hooks ({prof['static_build']})...", flush=True)
    run([sys.executable, static_patch, uf, "--build", prof["static_build"]], cwd=work)

    print(f"\n[3/7] Compiling RecRoomRedirect.dylib...", flush=True)
    cfg = work / "rr_config.h"
    lines = [
        "#ifndef RR_PATCH_CONFIG_H",
        "#define RR_PATCH_CONFIG_H",
        f'#define RR_TARGET_HOST "{c_escape(name_host)}"',
        f'#define RR_TARGET_DOMAIN "{c_escape(target_domain)}"',
        f'#define RR_PHOTON_HOST "{c_escape(photon_host)}"',
    ]
    if tachyon_xml:
        lines.append(f'#define RR_TACHYON_PUBLIC_KEY_XML "{c_escape(tachyon_xml)}"')
    lines.append("#endif")
    cfg.write_text("\n".join(lines) + "\n", encoding="utf-8")

    dylib = work / "RecRoomRedirect.dylib"
    cmd = [
        clang,
        "-target", "arm64-apple-ios14.0",
        "-O2", "-fblocks", "-fno-strict-aliasing",
        "-dynamiclib", "-fuse-ld=lld", "-nostdlib",
        "-include", cfg,
        f"-D{prof['macro']}",
        "-DRR_VERSION_SPOOF=0",
        "-Wl,-undefined,dynamic_lookup",
        "-Wl,-install_name,@rpath/RecRoomRedirect.dylib",
        "-Wl,-adhoc_codesign",
        "-Wall", "-Wextra",
        "-Wno-unused-parameter", "-Wno-unused-function",
        "-Wno-unused-const-variable", "-Wno-cast-function-type-mismatch",
        "-I", src_dir,
        "-o", dylib,
        source,
    ]
    run(cmd, cwd=work)

    print(f"\n[4/7] Injecting dylib into RecRoom main binary...", flush=True)
    run([sys.executable, inject, extracted, dylib], cwd=work)

    print(f"\n[5/7] Signing app with zsign...", flush=True)
    run([zsign, "-a", "-f", extracted / "Payload"], cwd=work)

    print(f"\n[6/7] Repacking IPA...", flush=True)
    label_host = name_host.replace(":", "_")
    out = ipa.parent / f"RecRoom-RecRoomBeta-{prof['version']}-{label_host}.ipa"
    if out.exists():
        print(f"      replacing {out}", flush=True)
        out.unlink()
    run([sys.executable, repack, ipa, extracted, out, "--level", "1"], cwd=work)

    print(f"\n[7/7] Verifying IPA...", flush=True)
    verify_cmd = [sys.executable, verify, ipa, out]
    if bundle_id:
        verify_cmd += ["--bundle-id", bundle_id]
    run(verify_cmd, cwd=work)

    size = out.stat().st_size
    digest = sha256(out)
    print(f"\nDONE\n  {out}\n  size:   {size} bytes\n  sha256: {digest}", flush=True)

    try:
        shutil.rmtree(work, ignore_errors=True)
    except Exception:
        pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
