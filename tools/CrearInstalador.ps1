param([string]$Package='', [switch]$DownloadLatest)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'UpdateCore.ps1')
$output=Join-Path $root 'installer_output'
[IO.Directory]::CreateDirectory($output) | Out-Null
$stage=Join-Path $output ('package-'+[Guid]::NewGuid().ToString('N'))
if ($DownloadLatest) {
    $latest=Get-LatestGameRelease $root
    $Package=Join-Path $output ('download-'+[Guid]::NewGuid().ToString('N')+'.zip')
    Save-GameDownload $latest.Url $Package
    if ((Get-FileHash -LiteralPath $Package -Algorithm SHA256).Hash -ne $latest.Hash) { throw 'SHA256 de descarga incorrecto.' }
} else {
    if (!$Package) { $Package=Join-Path $root 'release_output/ArenaColiseum-win-x64.zip' }
    $Package=(Resolve-Path -LiteralPath $Package).Path
    $sumFile=Join-Path (Split-Path $Package) 'SHA256SUMS.txt'
    $sum=(Get-Content -LiteralPath $sumFile -Raw).Trim()
    if ($sum -notmatch '^([a-fA-F0-9]{64})  ArenaColiseum-win-x64\.zip$') { throw 'Falta SHA256SUMS.txt valido junto al ZIP.' }
    if ((Get-FileHash -LiteralPath $Package -Algorithm SHA256).Hash -ne $Matches[1]) { throw 'SHA256 del paquete local incorrecto.' }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead($Package)
try {
    $entry=$archive.GetEntry('version.txt')
    if (!$entry) { throw 'El ZIP no contiene version.txt.' }
    $reader=[IO.StreamReader]::new($entry.Open())
    try { $version=$reader.ReadToEnd().Trim() } finally { $reader.Dispose() }
} finally { $archive.Dispose() }
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Version del ZIP invalida.' }
if ($DownloadLatest -and $version -ne $latest.Version) { throw 'Version de descarga incorrecta.' }
Expand-ValidatedGamePackage $Package $stage $version | Out-Null
$candidates=@(
    "${env:ProgramFiles(x86)}/Inno Setup 6/ISCC.exe",
    "$env:ProgramFiles/Inno Setup 6/ISCC.exe",
    "$env:LOCALAPPDATA/Programs/Inno Setup 6/ISCC.exe"
)
$command=Get-Command ISCC.exe -ErrorAction SilentlyContinue
if ($command) { $candidates=@($command.Source)+$candidates }
$iscc=$candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (!$iscc) { throw 'Instala Inno Setup 6, o descarga el instalador generado por GitHub Actions.' }
& $iscc "/DPackageRoot=$stage" (Join-Path $root 'ArenaColiseum_Installer.iss')
if ($LASTEXITCODE) { throw 'Fallo Inno Setup.' }
Write-Output "Instalador v$version listo: $output/ArenaColiseum_Setup.exe. No se recompilo el juego."
