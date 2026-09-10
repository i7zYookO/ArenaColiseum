param([string]$Version='')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Set-Location -LiteralPath $root
function Git-Checked([string[]]$Arguments) {
    $result=& git @Arguments
    if ($LASTEXITCODE) { throw "git fallo: $($Arguments -join ' ')" }
    return $result
}
if (!$Version) { $Version=Read-Host 'Nueva version (ejemplo 1.2.2)' }
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw 'Usa MAJOR.MINOR.PATCH.' }
$current=(Get-Content version.txt -Raw).Trim()
if ([version]$Version -lt [version]$current) { throw "La version no puede ser menor que $current." }
if ((Git-Checked @('branch','--show-current')) -ne 'main') { throw 'Publica desde main.' }
if (Git-Checked @('status','--porcelain','--untracked-files=no')) { throw 'Guarda primero los cambios que quieras publicar en un commit. No se incluyen archivos sin revisar automaticamente.' }
$repository=(Get-Content update-config.json -Raw | ConvertFrom-Json).repository
$origin=Git-Checked @('remote','get-url','origin')
if ($origin -ne "https://github.com/$repository.git" -and $origin -ne "https://github.com/$repository" -and $origin -ne "git@github.com:$repository.git") { throw 'origin no coincide con update-config.json.' }
Git-Checked @('fetch','origin','main','--tags') | Out-Host
$ahead=Git-Checked @('rev-list','--count','HEAD..origin/main')
if ([int]$ahead -ne 0) { throw 'Integra primero los cambios de origin/main.' }
if (Git-Checked @('tag','--list',"v$Version")) { throw 'El tag ya existe. Usa otra version.' }
if ($Version -ne $current) {
    Set-Content -LiteralPath version.txt -Value $Version -Encoding ASCII
    Git-Checked @('add','--','version.txt') | Out-Host
    Git-Checked @('commit','-m',"Release v$Version") | Out-Host
}
Git-Checked @('tag','-a',"v$Version",'-m',"Arena Coliseum $Version") | Out-Host
Git-Checked @('push','--atomic','origin','HEAD:refs/heads/main',"refs/tags/v$Version") | Out-Host
Write-Output "GitHub compilara, probara y publicara ZIP, manifiesto e instalador: https://github.com/$repository/actions"
Write-Output 'La version solo llega a jugadores cuando finaliza el workflow. Si falla, revisa Actions.'
