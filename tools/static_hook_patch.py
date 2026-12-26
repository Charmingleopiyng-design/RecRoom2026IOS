#!/usr/bin/env python3
"""Offline entry-patch + signed trampolines for UnityFramework (Rec Room Beta iOS).

Supports:
  20250718  build 2025071801
  20260205  build 2026020501
  20260305  build 2026030501
  20260323  build 2026032301

The first 16 bytes of BestHTTP.HTTPManager.SendRequest(HTTPRequest) and
Org.BouncyCastle.Crypto.Tls.LegacyTlsAuthentication.NotifyServerCertificate are
replaced with a stub:

    adrp x16, page(slot)
    ldr  x16, [x16, #off]
    br   x16
    nop

The slot (8 bytes in zero-filled __DATA padding) is filled by
RecRoomRedirect.dylib at startup with the hook address. Original prologue
instructions are executed by trampolines written into zero-filled executable
padding at the end of __TEXT (signed by zsign afterwards); each trampoline ends
with a PC-relative branch back to entry+16, so it is ASLR-slide independent.

This changes only UnityFramework bytes inside the IPA; global-metadata.dat and
all assets remain untouched. Run before zsign/re-signing.

Usage: static_hook_patch.py <path/to/UnityFramework> [--build 20260205|20260305]
"""
import argparse
import sys

PROFILES = {
    "20250718": {
        "send": 0xC1DF870,
        "tls": 0xC1D57E0,
        "tm_send": 0x12045000,
        "tm_tls": 0x12045020,
        "send_stub": "30e00390100247f900021fd61f2003d5",
        "tls_stub": "70e003d0100647f900021fd61f2003d5",
        "send_tramp": "ff8301d1f65703a9f44f04a9fd7b05a91c6a86161f2003d51f2003d51f2003d5",
        "tls_tramp": "f657bda9f44f01a9fd7b02a9fd830091f04186161f2003d51f2003d51f2003d5",
    },
    "20260205": {
        "send": 0x106E6928,
        "tls": 0x106DBB74,
        "tm_send": 0x15F2D000,
        "tm_tls": 0x15F2D020,
        "send_stub": "70c603b0100240f900021fd61f2003d5",
        "tls_stub": "d0c60390100640f900021fd61f2003d5",
        "send_tramp": "ff8301d1f65703a9f44f04a9fd7b05a94ae69e161f2003d51f2003d51f2003d5",
        "tls_tramp": "f657bda9f44f01a9fd7b02a9fd830091d5ba9e161f2003d51f2003d51f2003d5",
    },
    "20260305": {
        "send": 0x10719D5C,
        "tls": 0x1070F0A4,
        "tm_send": 0x15F9D000,
        "tm_tls": 0x15F9D020,
        "send_stub": "70c903d0100246f900021fd61f2003d5",
        "tls_stub": "d0c90390100646f900021fd61f2003d5",
        "send_tramp": "ff8301d1f65703a9f44f04a9fd7b05a957f39d161f2003d51f2003d51f2003d5",
        "tls_tramp": "f657bda9f44f01a9fd7b02a9fd83009121c89d161f2003d51f2003d51f2003d5",
    },
    "20260323": {
        "send": 0x1071FF10,
        "tls": 0x10713C70,
        "tm_send": 0x15FA5000,
        "tm_tls": 0x15FA5020,
        "send_stub": "b0c90390100246f900021fd61f2003d5",
        "tls_stub": "10ca0390100646f900021fd61f2003d5",
        "send_tramp": "ff8301d1f65703a9f44f04a9fd7b05a9c4eb9d161f2003d51f2003d51f2003d5",
        "tls_tramp": "f657bda9f44f01a9fd7b02a9fd83009114bb9d161f2003d51f2003d51f2003d5",
        "extra": [
            {
                "name": "TachyonParseEndpoint",
                "entry": 0x1132C4C0,
                "orig": "ff0301d1f65701a9f44f02a9fd7b03a9",
                "stub": "306903f0100a46f900021fd61f2003d5",
                "tm": 0x15FA5040,
                "tramp": "ff0301d1f65701a9f44f02a9fd7b03a9201dce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonTransportFailure",
                "entry": 0x1132BEB4,
                "orig": "f657bda9f44f01a9fd7b02a9fd830091",
                "stub": "50690390100e46f900021fd61f2003d5",
                "tm": 0x15FA5060,
                "tramp": "f657bda9f44f01a9fd7b02a9fd830091951bce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonConnected",
                "entry": 0x1132B384,
                "orig": "ffc301d1f85f03a9f65704a9f44f05a9",
                "stub": "50690390101246f900021fd61f2003d5",
                "tm": 0x15FA5080,
                "tramp": "ffc301d1f85f03a9f65704a9f44f05a9c118ce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonDisconnected",
                "entry": 0x1132AD8C,
                "orig": "f657bda9f44f01a9fd7b02a9fd830091",
                "stub": "506903b0101646f900021fd61f2003d5",
                "tm": 0x15FA50A0,
                "tramp": "f657bda9f44f01a9fd7b02a9fd8300913b17ce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonCtor",
                "entry": 0x1132A284,
                "orig": "fa67bba9f85f01a9f65702a9f44f03a9",
                "stub": "506903b0101a46f900021fd61f2003d5",
                "tm": 0x15FA50C0,
                "tramp": "fa67bba9f85f01a9f65702a9f44f03a97114ce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonSetupTransport",
                "entry": 0x1132C608,
                "orig": "ffc301d1fc6f01a9fa6702a9f85f03a9",
                "stub": "306903f0102246f900021fd61f2003d5",
                "tm": 0x15FA5100,
                "tramp": "ffc301d1fc6f01a9fa6702a9f85f03a9421dce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonStopped",
                "entry": 0x1132B0C0,
                "orig": "f657bda9f44f01a9fd7b02a9fd830091",
                "stub": "50690390102646f900021fd61f2003d5",
                "tm": 0x15FA5120,
                "tramp": "f657bda9f44f01a9fd7b02a9fd830091e817ce161f2003d51f2003d51f2003d5",
            },
            {
                "name": "TachyonFailCtor",
                "entry": 0x1132E3FC,
                "orig": "f85fbca9f65701a9f44f02a9fd7b03a9",
                "stub": "306903b0102a46f900021fd61f2003d5",
                "tm": 0x15FA5140,
                "tramp": "f85fbca9f65701a9f44f02a9fd7b03a9af24ce161f2003d51f2003d51f2003d5",
            },
        ],
    },
}

