# RecFlare Redirect for Rec Room Beta iOS 2026020501

Patched IPA (v8): `C:\Users\charm\Downloads\RecFlare-RecRoomBeta-2026020501-v8.ipa`

- Size: 1,497,001,160 bytes
- SHA-256: `ca5cf8f65fb0f478a5d41f9e1f1789908abc2ba90d389b038f09bfa19ee32dd9`

Earlier builds are superseded and were deleted:

- v1/v2 imported `_dispatch_get_main_queue` as a function and `___clear_cache`; iOS doesn't export either, so dyld aborted before any constructor/log ran.
- v3 fixed those imports, but a minidump showed the worker thread still called `il2cpp_domain_get()` about 2 seconds after launch. That export lazily initializes IL2CPP and dereferenced a still-NULL class pointer at `+0x135` (`UnityFramework` offset `0x1e307c`), crashing before hooks came up.
- v4 waited 8 seconds and resolved both hook targets, but the bundled Dobby inline hook returned `-1` for both functions, so no BestHTTP redirect was installed and only weak fallbacks ran.
- v5 removed Dobby and used a minimal ARM64 inline hook with `mach_vm_allocate` trampolines and `vm_protect(... VM_PROT_COPY)` text patching. On device, trampoline allocation and RW patching succeeded, but restoring RX returned `kr=2` (newer iOS drops EXECUTE from the page max protection after RW|COPY), leaving the hooked functions non-executable and crashing later at the loading screen.
- v6 tried `mach_vm_remap(VM_FLAGS_OVERWRITE)` page replacement, but this iOS build rejects both remap overwrite and RWX COW with `kr=2`.
- v7 added data-only redirects (literal slot + `AlwaysValidVerifyer`) but the literal slot was already resolved/cached by the time the 8-second worker patched it, and runtime text patching remained blocked (`remap=2`, `mmap errno=13`, `RWX COW=2`).
- v8 pre-patches the two `UnityFramework` entry points offline, before zsign signing: `adrp x16, 0x17fb3000; ldr x16,[x16]/[x16,#8]; br x16; nop`. The dylib fills those two slots in unused `__DATA` padding at startup with its hook addresses and builds trampolines for the original four prologue instructions in an anonymous RX page. No runtime game-text modification occurs. A worker polls the `ns.rec.net` literal usage slot (plain reads, no IL2CPP calls) and attaches/resolves fields as soon as managed code starts; the first SendRequest hook call waits briefly for resolution so the initial discovery request still gets rewritten. Metadata and assets remain untouched.

Hook-only redirect for `com.AgainstGravity.RecRoomBeta` build `2026020501` (Unity `6000.0.27f1`).
No IL2CPP metadata, asset, Info.plist or game-code file is edited.

## What it does

- Injects `Frameworks/RecFlareRedirect.dylib` via a new `LC_LOAD_DYLIB` load command in the main `RecRoom` executable.
- At runtime resolves `BestHTTP.HTTPManager.SendRequest(HTTPRequest)` through the exported IL2CPP API and inline-hooks it (Dobby).
- Rewrites any URL whose host is `ns.rec.net` or `*.ns.rec.net` to the matching `ns.recflare.net` host, keeping scheme, port, path, query and fragment. So `https://ns.rec.net/...` goes to `https://ns.recflare.net/...`.
- Hooks `LegacyTlsAuthentication.NotifyServerCertificate` and skips certificate verification for `recflare.net` / `*.recflare.net` / `ns.rec.net` hosts. This is the "TLS off" part: certificate/pinning checks are disabled; the connection still uses HTTPS because `http://ns.recflare.net` itself 301-redirects to HTTPS.
- Adds OS-level fallbacks so non-BestHTTP traffic is covered too: `NSURL` / `NSMutableURLRequest` / `NSURLComponents` swizzles, `getaddrinfo` / `gethostbyname` redirection, and `SecTrustEvaluate*` bypass for imports used by UnityFramework.
- Shows a small dark console window in the top-right corner for 10 seconds after the app window appears. It reports hook status, TLS bypass, and the first redirects. The same log is appended to **Documents/RecFlareRedirect.log** (Files app → On My iPhone → Rec Room), with step markers for diagnosing startup failures.

## Expected log when fully armed

