# Verification

## Artifacts

| Artifact | Size | SHA-256 |
| --- | --- | --- |
| Patched IPA v8 `C:\Users\charm\Downloads\RecFlare-RecRoomBeta-2026020501-v8.ipa` | 1,497,001,160 | `ca5cf8f65fb0f478a5d41f9e1f1789908abc2ba90d389b038f09bfa19ee32dd9` |
| Built dylib `build\RecFlareRedirect.dylib` (v8, before zsign) | 88,544 | `6d73f0b351ebec11965fd33ce01b7e55ab87b747b89f15dbdae9aaa0d3ffefc2` |
| Dylib inside signed IPA | 124,560 | re-signed copy of the above |

v1-v7 are superseded and were deleted.

- Crash 1 (v1/v2, no log): the dylib imported `_dispatch_get_main_queue` as a function and `___clear_cache`; neither is exported by iOS libSystem, so dyld aborted while loading `RecFlareRedirect.dylib` before any constructor or logging ran. Fixed in v3 by importing `__dispatch_main_q` and removing the icache call; all imports now resolve in iOS 14.5 and 18.2 SDK `.tbd` tables.
- Crash 2 (v3): the user's Breakpad minidump showed the crashing thread was the dylib worker. Call chain: `RecFlareRedirect.dylib+0x5b18` (inside `startup_worker`, return from the `api_domain_get` call) -> `UnityFramework+0x1c5068` (`il2cpp_domain_get` export tail target) -> `+0x1a4d44` -> `+0x1a50d4` -> `+0x1e3064` -> fault at `ldrh w8, [x0,#0x135]` with `x0=0` and `x8=0x135`. Calling exported `il2cpp_domain_get()` before `il2cpp_init` completed lazily entered class initialization with a NULL class pointer. v4+ waits 8 seconds with zero IL2CPP API calls, then resolves the API, attaches, waits 0.6s, and installs hooks.
- v4 device log: IL2CPP resolved, fields were `Uri=+0x10 TargetUri=+0x20`, both targets were found, but `DobbyHook` returned `-1` for both functions, so only the weak fallbacks ran and the server stayed `ns.rec.net` (in-game error).
- v5 replaces Dobby with a self-contained ARM64 hook: 4-instruction non-PC-relative prologues are copied into a trampoline page from `mach_vm_allocate` and target entries are overwritten with `ldr x16,#8; br x16; .quad hook`. Device log: `mach_vm_allocate ok`, `trampoline RX ok`, then `vm_protect RX restore kr=2` for both functions. `VM_PROT_COPY` with RW sets the COW page max protection to RW on newer xnu, so RX restore is rejected and the target pages remain non-executable; that caused the later loading-screen crash.
- v6 patches via page replacement: allocate a fresh page, copy the original target text page, apply the 16-byte patch there, protect it RX, then `mach_vm_remap(VM_FLAGS_OVERWRITE|FIXED)` over the target page and deallocate the source. Device log: `SendRequest remap overwrite kr=2` and `RWX COW vm_protect kr=2` — this iOS build rejects both; the original pages stayed untouched (so no loading-screen crash from text patching, but the redirect still was not active).
- v7 device log: `Literal: slot resolved -> ns.recflare.net` and `TLS: verifyer -> AlwaysValidVerifyer` succeeded, but the literal was already resolved/cached before the 8-second worker ran; runtime text patching still failed (`remap overwrite kr=2`, `mmap MAP_FIXED errno=13`, `set_max probe r2=2`, `RWX COW kr=2`).
- v8 pre-patches the two entry points offline in `UnityFramework` before zsign (see `tools/static_hook_patch.py`):
  - `0x106e6928` (SendRequest): `adrp x16, #0x17fb3000; ldr x16,[x16]; br x16; nop`
  - `0x106dbb74` (NotifyServerCertificate): `adrp x16, #0x17fb3000; ldr x16,[x16,#8]; br x16; nop`
  - Slots `0x17fb3000`/`0x17fb3008` sit in zero-filled `__DATA` padding after `__common` (ends `0x17fb2400`, segment ends `0x17fb4000`), filled at dylib startup with hook addresses; original prologue instructions are executed by trampolines in an anonymous RX page.
  - Worker polls `0x1767B610` with plain reads until it transitions from encoded `0xA0022B35` to a pointer, then resolves/attaches immediately instead of waiting 8 seconds; the first SendRequest hook call waits up to 2 seconds for `g_hook_ready` so the initial request is not missed.
  - `global-metadata.dat` and `Info.plist` hashes remain unchanged; `UnityFramework` code bytes now intentionally include the two static entry stubs and are re-signed by zsign. Signed dylib imports 37 symbols, zero Dobby/libc++/missing-symbol issues.

