param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [string]$QtPath
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'scripts/qt-path.ps1')
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'CMake was not found. Install CMake and reopen your terminal. See README.md.'
}
$qtRoot = Get-HonQtPath -RequestedPath $QtPath -RepositoryRoot $PSScriptRoot
$buildPath = Join-Path $PSScriptRoot 'build'
$appPath = Join-Path $buildPath "$Configuration/hon.exe"
# Give Windows users a useful explanation instead of a linker error.
$running = @(Get-Process hon -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $appPath })
if ($running.Count -gt 0) {
    throw 'Save your book and close this build of hon before rebuilding. Then run the command again.'
}
Write-Host "[hon] Configuring $Configuration with Qt at $qtRoot"
& cmake -S $PSScriptRoot -B $buildPath -A x64 "-DCMAKE_PREFIX_PATH=$qtRoot" -DBUILD_TESTING=ON | Out-Host
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed. Check the output above and the setup instructions in README.md.' }
& cmake --build $buildPath --config $Configuration --target hon --parallel | Out-Host
if ($LASTEXITCODE -ne 0) { throw 'Build failed. Fix the errors above and run the command again.' }
Write-Host '[hon] Copying Qt runtime files...'
$vsWhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (-not $env:VCINSTALLDIR -and (Test-Path -LiteralPath $vsWhere)) {
    $vsRoot = & $vsWhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsRoot) { $env:VCINSTALLDIR = Join-Path $vsRoot 'VC/' }
}
& (Join-Path $qtRoot 'bin/windeployqt.exe') "--$($Configuration.ToLowerInvariant())" --verbose 0 --qmldir (Join-Path $PSScriptRoot 'qml') --no-translations $appPath | Out-Host
if ($LASTEXITCODE -ne 0) { throw 'Qt runtime deployment failed.' }
Write-Host "[hon] Ready: $appPath"
