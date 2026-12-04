<#
.SYNOPSIS
    Configure and build sm64-tas-scripting with Ninja + MSVC or clang-cl.

.DESCRIPTION
    Locates Visual Studio via vswhere, imports the x64 developer environment, and uses the
    cmake/ninja bundled with Visual Studio when they are not already on PATH. Then configures
    and builds through the CMakePresets.json preset for the compiler and config
    (msvc-release, clang-cl-debug, ...), so this script, Visual Studio, VS Code and CI share
    one definition of every build directory and its flags. Builds into build\<Config>
    (build\<Config>-clang for clang-cl). CMake caches the hash-pinned dependency tarballs
    in build\downloads (TASFW_DOWNLOAD_DIR), so once they are there the build is offline.

.PARAMETER Config
    Debug (default), Release or RelWithDebInfo. Official is Release with the official build's
    fixed instruction set (/arch:AVX2), in build\Official, MSVC only: the preset CI's official
    build of bitfs-turn uses (.github/workflows/official-build.yml). Built here it names no
    commit, so it is still a local build (README.md, "The official build").

.PARAMETER Clean
    Delete the build directory before configuring.

.PARAMETER Target
    Optional CMake target to build instead of everything.

.PARAMETER Compiler
    msvc (default) or clang. 'clang' uses the clang-cl shipped with Visual Studio's
    "C++ Clang tools for Windows" component and builds into build\<Config>-clang.
    Both compilers must build clean; see docs/compilers.md.

.PARAMETER KeepGoing
    Pass -k 0 to ninja so every error in the tree is reported, not just the first.

.PARAMETER CMakeArgs
    Extra arguments appended to the configure command, e.g. -CMakeArgs '-DTASFW_WARNINGS_AS_ERRORS=ON'.
    Give several through -Command, not -File, which passes a list as one string with commas
    in it: powershell -ExecutionPolicy Bypass -Command "& scripts\build.ps1 -CMakeArgs '-DA=1','-DB=2'"
    (docs/compilers.md, "PowerShell pitfall").

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release -Clean
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release -Compiler clang
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release -CMakeArgs '-DTASFW_WARNINGS_AS_ERRORS=ON'
#>
param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'Official')]
    [string]$Config = 'Debug',
    [switch]$Clean,
    [string]$Target = '',
    [ValidateSet('msvc', 'clang')]
    [string]$Compiler = 'msvc',
    [switch]$KeepGoing,
    [string[]]$CMakeArgs = @()
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot

# The preset name is <compiler>-<config> in CMakePresets.json; $binDir repeats the preset's
# binaryDir so -Clean and the "Built ..." line know it without parsing the presets file.
if ($Config -eq 'Official' -and $Compiler -eq 'clang') {
    throw 'The official build is MSVC''s: -Config Official takes no -Compiler clang.'
}
$presetCompiler = if ($Compiler -eq 'clang') { 'clang-cl' } else { 'msvc' }
$preset = "$presetCompiler-$($Config.ToLower())"
$binDir = Join-Path $root "build\$Config"
if ($Compiler -eq 'clang') { $binDir = "$binDir-clang" }

# --- Locate Visual Studio ------------------------------------------------------------------
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found at '$vswhere'. Install Visual Studio 2022 with the 'Desktop development with C++' workload."
}
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) {
    throw 'No Visual Studio installation with the C++ toolset was found.'
}

# --- Import the developer environment into this process -----------------------------------
$vsDevCmd = Join-Path $vsPath 'Common7\Tools\VsDevCmd.bat'
if (-not (Test-Path $vsDevCmd)) {
    throw "VsDevCmd.bat not found at '$vsDevCmd'."
}
$envDump = cmd.exe /c "`"$vsDevCmd`" -arch=x64 -host_arch=x64 -no_logo && set"
foreach ($line in $envDump) {
    if ($line -match '^([^=]+)=(.*)$') {
        Set-Item -Path ("Env:" + $matches[1]) -Value $matches[2]
    }
}

# --- Prefer the cmake/ninja bundled with Visual Studio when none are on PATH ---------------
$vsCMakeDir = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake'
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $env:PATH = (Join-Path $vsCMakeDir 'CMake\bin') + ';' + $env:PATH
}
if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    $env:PATH = (Join-Path $vsCMakeDir 'Ninja') + ';' + $env:PATH
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'cmake not found on PATH and not bundled with this Visual Studio install.'
}

# --- Compiler selection ---------------------------------------------------------------------
# The preset names the compiler (cl or clang-cl); this only makes sure the intended clang-cl
# is the one on PATH.
if ($Compiler -eq 'clang') {
    $llvmBin = Join-Path $vsPath 'VC\Tools\Llvm\x64\bin'
    if (-not (Test-Path (Join-Path $llvmBin 'clang-cl.exe'))) {
        throw "clang-cl.exe not found under $llvmBin. Install the 'C++ Clang tools for Windows' component in the Visual Studio Installer."
    }
    $env:PATH = $llvmBin + ';' + $env:PATH
}

# --- Configure ------------------------------------------------------------------------------
if ($Clean -and (Test-Path $binDir)) {
    Write-Host "Removing $binDir"
    Remove-Item -Recurse -Force $binDir
}

$configureArgs = @('--preset', $preset) + $CMakeArgs

# cmake reads CMakePresets.json from the working directory.
Push-Location $root
try {
    Write-Host "Configuring preset $preset ($Config, $Compiler) in $binDir"
    & cmake @configureArgs
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }

    # --- Build ------------------------------------------------------------------------------
    $buildArgs = @('--build', '--preset', $preset)
    if ($Target) { $buildArgs += @('--target', $Target) }
    if ($KeepGoing) { $buildArgs += @('--', '-k', '0') }

    & cmake @buildArgs
    if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$exe = Join-Path $binDir 'out\bitfs-turn.exe'
if (Test-Path $exe) {
    Write-Host "Built $exe"
} else {
    Write-Host "Build finished (target '$Target')."
}
