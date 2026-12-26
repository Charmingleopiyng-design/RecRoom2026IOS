#!/usr/bin/env python3
"""Inject an LC_LOAD_DYLIB entry into the RecRoom main executable and place the
dylib in Payload/RecRoom.app/Frameworks/. Does not touch UnityFramework, metadata
or any game data file.

Usage: inject_dylib.py <extracted_ipa_dir> <dylib_path> [--name RecRoomRedirect.dylib]
"""
import argparse
import os
import shutil
import struct
import sys

MH_MAGIC_64 = 0xFEEDFACF
LC_SEGMENT_64 = 0x19
LC_LOAD_DYLIB = 0x0C
LC_CODE_SIGNATURE = 0x1D
LC_ID_DYLIB = 0x0D


def align8(n):
    return (n + 7) & ~7


def parse_commands(data):
    magic, cputype, cpusub, filetype, ncmds, sizeofcmds, flags, reserved = struct.unpack_from("<IiiIIIII", data, 0)
    if magic != MH_MAGIC_64:
        raise SystemExit(f"unsupported Mach-O magic 0x{magic:08x} (expected thin 64-bit little-endian)")
    cmds = []
    off = 32
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", data, off)
        if cmdsize < 8:
            raise SystemExit("invalid load command size")
        cmds.append((off, cmd, cmdsize))
        off += cmdsize
    if off != 32 + sizeofcmds:
        raise SystemExit("load command table size mismatch")
    return ncmds, sizeofcmds, cmds


def min_data_offset(data, cmds):
    """Smallest non-zero file offset referenced by a section (start of real data)."""
    low = len(data)
    for off, cmd, cmdsize in cmds:
        if cmd != LC_SEGMENT_64:
            continue
        nsects = struct.unpack_from("<I", data, off + 64)[0]
        so = off + 72
        for j in range(nsects):
            sec = so + j * 80
            foff = struct.unpack_from("<I", data, sec + 48)[0]
            size = struct.unpack_from("<Q", data, sec + 40)[0]
            if foff and size and foff < low:
                low = foff
    return low


def dylib_command(old_off, cmdsize, name):
    name_bytes = name.encode("utf-8") + b"\0"
    cmdsize = align8(24 + len(name_bytes))
    buf = bytearray(cmdsize)
    struct.pack_into("<IIIIII", buf, 0, LC_LOAD_DYLIB, cmdsize, 24, 0, 0x10000, 0x10000)
    buf[24:24 + len(name_bytes)] = name_bytes
    return bytes(buf)


def inject(app_dir, dylib_path, install_name):
    exe_path = os.path.join(app_dir, "RecRoom")
    if not os.path.isfile(exe_path):
        raise SystemExit(f"main executable not found: {exe_path}")
    with open(exe_path, "rb") as f:
        data = bytearray(f.read())
    ncmds, sizeofcmds, cmds = parse_commands(data)

    for off, cmd, cmdsize in cmds:
        if cmd == LC_LOAD_DYLIB:
            noff = struct.unpack_from("<I", data, off + 8)[0]
            existing = bytes(data[off + noff:off + cmdsize]).split(b"\0", 1)[0].decode("utf-8", "replace")
            if existing == install_name:
                print(f"already injected: {install_name}")
                place_dylib(app_dir, dylib_path, install_name)
                return False

    end = 32 + sizeofcmds
    newcmd = dylib_command(end, 0, install_name)
    first_data = min_data_offset(data, cmds)
    if end + len(newcmd) > first_data:
        raise SystemExit(f"no room for a new load command (cmds end 0x{end:x}, data starts 0x{first_data:x})")

    # Keep LC_CODE_SIGNATURE as the final load command (Apple's linker convention;
    # some signing tools assume it). Insert the new LC_LOAD_DYLIB just before it.
    insert_at = end
    for off, cmd, cmdsize in cmds:
        if cmd == LC_CODE_SIGNATURE:
            insert_at = off
            break
    rel = insert_at - 32
    blob = bytes(data[32:end])
    new_blob = blob[:rel] + newcmd + blob[rel:]
    data[32:32 + len(new_blob)] = new_blob
    struct.pack_into("<II", data, 16, ncmds + 1, sizeofcmds + len(newcmd))
    with open(exe_path, "wb") as f:
        f.write(data)
    print(f"injected {install_name} ({len(newcmd)} bytes) into {exe_path}; ncmds {ncmds} -> {ncmds + 1}")
    place_dylib(app_dir, dylib_path, install_name)
    return True


def place_dylib(app_dir, dylib_path, install_name):
    fw_dir = os.path.join(app_dir, "Frameworks")
    os.makedirs(fw_dir, exist_ok=True)
    dst = os.path.join(fw_dir, os.path.basename(install_name))
    if os.path.abspath(dylib_path) != os.path.abspath(dst):
        shutil.copy2(dylib_path, dst)
    print(f"dylib placed: {dst} ({os.path.getsize(dst)} bytes)")
    # The app-level CodeResources becomes stale once RecRoom is modified. Remove it;
    # sideloading tools (Sideloadly/AltStore/TrollStore) re-sign the bundle.
    sig_dir = os.path.join(app_dir, "_CodeSignature")
    if os.path.isdir(sig_dir):
        shutil.rmtree(sig_dir)
        print("removed stale app _CodeSignature (bundle must be re-signed after patching)")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("extracted_dir", help="directory containing Payload/RecRoom.app")
    ap.add_argument("dylib", help="built RecRoomRedirect.dylib")
    ap.add_argument("--name", default="@rpath/RecRoomRedirect.dylib")
    args = ap.parse_args()
    app_dir = os.path.join(args.extracted_dir, "Payload", "RecRoom.app")
    if not os.path.isdir(app_dir):
        raise SystemExit(f"not an extracted IPA directory: {args.extracted_dir}")
    inject(app_dir, args.dylib, args.name)


if __name__ == "__main__":
    main()
