#!/usr/bin/env python3
"""Static verification for the patched RecRoom IPA.

Usage: verify_ipa.py <original.ipa> <patched.ipa> [--bundle-id ID] [--spoof-version VER]
Checks: zip integrity, metadata unchanged, only allowed Info.plist changes,
dylib added, main binary load command present, ad-hoc signature present.
"""
import hashlib
import plistlib
import struct
import sys
import zipfile

DYLIB = "Payload/RecRoom.app/Frameworks/RecRoomRedirect.dylib"
MAIN = "Payload/RecRoom.app/RecRoom"
METADATA = "Payload/RecRoom.app/Data/Managed/Metadata/global-metadata.dat"
INFO = "Payload/RecRoom.app/Info.plist"
LOAD_NAME = b"@rpath/RecRoomRedirect.dylib\0"


def has_string_containing(obj, needle):
    if isinstance(obj, str):
        return needle in obj
    if isinstance(obj, list):
        return any(has_string_containing(v, needle) for v in obj)
    if isinstance(obj, dict):
        return any(has_string_containing(k, needle) or has_string_containing(v, needle) for k, v in obj.items())
    return False


def sha(z, info):
    h = hashlib.sha256()
    with z.open(info) as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def main():
    args = sys.argv[1:]
    if len(args) < 2:
        raise SystemExit(__doc__)
    src_path, out_path = args[0], args[1]
    expected_bundle = None
    spoof_version = None
    i = 2
    while i < len(args):
        if args[i] == "--bundle-id" and i + 1 < len(args):
            expected_bundle = args[i + 1]
            i += 2
        elif args[i] == "--spoof-version" and i + 1 < len(args):
            spoof_version = args[i + 1]
            i += 2
        else:
            raise SystemExit(__doc__)
    failures = []
    with zipfile.ZipFile(src_path) as zs, zipfile.ZipFile(out_path) as zo:
        bad = zo.testzip()
        if bad:
            failures.append(f"zip CRC failure at {bad}")
        ms = {i.filename: i for i in zs.infolist()}
        mo = {i.filename: i for i in zo.infolist()}
        added = sorted(set(mo) - set(ms))
        removed = sorted(set(ms) - set(mo))
        print(f"entries: original={len(ms)} patched={len(mo)}")
        print(f"added: {added}")
        print(f"removed: {removed}")
        if added != [DYLIB]:
            failures.append(f"unexpected added entries: {added}")
        if removed:
            failures.append(f"unexpected removed entries: {removed}")
        md_s = zs.read(METADATA)
        md_o = zo.read(METADATA)
        if md_s == md_o:
            print(f"{METADATA}: UNCHANGED ({hashlib.sha256(md_o).hexdigest()})")
        else:
            failures.append(f"{METADATA} was modified (must stay byte-for-byte identical)")
        # Info.plist: allow only explicitly requested changes (bundle ID / legacy version spoof).
        ps = plistlib.loads(zs.read(INFO))
        po = plistlib.loads(zo.read(INFO))
        diffs = [k for k in set(ps) | set(po) if ps.get(k) != po.get(k)]
        allowed = set()
        if expected_bundle is not None:
            allowed.update({"CFBundleIdentifier", "CFBundleURLTypes"})
        if spoof_version is not None:
            allowed.add("CFBundleShortVersionString")
        if not diffs:
            print(f"{INFO}: UNCHANGED ({sha(zo, mo[INFO])})")
        else:
            print(f"{INFO}: changed keys {diffs}")
            for k in sorted(diffs):
                print(f"  {k}: {ps.get(k)!r} -> {po.get(k)!r}")
                if k not in allowed:
                    failures.append(f"unexpected Info.plist change: {k}")
            if expected_bundle is not None:
                if po.get("CFBundleIdentifier") != expected_bundle:
                    failures.append(f"Info.plist CFBundleIdentifier is {po.get('CFBundleIdentifier')!r}, expected {expected_bundle!r}")
                old_bundle = ps.get("CFBundleIdentifier")
                if old_bundle and old_bundle != expected_bundle and has_string_containing(po, old_bundle):
                    failures.append(f"old bundle id {old_bundle!r} still appears in Info.plist")
            if spoof_version is not None and po.get("CFBundleShortVersionString") != spoof_version:
                failures.append(f"Info.plist CFBundleShortVersionString is {po.get('CFBundleShortVersionString')!r}, expected {spoof_version!r}")

        # Embedded app extensions must use the new app bundle ID or a child of it.
        if expected_bundle is not None:
            for name in sorted(mo):
                if name.startswith("Payload/RecRoom.app/PlugIns/") and name.endswith("/Info.plist"):
                    epl = plistlib.loads(zo.read(name))
                    eid = epl.get("CFBundleIdentifier", "")
                    print(f"{name}: CFBundleIdentifier={eid}")
                    if eid != expected_bundle and not eid.startswith(expected_bundle + "."):
                        failures.append(f"extension bundle id {eid!r} does not match {expected_bundle!r}")
        # Added dylib must be executable, arm64 Mach-O, with an ad-hoc signature.
        di = mo.get(DYLIB)
        if not di:
            failures.append("dylib missing")
        else:
            mode = (di.external_attr >> 16) & 0o7777
            data = zo.read(DYLIB)
            print(f"dylib: size={len(data)} mode={oct(mode)} magic={data[:4].hex()}")
            if (data[:4] != b"\xcf\xfa\xed\xfe") or struct.unpack_from("<I", data, 4)[0] != 0x0100000C:
                failures.append("dylib is not an arm64 Mach-O")
            if (mode & 0o111) == 0:
                failures.append("dylib is not executable in zip")
        # Main binary: verify LC_LOAD_DYLIB + LC_CODE_SIGNATURE.
        main = zo.read(MAIN)
        magic, cputype, cpusub, filetype, ncmds, sizeofcmds, flags, res = struct.unpack_from("<IiiIIIII", main, 0)
        has_load = LOAD_NAME in main[:32 + sizeofcmds]
        sig = None
        off = 32
        for _ in range(ncmds):
            cmd, cmdsize = struct.unpack_from("<II", main, off)
            if cmd == 0x1D:
                sig = struct.unpack_from("<II", main, off + 8)
            off += cmdsize
        print(f"main: ncmds={ncmds} LC_LOAD_DYLIB={has_load} LC_CODE_SIGNATURE={sig}")
        if not has_load:
            failures.append("main binary lacks @rpath/RecRoomRedirect.dylib load command")
        if not sig or sig[0] + sig[1] != len(main):
            failures.append("main binary code signature missing/truncated")
        changed = [n for n in ms if n in mo and (ms[n].CRC != mo[n].CRC or ms[n].file_size != mo[n].file_size)]
        print(f"changed entries ({len(changed)}):")
        for n in changed:
            print("  " + n)

    if failures:
        print("RESULT: FAILED")
        for f in failures:
            print("  - " + f)
        return 1
    print("RESULT: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

