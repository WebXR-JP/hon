param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [string]$BuildDirectory = 'build'
)

$ErrorActionPreference = 'Stop'
$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$buildPath = if ([System.IO.Path]::IsPathRooted($BuildDirectory)) {
    [System.IO.Path]::GetFullPath($BuildDirectory)
} else {
    [System.IO.Path]::GetFullPath((Join-Path $repoRoot $BuildDirectory))
}

if (-not (Test-Path (Join-Path $buildPath 'CMakeCache.txt'))) {
    throw "CMake build directory not found: $buildPath. Configure the project first."
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'cmake was not found on PATH.'
}

$watchSpecs = @(
    @{ Path = (Join-Path $repoRoot 'src'); Filter = '*'; Recursive = $true },
    @{ Path = (Join-Path $repoRoot 'qml'); Filter = '*'; Recursive = $true },
    @{ Path = (Join-Path $repoRoot 'tests'); Filter = '*'; Recursive = $true },
    @{ Path = $repoRoot; Filter = 'CMakeLists.txt'; Recursive = $false }
)
$watchers = [System.Collections.Generic.List[System.IO.FileSystemWatcher]]::new()
$sourceIds = [System.Collections.Generic.List[string]]::new()

function Invoke-DebugBuild {
    Write-Host "[$(Get-Date -Format 'HH:mm:ss')] Building $Configuration..."
    & cmake --build $buildPath --config $Configuration --parallel
    if ($LASTEXITCODE -eq 0) {
        Write-Host "[$(Get-Date -Format 'HH:mm:ss')] Build succeeded."
    } else {
        Write-Warning "Build failed with exit code $LASTEXITCODE. Waiting for the next file change."
    }
}

try {
    $watchIndex = 0
    foreach ($spec in $watchSpecs) {
        if (-not (Test-Path $spec.Path)) {
            continue
        }
        $watcher = [System.IO.FileSystemWatcher]::new($spec.Path, $spec.Filter)
        $watcher.IncludeSubdirectories = $spec.Recursive
        $watcher.NotifyFilter = [System.IO.NotifyFilters]::FileName -bor [System.IO.NotifyFilters]::DirectoryName -bor [System.IO.NotifyFilters]::LastWrite -bor [System.IO.NotifyFilters]::Size
        foreach ($eventName in @('Changed', 'Created', 'Deleted', 'Renamed')) {
            $sourceId = "hon-build-$watchIndex-$eventName"
            Register-ObjectEvent -InputObject $watcher -EventName $eventName -SourceIdentifier $sourceId | Out-Null
            $sourceIds.Add($sourceId)
        }
        $watcher.EnableRaisingEvents = $true
        $watchers.Add($watcher)
        $watchIndex++
    }

    Write-Host "Watching src, qml, tests, and CMakeLists.txt. Press Ctrl+C to stop."
    Invoke-DebugBuild

    while ($true) {
        $event = Wait-Event -Timeout 1
        if (-not $event) {
            continue
        }

        $changedPaths = [System.Collections.Generic.List[string]]::new()
        $changedPaths.Add($event.SourceEventArgs.FullPath)
        Remove-Event -EventIdentifier $event.EventIdentifier
        Start-Sleep -Milliseconds 350

        foreach ($pending in @(Get-Event | Where-Object { $sourceIds.Contains($_.SourceIdentifier) })) {
            if ($pending.SourceEventArgs.FullPath) {
                $changedPaths.Add($pending.SourceEventArgs.FullPath)
            }
            Remove-Event -EventIdentifier $pending.EventIdentifier
        }

        $relativePaths = $changedPaths |
            Sort-Object -Unique |
            ForEach-Object { [System.IO.Path]::GetRelativePath($repoRoot, $_) }
        Write-Host "[$(Get-Date -Format 'HH:mm:ss')] Changed: $($relativePaths -join ', ')"
        Invoke-DebugBuild
    }
} finally {
    foreach ($sourceId in $sourceIds) {
        Unregister-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue
    }
    foreach ($watcher in $watchers) {
        $watcher.Dispose()
    }
}
