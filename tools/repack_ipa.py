#!/usr/bin/env python3
"""Repack a modified extracted IPA, preserving the original entry list, order,
timestamps and Unix modes, and adding Frameworks/RecRoomRedirect.dylib.

Usage: repack_ipa.py <source.ipa> <extracted_dir> <output.ipa> [--dylib-name RecRoomRedirect.dylib] [--level 1]
"""
import argparse
import os
import sys
import time
import zipfile


def make_info(orig, name=None, mode=None):
    ni = zipfile.ZipInfo(name or orig.filename, date_time=orig.date_time)
    ni.compress_type = zipfile.ZIP_DEFLATED
    ni.create_system = 3  # Unix, so external_attr modes are honored
    ni.external_attr = orig.external_attr
    if mode is not None:
        ni.external_attr = mode << 16
    ni.internal_attr = orig.internal_attr
    ni.flag_bits = 0x800
    return ni


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("source_ipa")
    ap.add_argument("extracted_dir")
    ap.add_argument("output_ipa")
    ap.add_argument("--dylib-name", default="RecRoomRedirect.dylib")
    ap.add_argument("--level", type=int, default=1)
    args = ap.parse_args()

    extracted = os.path.abspath(args.extracted_dir)
    dylib_rel = f"Payload/RecRoom.app/Frameworks/{args.dylib_name}"
    dylib_path = os.path.join(extracted, dylib_rel.replace("/", os.sep))
    if not os.path.isfile(dylib_path):
        raise SystemExit(f"missing dylib in extracted tree: {dylib_path}")

    out_path = os.path.abspath(args.output_ipa)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    tmp_path = out_path + ".tmp"
    if os.path.exists(tmp_path):
        os.remove(tmp_path)

    started = time.time()
    count = 0
    total = 0
    with zipfile.ZipFile(args.source_ipa, "r") as zin:
        infos = zin.infolist()
        total = len(infos)
        with zipfile.ZipFile(tmp_path, "w", allowZip64=True, compresslevel=args.level) as zout:
            zout.comment = zin.comment
            wrote_dylib = False
            for idx, zi in enumerate(infos):
                name = zi.filename
                dst = os.path.join(extracted, name.replace("/", os.sep))
                if zi.is_dir():
                    ni = make_info(zi)
                    ni.external_attr = zi.external_attr
                    zout.writestr(ni, b"", compress_type=zipfile.ZIP_STORED)
                else:
                    if not os.path.isfile(dst):
                        raise SystemExit(f"missing extracted file: {dst}")
                    with open(dst, "rb") as f:
                        data = f.read()
                    ni = make_info(zi)
                    # Keep original modes, but make sure Mach-O executables/dylibs are 0755.
                    mode = (zi.external_attr >> 16) & 0xFFFF
                    if name in (
                        "Payload/RecRoom.app/RecRoom",
                        "Payload/RecRoom.app/PlugIns/NotificationServiceExtension.appex/NotificationServiceExtension",
                    ):
                        mode = 0o100755
                    ni.external_attr = mode << 16
                    zout.writestr(ni, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=args.level)
                count += 1
                if count % 250 == 0:
                    print(f"  packed {count}/{total} entries ({time.time() - started:.0f}s)", flush=True)

            # Add the new dylib as an executable (0755) entry.
            with open(dylib_path, "rb") as f:
                dylib_data = f.read()
            ni = zipfile.ZipInfo(dylib_rel, date_time=(2026, 1, 1, 0, 0, 0))
            ni.compress_type = zipfile.ZIP_DEFLATED
            ni.create_system = 3
            ni.external_attr = 0o100755 << 16
            ni.flag_bits = 0x800
            zout.writestr(ni, dylib_data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=args.level)
            wrote_dylib = True

    if os.path.exists(out_path):
        os.remove(out_path)
    os.replace(tmp_path, out_path)
    print(f"wrote {out_path}: {os.path.getsize(out_path):,} bytes, {count} original entries + dylib={wrote_dylib}, {time.time() - started:.0f}s")


if __name__ == "__main__":
    main()
