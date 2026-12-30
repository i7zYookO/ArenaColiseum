param([switch]$CheckOnly,[switch]$Launch,[int]$WaitForPid=0,[string]$StatusFile='', [string]$Root=$PSScriptRoot,[switch]$Diagnostico,[string]$PlayitEndpoint='')
$ErrorActionPreference='Stop'
$Root=[IO.Path]::GetFullPath($Root)
$lock=$null; $work=$null; $window=$null; $exitCode=0
try {
    . (Join-Path $PSScriptRoot 'tools/UpdateCore.ps1')
    if ($Diagnostico) { Write-GameDiagnostics $Root $PlayitEndpoint; exit 0 }
    $latest=Get-LatestGameRelease $Root
    $local=(Get-Content -LiteralPath (Join-Path $Root 'version.txt') -Raw).Trim()
    if ($local -notmatch '^\d+\.\d+\.\d+$') { throw 'Version local invalida.' }
    $state=if ([version]$latest.Version -gt [version]$local) {'outdated'} elseif ([version]$latest.Version -eq [version]$local) {'current'} else {'ahead'}
    if ($StatusFile) { [IO.File]::WriteAllText($StatusFile,"$state`n$($latest.Version)") }
    if (!$CheckOnly -and $state -eq 'outdated') {
        if ($WaitForPid -gt 0) {
            $parent=Get-Process -Id $WaitForPid -ErrorAction SilentlyContinue
            if ($parent -and !$parent.WaitForExit(30000)) { throw 'El juego no se cerro a tiempo.' }
        }
        $exePath=Join-Path $Root 'ArenaColiseum.exe'
        foreach($game in @(Get-Process -Name ArenaColiseum -ErrorAction SilentlyContinue)) {
            if ($game.Path -eq $exePath) { throw 'Cierra las otras ventanas del juego antes de actualizar.' }
        }
        $lock=[IO.File]::Open((Join-Path $Root '.update.lock'),'OpenOrCreate','ReadWrite','None')
        $work=Join-Path $Root ('.update-'+[Guid]::NewGuid().ToString('N'))
        [IO.Directory]::CreateDirectory($work) | Out-Null
        if ($latest.Size -le 0 -or $latest.Size -gt 512MB) { throw 'Tamano de descarga fuera de limites.' }
        if ($Launch) { $window=Show-UpdateWindow $latest.Version }
        $zip=Join-Path $work 'game.zip'
        Save-GameDownload $latest.Url $zip
        if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $latest.Hash) { throw 'SHA256 incorrecto; descarga rechazada.' }
        $stage=Join-Path $work 'stage'; $backup=Join-Path $work 'backup'
        $files=Expand-ValidatedGamePackage $zip $stage $latest.Version
        Install-GamePackage $Root $stage $files $backup
        if ($StatusFile) { [IO.File]::WriteAllText($StatusFile,"current`n$($latest.Version)") }
    }
} catch {
    $exitCode=1
    if ($StatusFile) { [IO.File]::WriteAllText($StatusFile,"error`n$($_.Exception.Message)") }
    $log=Join-Path $env:LOCALAPPDATA 'ArenaColiseum'
    [IO.Directory]::CreateDirectory($log) | Out-Null
    Add-Content -LiteralPath (Join-Path $log 'updater.log') -Value "$(Get-Date -Format o) $($_.Exception.Message)"
} finally {
    if ($lock) { $lock.Dispose() }
    if ($window) { Close-UpdateWindow $window }
    # Keep staging/backup for recovery and diagnostics; do not recursively delete user paths.
}
if ($Launch -and !$CheckOnly) {
    $exe=Join-Path $Root 'ArenaColiseum.exe'
    if (Test-Path -LiteralPath $exe) { Start-Process -FilePath $exe -WorkingDirectory $Root -WindowStyle Hidden }
}
exit $exitCode
