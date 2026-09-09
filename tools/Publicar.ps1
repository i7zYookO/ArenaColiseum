param([switch]$Publish,[string]$Repository='', [string]$BuildDirectory='build-public')
$ErrorActionPreference='Stop'
$logDir=Join-Path $env:LOCALAPPDATA 'ArenaColiseum'
[IO.Directory]::CreateDirectory($logDir) | Out-Null
Start-Transcript -Path (Join-Path $logDir 'publish.log') -Force | Out-Null
$root=Split-Path $PSScriptRoot -Parent
Set-Location -LiteralPath $root
if ($Repository -and $Repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') { throw 'Repository debe ser usuario/repositorio.' }
$version=(Get-Content -LiteralPath (Join-Path $root 'version.txt') -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'version.txt debe contener MAJOR.MINOR.PATCH.' }
# Always compile a public binary from source, even when invoked by the admin build.
& cmake -S $root -B $BuildDirectory -DARENA_ADMIN=OFF -DBUILD_TESTING=ON --log-level=WARNING
if ($LASTEXITCODE) { throw 'Fallo CMake.' }
# FetchContent can reconfigure raylib while several Visual Studio projects start.
# Build sequentially so those projects do not contend for the same MSBuild logs.
& cmake --build $BuildDirectory --config Release --parallel 1
if ($LASTEXITCODE) { throw 'Fallo compilacion.' }
& ctest --test-dir $BuildDirectory -C Release --output-on-failure
if ($LASTEXITCODE) { throw 'Fallaron las pruebas; no se crea release.' }
$binary=Join-Path $BuildDirectory 'Release/ArenaColiseum.exe'
if (!(Test-Path -LiteralPath $binary)) { $binary=Join-Path $BuildDirectory 'ArenaColiseum.exe' }
$flavor=(Get-Content -LiteralPath (Join-Path (Split-Path $binary) 'build-flavor.txt') -Raw).Trim()
if ($flavor -ne 'public') { throw 'No se puede publicar un binario admin.' }
$output=Join-Path $root 'release_output'
[IO.Directory]::CreateDirectory($output) | Out-Null
$stage=Join-Path $output ('package-'+[Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory((Join-Path $stage 'tools')) | Out-Null
Copy-Item -LiteralPath $binary -Destination (Join-Path $stage 'ArenaColiseum.exe')
foreach($file in @('version.txt','Jugar.bat','Actualizar.ps1','update-config.json','Configurar_Red.bat','tools/UpdateCore.ps1')) {
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination (Join-Path $stage $file)
}
[IO.File]::WriteAllText((Join-Path $stage 'build-flavor.txt'),'public')
if ($Repository) {
    @{repository=$Repository;asset='ArenaColiseum-win-x64.zip'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'update-config.json') -Encoding UTF8
}
foreach($folder in @('media','assets')) {
    if (Test-Path -LiteralPath (Join-Path $root $folder)) {
        foreach($file in Get-ChildItem -LiteralPath (Join-Path $root $folder) -File -Recurse) {
            if ($file.Extension -notmatch '^\.(png|wav|mp3|ogg|txt|md)$') { continue }
            $relative=$file.FullName.Substring($root.Length+1)
            $dest=Join-Path $stage $relative
            [IO.Directory]::CreateDirectory((Split-Path $dest)) | Out-Null
            Copy-Item -LiteralPath $file.FullName -Destination $dest
        }
    }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=Join-Path $output 'ArenaColiseum-win-x64.zip'
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip }
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip)
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath (Join-Path $output 'SHA256SUMS.txt') -Value "$hash  ArenaColiseum-win-x64.zip" -Encoding ASCII
Write-Output "Paquete PUBLICO listo: $zip (v$version)"
if ($Publish) {
    if (!$Repository) { $Repository=(Get-Content -LiteralPath (Join-Path $root 'update-config.json') -Raw | ConvertFrom-Json).repository }
    if ($Repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') { throw 'Configura Repository antes de publicar.' }
    $gh=(Get-Command gh -ErrorAction SilentlyContinue).Source
    if (!$gh) {
        $ghCandidates=@(
            (Join-Path $env:ProgramFiles 'GitHub CLI/gh.exe'),
            (Join-Path $env:LOCALAPPDATA 'Programs/GitHub CLI/gh.exe'),
            (Join-Path $env:LOCALAPPDATA 'Microsoft/WinGet/Links/gh.exe')
        )
        $gh=$ghCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    }
    if (!$gh) { throw 'Instala GitHub CLI y ejecuta gh auth login; tambien puedes subir el ZIP en github.com.' }
    & $gh release create "v$version" $zip (Join-Path $output 'SHA256SUMS.txt') --repo $Repository --verify-tag --title "Arena Coliseum $version" --generate-notes
    if ($LASTEXITCODE) { throw 'No se pudo publicar. Verifica autenticacion y que el tag ya exista en GitHub.' }
}

Stop-Transcript | Out-Null
