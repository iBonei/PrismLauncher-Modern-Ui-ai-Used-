param(
    [string]$Version = "12.0.0",
    [switch]$SkipBuild,
    [switch]$PortableOnly
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$InstallDir = Join-Path $RepoRoot "install"
$DistDir = Join-Path $RepoRoot "dist"
$InstallerScript = Join-Path $PSScriptRoot "PrismModernUI.iss"

Push-Location $RepoRoot
try {
    if (-not $SkipBuild) {
        Write-Host "Building Release..." -ForegroundColor Cyan
        cmake --preset default -DLauncher_BUILD_PLATFORM=studio
        if ($LASTEXITCODE -ne 0) { throw "Configuration failed." }
        cmake --build --preset default --config Release
        if ($LASTEXITCODE -ne 0) { throw "Release build failed." }

        Write-Host "Creating self-contained install bundle..." -ForegroundColor Cyan
        cmake --install build --config Release
        if ($LASTEXITCODE -ne 0) { throw "Install/bundle step failed." }
    }

    $LauncherExe = Join-Path $InstallDir "prismlauncher.exe"
    if (-not (Test-Path $LauncherExe)) {
        throw "Missing $LauncherExe. Build/install the Release bundle first."
    }

    New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

    $ZipPath = Join-Path $DistDir "Prism-Modern-UI-Portable-$Version.zip"
    if (Test-Path $ZipPath) { Remove-Item $ZipPath -Force }

    Write-Host "Creating portable ZIP..." -ForegroundColor Cyan
    # The portable component is excluded from a normal install. Add the
    # marker to the archive only, leaving the installer payload untouched.
    $Marker = Join-Path $RepoRoot "program_info\portable.txt"
    $Bundle = @((Join-Path $InstallDir "*"))
    if (-not (Test-Path (Join-Path $InstallDir "portable.txt"))) {
        $Bundle += $Marker
    }
    Compress-Archive -Path $Bundle -DestinationPath $ZipPath -CompressionLevel Optimal

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $Archive = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
    try {
        if ($Archive.Entries.FullName -notcontains "portable.txt" -or $Archive.Entries.FullName -notcontains "prismlauncher.exe") {
            throw "Missing portable marker or launcher at the root of the ZIP."
        }
    } finally {
        $Archive.Dispose()
    }
    if ($PortableOnly) { return }

    $Candidates = @(
        @(
            (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
            (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
            (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe")
        ) | Where-Object { $_ -and (Test-Path $_) }
    )

    $Iscc = $null
    if ($Candidates.Count -gt 0) {
        $Iscc = [string]$Candidates[0]
    } else {
        $Command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
        if ($Command) { $Iscc = $Command.Source }
    }

    if (-not $Iscc) {
        Write-Warning "Inno Setup 6 was not found. The portable ZIP was created, but the installer was not."
        Write-Host "Install Inno Setup 6, then run this script again with -SkipBuild." -ForegroundColor Yellow
        Write-Host "Portable ZIP: $ZipPath" -ForegroundColor Green
        exit 0
    }

    Write-Host "Building Windows installer..." -ForegroundColor Cyan
    & $Iscc "/DMyAppVersion=$Version" $InstallerScript
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed." }

    $SetupPath = Join-Path $DistDir "Prism-Modern-UI-Setup-$Version.exe"
    Write-Host ""
    Write-Host "Release package complete." -ForegroundColor Green
    Write-Host "Installer:    $SetupPath"
    Write-Host "Portable ZIP: $ZipPath"
}
finally {
    Pop-Location
}
