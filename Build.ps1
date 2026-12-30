[CmdletBinding()]
param(
    [string]$JuceDir = "",
    [string]$AsioSdk = $env:ASIO_SDK,
    [switch]$NoVst2,
    [switch]$NoAsio,
    [string]$Generator = "Visual Studio 17 2022",
    [switch]$Installers,
    [string]$MakeNsis = ""
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
if (-not $JuceDir -and (Test-Path "H:\dev\JUCE-7.0.12\CMakeLists.txt")) { $JuceDir = "H:\dev\JUCE-7.0.12" }
if (-not $AsioSdk -and (Test-Path "H:\dev\ASIOSDK\common\iasiodrv.h")) { $AsioSdk = "H:\dev\ASIOSDK" }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath
        if ($vs) {
            $bin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
            if (Test-Path (Join-Path $bin "cmake.exe")) { $env:Path = "$bin;$env:Path" }
        }
    }
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw "CMake was not found on PATH or in Visual Studio 2022. Install CMake or the C++ CMake tools workload." }
if (-not $NoAsio -and (-not $AsioSdk -or -not (Test-Path (Join-Path $AsioSdk "common/iasiodrv.h")))) {
    throw "Supply -AsioSdk C:\path\to\ASIO-SDK, or use -NoAsio for an initial WASAPI-only build."
}
if ($JuceDir) { $JuceDir = (Resolve-Path $JuceDir).Path }
if ($AsioSdk) { $AsioSdk = (Resolve-Path $AsioSdk).Path }
function Run-CMake {
    & cmake @args
    if ($LASTEXITCODE -ne 0) { throw "CMake failed ($LASTEXITCODE): cmake $($args -join ' '). See the compiler/configuration diagnostics above." }
}
$vst2 = if ($NoVst2) { "OFF" } else { "ON" }
$asio = if ($NoAsio) { "OFF" } else { "ON" }
foreach ($arch in @("x64","Win32")) {
    $dir = "build-$arch"
    # The standalone x86 host supports its own matching-bitness ASIO driver.
    $archAsio = $asio
    Run-CMake -S . -B $dir -G $Generator -A $arch "-DJUCE_DIR=$JuceDir" "-DASIO_SDK=$AsioSdk" "-DENABLE_VST2=$vst2" "-DENABLE_ASIO=$archAsio"
    Run-CMake --build $dir --config Release --parallel
    & ctest --test-dir $dir -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "TouchRack tests failed ($arch)." }
}
# Identical SDKs and options must produce identical notices. If they
# disagree, do not publish a single file that could omit a required notice.
$notice64 = "build-x64/THIRD_PARTY_LICENSES.txt"
$notice32 = "build-Win32/THIRD_PARTY_LICENSES.txt"
if ((Get-FileHash -LiteralPath $notice64 -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $notice32 -Algorithm SHA256).Hash) {
    throw "Generated license notices differ between architectures. Verify both builds use the same SDK versions and options before packaging."
}
New-Item -ItemType Directory -Path dist -Force | Out-Null
Copy-Item "build-x64/TouchRack_artefacts/Release/TouchRack.exe" "dist/TouchRack.exe" -Force
Copy-Item "build-Win32/TouchRack_artefacts/Release/TouchRack.exe" "dist/TouchRack-x86.exe" -Force
Copy-Item "COPYING" "dist" -Force
Copy-Item "LICENSE_NOTICE.txt" "dist" -Force
Copy-Item "licenses" "dist" -Recurse -Force
Copy-Item "THIRD_PARTY_NOTICES.md" "dist" -Force
# Both editions distribute the same verified notice file.
Copy-Item -LiteralPath $notice64 -Destination "dist/THIRD_PARTY_LICENSES.txt" -Force
$oldNotice = "dist/THIRD_PARTY_LICENSES-x86.txt"
if (Test-Path -LiteralPath $oldNotice -PathType Leaf) { Remove-Item -LiteralPath $oldNotice -Force }
Write-Host "Verified shared THIRD_PARTY_LICENSES.txt for both architectures."
Write-Host "Built both architectures. Start dist\TouchRack.exe (x64) or dist\TouchRack-x86.exe (32-bit only)."
if ($Installers) {
    & (Join-Path $PSScriptRoot "Build-Installers.ps1") -MakeNsis $MakeNsis
}
