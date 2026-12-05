function Get-HonQtPath {
    param([string]$RequestedPath, [string]$RepositoryRoot)
    if ($RequestedPath) {
        $candidate = [System.IO.Path]::GetFullPath($RequestedPath)
    } else {
        $candidate = $null
        $cache = Join-Path $RepositoryRoot 'build/CMakeCache.txt'
        if (Test-Path -LiteralPath $cache) {
            $qtEntry = Get-Content -LiteralPath $cache | Select-String '^Qt6_DIR:[^=]+=(.+)/lib/cmake/Qt6$' | Select-Object -First 1
            if ($qtEntry) { $candidate = $qtEntry.Matches[0].Groups[1].Value }
        }
        if (-not $candidate -or -not (Test-Path -LiteralPath (Join-Path $candidate 'bin/windeployqt.exe'))) {
            $deploy = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
            if ($deploy) { $candidate = Split-Path (Split-Path $deploy.Source -Parent) -Parent }
            else {
                $installed = Get-ChildItem 'C:/Qt/*/msvc2022_64/bin/windeployqt.exe' -ErrorAction SilentlyContinue |
                    Sort-Object { [version]($_.Directory.Parent.Parent.Name) } -Descending | Select-Object -First 1
                if ($installed) { $candidate = $installed.Directory.Parent.FullName }
            }
        }
    }
    if (-not $candidate -or -not (Test-Path -LiteralPath (Join-Path $candidate 'bin/windeployqt.exe'))) {
        throw 'Qt MSVC 2022 64-bit not found. Install Qt 6.5+ or pass -QtPath C:/Qt/6.8.3/msvc2022_64. See README.md.'
    }
    return $candidate
}
