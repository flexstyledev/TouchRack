[CmdletBinding()]
param(
    [string]$MakeNsis = ""
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

function Find-MakeNsis {
    if ($MakeNsis) {
        if (-not (Test-Path -LiteralPath $MakeNsis -PathType Leaf)) { throw "Cannot find makensis.exe at $MakeNsis" }
        return (Resolve-Path -LiteralPath $MakeNsis).Path
    }
    $cmd = Get-Command makensis.exe -CommandType Application -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($base in @($env:ProgramFiles, [Environment]::GetEnvironmentVariable("ProgramFiles(x86)"))) {
        if ($base) {
            $candidate = Join-Path $base "NSIS\makensis.exe"
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }
    throw "Install NSIS 3 from https://nsis.sourceforge.io/Download or supply -MakeNsis C:\path\to\makensis.exe."
}

# Match the version declared in CMake and check the two binaries before packing.
$cmake = Get-Content -LiteralPath "CMakeLists.txt" -Raw
$versionMatch = [regex]::Match($cmake, 'project\(TouchRack VERSION (\d+\.\d+\.\d+) LANGUAGES')
if (-not $versionMatch.Success) { throw "Cannot determine the TouchRack version." }
$version = $versionMatch.Groups[1].Value
$expectedVersion = [version]$version
$compiler = Find-MakeNsis
$payload = Join-Path $PSScriptRoot "dist"
$script = Join-Path $PSScriptRoot "installer\TouchRack.nsi"
$outDir = Join-Path $PSScriptRoot "installers"

function Assert-Binary([string]$name, [int]$machine) {
    $path = Join-Path $payload $name
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path. Run Build.ps1 first." }
    $item = Get-Item -LiteralPath $path
    $vi = $item.VersionInfo
    if ($vi.FileMajorPart -ne $expectedVersion.Major -or $vi.FileMinorPart -ne $expectedVersion.Minor -or $vi.FileBuildPart -ne $expectedVersion.Build) {
        throw "$name does not match version $version. Rebuild both architectures before packaging."
    }
    $reader = [System.IO.BinaryReader]::new([System.IO.File]::OpenRead($path))
    try {
        if ($reader.ReadUInt16() -ne 0x5a4d) { throw "$name is not a Windows executable." }
        $reader.BaseStream.Position = 0x3c
        $offset = $reader.ReadUInt32()
        $reader.BaseStream.Position = $offset
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne $machine) {
            throw "$name has the wrong processor architecture."
        }
    } finally { $reader.Dispose() }
}

Assert-Binary "TouchRack.exe" 0x8664
Assert-Binary "TouchRack-x86.exe" 0x14c
foreach ($notice in @("COPYING", "LICENSE_NOTICE.txt", "THIRD_PARTY_LICENSES.txt", "THIRD_PARTY_NOTICES.md",
    "licenses\Xaymar-vst2sdk-LICENSE.txt", "licenses\Xaymar-vst2sdk-header-LICENSE.txt", "licenses\Xaymar-vst2sdk-legacy-declarations-LICENSE.txt")) {
    if (-not (Test-Path -LiteralPath (Join-Path $payload $notice) -PathType Leaf)) { throw "Missing distribution notice: $notice. Rebuild before packaging." }
}
# Verify that the common installer payload matches both generated license
# bundles, even when running this packaging script separately.
$payloadNotice = Join-Path $payload "THIRD_PARTY_LICENSES.txt"
$payloadHash = (Get-FileHash -LiteralPath $payloadNotice -Algorithm SHA256).Hash
foreach ($arch in @("x64", "Win32")) {
    $generated = Join-Path $PSScriptRoot "build-$arch/THIRD_PARTY_LICENSES.txt"
    if (-not (Test-Path -LiteralPath $generated -PathType Leaf)) {
        throw "Missing generated $arch license notices. Run Build.ps1 first."
    }
    if ((Get-FileHash -LiteralPath $generated -Algorithm SHA256).Hash -ne $payloadHash) {
        throw "Shared installer license file does not match $arch generated notices. Run Build.ps1 again."
    }
}
Write-Host "Verified common license payload for both installers."
New-Item -ItemType Directory -Path $outDir -Force | Out-Null

# Stage both outputs separately so a failed second compilation cannot leave
# a misleading mixture of old/new installers in the release output.
$stage = Join-Path $outDir (".staging-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    foreach ($arch in @("x64","x86")) {
        $name = "TouchRack-$version-$arch-Setup.exe"
        $output = Join-Path $stage $name
        $nsisArgs = @("/DVERSION=$version", "/DPAYLOAD=$payload", "/DOUTPUT=$output")
        if ($arch -eq "x64") { $nsisArgs += "/DTARGET_X64" }
        $nsisArgs += $script
        & $compiler @nsisArgs
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $output -PathType Leaf)) { throw "NSIS failed building $arch (exit $LASTEXITCODE)." }
    }
    foreach ($arch in @("x64","x86")) {
        $name = "TouchRack-$version-$arch-Setup.exe"
        Move-Item -LiteralPath (Join-Path $stage $name) -Destination (Join-Path $outDir $name) -Force
        Write-Host "Created $(Join-Path $outDir $name)"
    }
} finally {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
