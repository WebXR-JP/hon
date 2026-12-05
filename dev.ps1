param([string]$Book, [string]$QtPath)
$ErrorActionPreference = 'Stop'
$repoRoot = $PSScriptRoot
$bookPath = $null
if ($Book) {
    $bookPath = (Resolve-Path -LiteralPath $Book).Path
}
& (Join-Path $repoRoot 'build.ps1') -Configuration Debug -QtPath $QtPath
$appPath = Join-Path $repoRoot 'build/Debug/hon.exe'
$qmlPath = Join-Path $repoRoot 'qml'
$watchers = @()
$sourceIds = @()
$sessionId = [guid]::NewGuid().ToString('N')
$pendingBuild = $false
$process = $null

function Start-HonDev {
    $launchArgs = @('--hot-reload', ('"' + $qmlPath + '"'), '--i18n', ('"' + (Join-Path $repoRoot 'resources/i18n') + '"'))
    if ($bookPath) { $launchArgs = @('"' + $bookPath + '"') + $launchArgs }
    Write-Host '[hon] Opening app. Save QML to update the screen immediately.'
    $launched = Start-Process -FilePath $appPath -ArgumentList $launchArgs -WorkingDirectory $repoRoot -PassThru
    Write-Host "[hon] App PID: $($launched.Id)"
    return $launched
}

try {
    # QML is watched by the app itself; native source changes need a build.
    foreach ($spec in @(
        @{ Path = (Join-Path $repoRoot 'src'); Filter = '*'; Recursive = $true },
        @{ Path = $repoRoot; Filter = 'CMakeLists.txt'; Recursive = $false }
    )) {
        $watcher = New-Object System.IO.FileSystemWatcher($spec.Path, $spec.Filter)
        $watcher.IncludeSubdirectories = $spec.Recursive
        $watcher.NotifyFilter = [System.IO.NotifyFilters]::FileName -bor [System.IO.NotifyFilters]::LastWrite -bor [System.IO.NotifyFilters]::Size
        foreach ($eventName in @('Changed', 'Created', 'Deleted', 'Renamed', 'Error')) {
            $sourceId = "hon-dev-$sessionId-$($watchers.Count)-$eventName"
            Register-ObjectEvent -InputObject $watcher -EventName $eventName -SourceIdentifier $sourceId | Out-Null
            $sourceIds += $sourceId
        }
        $watcher.EnableRaisingEvents = $true
        $watchers += $watcher
    }
    Write-Host '[hon] Native source changes: save your book and close the app to rebuild and reopen.'
    Write-Host '[hon] Close the app without source changes to finish. Ctrl+C stops monitoring.'
    $process = Start-HonDev
    while ($true) {
        Start-Sleep -Milliseconds 350
        $changes = @(Get-Event | Where-Object { $sourceIds -contains $_.SourceIdentifier })
        if ($changes.Count -gt 0) {
            foreach ($change in $changes) { Remove-Event -EventIdentifier $change.EventIdentifier }
            if (-not $pendingBuild) {
                Write-Host '[hon] C++ / CMake changed. Save your book and close the app; rebuild will start automatically.'
            }
            $pendingBuild = $true
        }
        if ($process -and -not $process.HasExited) { continue }
        if (-not $pendingBuild) { break }
        $pendingBuild = $false
        try {
            & (Join-Path $repoRoot 'build.ps1') -Configuration Debug -QtPath $QtPath
            $process = Start-HonDev
        } catch {
            Write-Warning "$_ Fix the source and save it to retry. Ctrl+C stops monitoring."
            $process = $null
        }
        # On failure, keep waiting for an edit rather than exit immediately.
        while (-not $process -and -not $pendingBuild) {
            Start-Sleep -Milliseconds 350
            foreach ($change in @(Get-Event | Where-Object { $sourceIds -contains $_.SourceIdentifier })) {
                Remove-Event -EventIdentifier $change.EventIdentifier
                $pendingBuild = $true
            }
        }
    }
} finally {
    foreach ($sourceId in $sourceIds) {
        Unregister-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue
        Get-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue | Remove-Event
    }
    foreach ($watcher in $watchers) { $watcher.Dispose() }
    if ($process) { $process.Dispose() }
}