## Source identity

- Bundle: `com.AgainstGravity.RecRoomBeta`, version `2026020501`, build `3649121`, Unity `6000.0.27f1`.
- Original IPA: `2026020501 - com.AgainstGravity.RecRoomBeta (882214758).ipa`.
- `Data/Managed/Metadata/global-metadata.dat` SHA-256 before/after: `2fb110a03b612bac58d8a1b740cc51b26ee086f1e35a16ea14be0e08e5a74b87` (unchanged).
- `Info.plist` SHA-256 before/after: `dc9ac92d763da4fe42b0aaff60c3fc91825c32898d08a893c7626be478b0cf91` (unchanged).

## Hook evidence from the target IPA

Resolved with the exported IL2CPP runtime API at runtime; static cross-check from a canonicalised analysis-only copy of metadata (never packaged):

- `BestHTTP.HTTPManager.SendRequest(BestHTTP.HTTPRequest request)` native body at file offset `0x106e6928`, first 16 bytes:
  `ff 83 01 d1 f6 57 03 a9 f4 4f 04 a9 fd 7b 05 a9`.
- `Org.BouncyCastle.Crypto.Tls.LegacyTlsAuthentication.NotifyServerCertificate(Certificate)` native body at `0x106dbb74`, first 16 bytes:
  `f6 57 bd a9 f4 4f 01 a9 fd 7b 02 a9 fd 83 00 91`.
- `HTTPRequest.<Uri>k__BackingField` offset `0x10`; `LegacyTlsAuthentication.TargetUri` offset `0x20` (also resolved at runtime with `il2cpp_field_get_offset`).
- Both prologues are unchanged in the final signed `UnityFramework`.

## Fallback import table

`UnityFramework` `__DATA_CONST,__got` (section type `S_NON_LAZY_SYMBOL_POINTERS`, 0x7320 bytes) resolves all five fallback imports:

- `_getaddrinfo`, `_gethostbyname`
- `_SecTrustEvaluateWithError`, `_SecTrustEvaluate`, `_SecTrustGetTrustResult`

## URL rewrite unit tests

`tests/test_url_rewrite.c` compiled with `zig cc` and run natively; all cases pass, including:
exact `ns.rec.net`, trailing path/query/fragment, ports, uppercase host/scheme, `*.ns.rec.net` subdomains, lookalike hosts rejected, userinfo rejected, `http`/`https`/`ws`/`wss`, no double rewrite of `ns.recflare.net`, small-buffer rejection.

## Patched IPA checks

`python tools/verify_ipa.py <original.ipa> <patched.ipa>` result: **PASS**

- Zip CRC check across all entries: no errors.
- Entries: original 3463, patched 3464 (`+ Payload/RecRoom.app/Frameworks/RecFlareRedirect.dylib`); no entries removed.
- Dylib: arm64 Mach-O (`MH_MAGIC_64`, `CPU_TYPE_ARM64`), zip mode `0755`, min iOS 14.0.
- Main executable: `ncmds=28` (was 27), contains `@rpath/RecFlareRedirect.dylib`; `LC_CODE_SIGNATURE` at `(66368, 21184)` exactly covers the 87,552-byte file.
- Metadata and Info.plist hashes unchanged.
- Changed entries are limited to `RecRoom`, the new dylib, and zsign's re-signed nested frameworks / CodeResources (15 files total; see `verify-output.txt`).

Full v6 verifier output: `docs/verify-output-v6.txt` (older outputs kept alongside for history).

## Not verified here

No iOS device was available for a live launch. The console/log lines `Hook OK: HTTPManager.SendRequest`, `Hook OK: TLS certificate bypass`, and `Redirect[BestHTTP] ns.rec.net -> ns.recflare.net` are the expected confirmation on first launch.