SEND_PROLOGUE = bytes.fromhex("ff8301d1f65703a9f44f04a9fd7b05a9")
TLS_PROLOGUE = bytes.fromhex("f657bda9f44f01a9fd7b02a9fd830091")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("unityframework")
    ap.add_argument("--build", choices=sorted(PROFILES), default="20260205")
    args = ap.parse_args()
    prof = PROFILES[args.build]
    data = bytearray(open(args.unityframework, "rb").read())
    jobs = [
        ("SendRequest", prof["send"], SEND_PROLOGUE, prof["send_stub"], prof["tm_send"], prof["send_tramp"]),
        ("NotifyServerCertificate", prof["tls"], TLS_PROLOGUE, prof["tls_stub"], prof["tm_tls"], prof["tls_tramp"]),
    ]
    for e in prof.get("extra", []):
        jobs.append((e["name"], e["entry"], bytes.fromhex(e["orig"]), e["stub"], e["tm"], e["tramp"]))
    for name, off, orig, patch_hex, tm_off, tramp_hex in jobs:
        patch = bytes.fromhex(patch_hex)
        tramp = bytes.fromhex(tramp_hex)
        cur = bytes(data[off:off + 16])
        if cur == patch:
            print(f"{name}: already statically patched at 0x{off:x}")
        else:
            if cur != orig:
                raise SystemExit(f"{name}: unexpected bytes at 0x{off:x}: {cur.hex()} (expected {orig.hex()})")
            data[off:off + 16] = patch
            print(f"{name}: statically patched at 0x{off:x}")
        cur_t = bytes(data[tm_off:tm_off + len(tramp)])
        if cur_t == tramp:
            print(f"{name} trampoline: already present at 0x{tm_off:x}")
        else:
            if any(cur_t):
                raise SystemExit(f"{name} trampoline: padding at 0x{tm_off:x} is not empty: {cur_t.hex()}")
            data[tm_off:tm_off + len(tramp)] = tramp
            print(f"{name} trampoline: written at 0x{tm_off:x}")
    with open(args.unityframework, "wb") as f:
        f.write(data)
    print(f"UnityFramework {args.build} static entry patch complete; metadata/assets untouched")


if __name__ == "__main__":
    main()
