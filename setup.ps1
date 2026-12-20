# VideoSaver setup script (idempotent).
#
# Ensures the toolchain is present, bootstraps vcpkg, configures the project in
# vcpkg manifest mode for x64-windows-static, builds Release, and reports the
# output .scr path. Safe to re-run: anything already installed is skipped.
#
# Run from anywhere:   powershell -ExecutionPolicy Bypass -File .\setup.ps1

$ErrorActionPreference = 'Stop'

$RepoRoot  = Split-Path -Parent $MyInvocation.MyCommand.Path
$VcpkgRoot = 'C:\vcpkg'

function Write-Step([string]$msg) {
    Write-Host ""
    Write-Host "==> $msg" -ForegroundColor Cyan
}

function Test-InPath([string]$name) {
    return ($null -ne (Get-Command $name -ErrorAction SilentlyContinue))
}

# winget installs update the machine/user PATH, but the *current* session does
# not pick those changes up automatically. Re-read PATH from the registry.
function Update-SessionPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user    = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = "$machine;$user"
}

function Assert-Winget {
    if (-not (Test-InPath 'winget')) {
        throw "winget is not available. Install the 'App Installer' from the Microsoft Store, then re-run this script."
    }
}

# ---------------------------------------------------------------------------
# 1. Git
# ---------------------------------------------------------------------------
Write-Step "Checking Git"
if (-not (Test-InPath 'git')) {
    Assert-Winget
    Write-Host "Git not found. Installing via winget..."
    winget install --id Git.Git -e --source winget --accept-package-agreements --accept-source-agreements
    Update-SessionPath
}
git --version

# ---------------------------------------------------------------------------
# 2. Visual Studio Build Tools (Desktop development with C++)
# ---------------------------------------------------------------------------
Write-Step "Checking Visual Studio Build Tools (C++ workload)"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$hasVCTools = $false
if (Test-Path $vswhere) {
    $vc = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
    if ($vc) { $hasVCTools = $true }
}
if (-not $hasVCTools) {
    Assert-Winget
    Write-Host "VS Build Tools (Desktop C++) not found. Installing via winget (this can take a while)..."
    winget install --id Microsoft.VisualStudio.2022.BuildTools -e --source winget --accept-package-agreements --accept-source-agreements `
        --override "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive --wait --norestart"
    # Re-check after install.
    if (Test-Path $vswhere) {
        $vc = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($vc) { $hasVCTools = $true }
    }
    if (-not $hasVCTools) {
        throw "Visual Studio Build Tools were not detected after install. Install the 'Desktop development with C++' workload manually and re-run."
    }
}

# ---------------------------------------------------------------------------
# 3. CMake
# ---------------------------------------------------------------------------
Write-Step "Checking CMake"
if (-not (Test-InPath 'cmake')) {
    Assert-Winget
    Write-Host "CMake not found. Installing via winget..."
    winget install --id Kitware.CMake -e --source winget --accept-package-agreements --accept-source-agreements
    Update-SessionPath
}
cmake --version

# ---------------------------------------------------------------------------
# 4. vcpkg
# ---------------------------------------------------------------------------
Write-Step "Checking vcpkg"
$vcpkgExe = Join-Path $VcpkgRoot 'vcpkg.exe'
$needBootstrap = -not (Test-Path $vcpkgExe)

if (-not $needBootstrap) {
    # An older vcpkg checkout may not contain the commit pinned by
    # builtin-baseline in vcpkg.json; update it in that case so configure works.
    $manifestPath = Join-Path $RepoRoot 'vcpkg.json'
    if (Test-Path $manifestPath) {
        $baseline = (Get-Content $manifestPath -Raw | ConvertFrom-Json).'builtin-baseline'
        if ($baseline) {
            & git -C $VcpkgRoot cat-file -e "${baseline}^{commit}" 2>$null
            if ($LASTEXITCODE -ne 0) {
                Write-Host "vcpkg checkout lacks pinned baseline $baseline; updating vcpkg..."
                git -C $VcpkgRoot fetch origin master
                if ($LASTEXITCODE -ne 0) { throw "Could not update vcpkg (git fetch failed)." }
                git -C $VcpkgRoot checkout -f FETCH_HEAD
                if ($LASTEXITCODE -ne 0) { throw "Could not check out the updated vcpkg." }
                $needBootstrap = $true
            }
        }
    }
}

if ($needBootstrap) {
    if (-not (Test-Path $VcpkgRoot)) {
        Write-Host "Cloning vcpkg to $VcpkgRoot ..."
        git clone https://github.com/microsoft/vcpkg $VcpkgRoot
    }
    & "$VcpkgRoot\bootstrap-vcpkg.bat" -disableMetrics
}

# ---------------------------------------------------------------------------
# 5. Session environment (VCPKG_ROOT + PATH)
# ---------------------------------------------------------------------------
Write-Step "Setting VCPKG_ROOT for this session"
$env:VCPKG_ROOT = $VcpkgRoot
if ($env:PATH -notlike "*$VcpkgRoot*") {
    $env:PATH = "$VcpkgRoot;$env:PATH"
}

# ---------------------------------------------------------------------------
# 6. Configure + build
# ---------------------------------------------------------------------------
Write-Step "Configuring (manifest mode, x64-windows-static)"
Push-Location $RepoRoot
try {
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

    Write-Step "Building Release"
    cmake --build build --config Release
    if ($LASTEXITCODE -ne 0) { throw "Build failed." }

    $scr = Join-Path $RepoRoot 'build\Release\VideoSaver.scr'
    if (Test-Path $scr) {
        Write-Host ""
        Write-Host "Build succeeded." -ForegroundColor Green
        Write-Host "Screensaver: $scr" -ForegroundColor Green
    }
    else {
        throw "Expected output not found: $scr"
    }
}
finally {
    Pop-Location
}
