# Build the iOS dylib and optionally patch + repack an extracted Rec Room Beta iOS IPA.
#
# Examples:
#   # 1. Build the dylib only (output: build\RecFlareRedirect.dylib)
#   .\build.ps1
#
#   # 2. Full rebuild into a new IPA (requires zsign for the ad-hoc signature)
#   .\build.ps1 -ExtractedDir C:\work\extracted -SourceIpa C:\work\RecRoomBeta.ipa `
#               -OutputIpa C:\work\RecFlare-RecRoomBeta.ipa `
#               -Zsign C:\tools\zsign.exe
param(
    [string]$ExtractedDir = "",
    [string]$SourceIpa = "",
    [string]$OutputIpa = "",
    [string]$Zsign = "",
    [string]$Clang = "C:\Program Files\LLVM\bin\clang.exe"
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"
$dylib = Join-Path $build "RecFlareRedirect.dylib"
New-Item -ItemType Directory -Force -Path $build | Out-Null

& $Clang -target arm64-apple-ios14.0 -O2 -fblocks -fno-strict-aliasing -dynamiclib `
    -fuse-ld=lld -nostdlib `
    "-Wl,-undefined,dynamic_lookup" `
    "-Wl,-install_name,@rpath/RecFlareRedirect.dylib" `
    "-Wl,-adhoc_codesign" `
    -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type-mismatch `
    -o $dylib `
    (Join-Path $root "src\RecFlareRedirect.c")
if ($LASTEXITCODE -ne 0) { throw "clang build failed" }
Write-Host "Built $dylib ($((Get-Item $dylib).Length) bytes)"

if (-not $ExtractedDir) {
    Write-Host "No -ExtractedDir given; dylib-only build complete."
    exit 0
}
if (-not $SourceIpa -or -not $OutputIpa) {
    throw "-ExtractedDir requires -SourceIpa and -OutputIpa"
}
if (-not $Zsign) {
    throw "-ExtractedDir requires -Zsign (ad-hoc signer) so the patched bundle is installable"
}

# Restore the original main executable first if a previous patched copy is present.
$main = Join-Path $ExtractedDir "Payload\RecRoom.app\RecRoom"
if (Test-Path (Join-Path $ExtractedDir "orig_RecRoom")) {
    Copy-Item (Join-Path $ExtractedDir "orig_RecRoom") $main -Force
}
& python (Join-Path $root "tools\inject_dylib.py") $ExtractedDir $dylib
if ($LASTEXITCODE -ne 0) { throw "inject failed" }

# Ad-hoc sign the whole bundle in place (also signs the new dylib, frameworks and extension).
& $Zsign -a -f (Join-Path $ExtractedDir "Payload")
if ($LASTEXITCODE -ne 0) { throw "zsign failed" }

& python (Join-Path $root "tools\repack_ipa.py") $SourceIpa $ExtractedDir $OutputIpa --level 1
if ($LASTEXITCODE -ne 0) { throw "repack failed" }

& python (Join-Path $root "tools\verify_ipa.py") $SourceIpa $OutputIpa
if ($LASTEXITCODE -ne 0) { throw "verification failed" }