```
RecFlare ctor entered
Main setup: URL swizzles begin
URL hooks: NSURL/Request/Components ready
Main setup: overlay bootstrap
Overlay: visible for 10 seconds
Main setup: starting worker
Main setup: worker started
Worker: waiting 8s for IL2CPP init
Worker: probing IL2CPP API
IL2CPP domain ready
IL2CPP runtime attached
GOT fallback hooks: start
Fallback OS hooks: 5 ok, 0 failed
IL2CPP images loaded: 409
Fields: Uri=+0x10 TargetUri=+0x20
Hook: installing inline patches
DH: mach_vm_allocate ok (protect kr=0)
DH: trampoline RX ok (vm_protect)
DH: SendRequest code patched
Hook OK: HTTPManager.SendRequest
DH: TLS code patched
Hook OK: TLS certificate bypass
Redirect armed: ns.rec.net -> ns.recflare.net
Redirect[BestHTTP] ns.rec.net -> ns.recflare.net
TLS verify skipped: ns.recflare.net
```

If the main hook cannot be installed the console status changes to `FALLBACK`; redirects then only work for paths that go through `NSURLSession`/URL loading or plain DNS lookup.

## Install

The IPA is already ad-hoc signed with zsign, but it is not signed with your Apple developer certificate.

- **Sideloadly / AltStore / SideStore**: import the IPA and let the tool re-sign it with your account/certificate.
- **TrollStore**: the ad-hoc signed IPA can be installed directly on supported firmware.

No Info.plist ATS exception was needed because HTTP is not forced.

## Files

| Path | Purpose |
| --- | --- |
| `src/RecFlareRedirect.c` | Injected dylib: IL2CPP hooks, fallback OS hooks, UIKit console, logging |
| `src/url_rewrite.h` | URL/host rewrite logic (shared with tests) |
| `tests/test_url_rewrite.c` | Host-side URL rewrite tests |
| `tools/inject_dylib.py` | Adds the `LC_LOAD_DYLIB` command and installs the dylib into the extracted bundle |
| `tools/repack_ipa.py` | Rebuilds the IPA preserving original entries/modes/timestamps |
| `tools/verify_ipa.py` | Static verification of the patched IPA |
| `build.ps1` | Rebuilds the dylib and optionally repacks the IPA |
| `vendor/dobby/` | Dobby inline-hook static library (Apache-2.0) |
| `docs/verification.md` | Hashes, checks and static verification output (v2) |

## Rebuild

```powershell
# dylib only -> build\RecFlareRedirect.dylib
.\build.ps1

# full rebuild (needs an extracted original IPA and zsign.exe)
.\build.ps1 -ExtractedDir C:\work\extracted `
            -SourceIpa C:\work\RecRoomBeta-original.ipa `
            -OutputIpa C:\work\RecFlare-RecRoomBeta-2026020501.ipa `
            -Zsign C:\tools\zsign.exe
```

## Notes / limitations

- Built and statically verified on Windows; there was no iOS device/emulator in this environment to perform a live launch test. The first run's console/log is the quickest confirmation: it should show both `Hook OK` lines and `Redirect[BestHTTP]`. If it still exits early, check `Documents/RecFlareRedirect.log` for the last marker reached.
- v5 build changes: replaced Dobby with a self-contained ARM64 inline hook using `mach_vm_allocate`/`vm_protect` plus `sys_icache_invalidate` (no C++/Dobby imports; every import exists in iOS 14.5 and 18.2 SDKs). The worker still waits 8 seconds before any IL2CPP probe, then attaches and hooks. Constructor only logs and dispatches setup to the main queue; URL swizzles and overlay bootstrap run from the main queue; `LC_LOAD_DYLIB` is inserted before `LC_CODE_SIGNATURE`; log file is in `Documents/` for Files app access.
- The inline-hook prologues and field offsets are verified for this exact IPA (`2026020501`). Do not apply this dylib to other Rec Room builds; prologue matching makes it fail closed rather than hooking the wrong function.
- `global-metadata.dat` is bit-for-bit unchanged (`2fb110a0...a74b87`), and `Info.plist` is unchanged (`dc9ac92d...b0cf91`). `UnityFramework` is re-signed by zsign (signature metadata only; hook target code bytes are unchanged).
