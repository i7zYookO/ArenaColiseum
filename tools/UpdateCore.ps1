Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-LatestGameRelease([string]$Root) {
    $config = Get-Content -LiteralPath (Join-Path $Root 'update-config.json') -Raw | ConvertFrom-Json
    if ($config.repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') { throw 'Configura repository (usuario/repositorio) en update-config.json.' }
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ 'User-Agent'='ArenaColiseum-Updater'; 'Accept'='application/vnd.github+json'; 'X-GitHub-Api-Version'='2022-11-28' }
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$($config.repository)/releases/latest" -Headers $headers -TimeoutSec 12
    if ($release.tag_name -notmatch '^v?(\d+\.\d+\.\d+)$') { throw 'La release debe usar un tag vMAJOR.MINOR.PATCH.' }
    $version = $Matches[1]
    $asset = @($release.assets | Where-Object { $_.name -eq $config.asset })
    if ($asset.Count -ne 1) { throw 'No se encontro el ZIP de Windows en la release.' }
    $url = [Uri]$asset[0].browser_download_url
    if ($url.Scheme -ne 'https' -or $url.Host -ne 'github.com' -or !$url.AbsolutePath.StartsWith("/$($config.repository)/releases/download/",[StringComparison]::OrdinalIgnoreCase)) { throw 'URL de descarga no permitida.' }
    if (!$asset[0].PSObject.Properties['digest'] -or $asset[0].digest -notmatch '^sha256:([0-9a-fA-F]{64})$') { throw 'GitHub no proporciono un digest SHA256 valido.' }
    return @{ Version=$version; Url=$url.AbsoluteUri; Hash=$Matches[1]; Size=[long]$asset[0].size }
}

function Expand-ValidatedGamePackage([string]$Zip, [string]$Stage, [string]$ExpectedVersion) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive=[IO.Compression.ZipFile]::OpenRead($Zip)
    $seen=@{}; $total=0L
    try {
        foreach($entry in $archive.Entries) {
            $name=$entry.FullName.Replace('\','/')
            if ($name.EndsWith('/')) { continue }
            if ($name -match '(^/|:|(^|/)\.\.?(/|$)|[\x00-\x1f])') { throw 'Ruta insegura en ZIP.' }
            $allowed=$name -match '^(ArenaColiseum\.exe|version\.txt|build-flavor\.txt|update-config\.json|Jugar\.bat|Actualizar\.ps1|Configurar_Red\.bat|tools/UpdateCore\.ps1)$' -or $name -match '^(media|assets)/[A-Za-z0-9_./ -]+\.(png|wav|mp3|ogg|txt|md)$'
            if (!$allowed -or $seen.ContainsKey($name)) { throw "Archivo no permitido o duplicado: $name" }
            $seen[$name]=$true
            $total += $entry.Length
            if ($total -gt 1GB -or $entry.Length -gt 512MB) { throw 'ZIP excede el limite de tamano.' }
            $destination=[IO.Path]::GetFullPath((Join-Path $Stage $name))
            $prefix=[IO.Path]::GetFullPath($Stage)+[IO.Path]::DirectorySeparatorChar
            if (!$destination.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)) { throw 'Ruta fuera de staging.' }
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination)) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$destination,$false)
        }
    } finally { $archive.Dispose() }
    foreach($required in @('ArenaColiseum.exe','version.txt','build-flavor.txt','Jugar.bat','Actualizar.ps1','update-config.json','tools/UpdateCore.ps1')) {
        if (!$seen.ContainsKey($required)) { throw "ZIP incompleto: $required" }
    }
    if ((Get-Content -LiteralPath (Join-Path $Stage 'version.txt') -Raw).Trim() -ne $ExpectedVersion) { throw 'Version del ZIP no coincide con release.' }
    if ((Get-Content -LiteralPath (Join-Path $Stage 'build-flavor.txt') -Raw).Trim() -ne 'public') { throw 'No se permite distribuir una compilacion admin.' }
    return @($seen.Keys)
}

function Install-GamePackage([string]$Root,[string]$Stage,[string[]]$Files,[string]$Backup) {
    $applied=[Collections.Generic.List[string]]::new()
    $rootPrefix=[IO.Path]::GetFullPath($Root)+[IO.Path]::DirectorySeparatorChar
    try {
        # Keep installation repository pinned. Install version marker last.
        foreach($name in @($Files | Where-Object {$_ -ne 'version.txt' -and $_ -ne 'update-config.json'}) + @('version.txt')) {
            $dest=[IO.Path]::GetFullPath((Join-Path $Root $name))
            if (!$dest.StartsWith($rootPrefix,[StringComparison]::OrdinalIgnoreCase)) { throw 'Destino fuera de la instalacion.' }
            # Refuse directory junctions/symlinks anywhere in the target chain.
            $ancestor=$dest
            while($ancestor.Length -ge $Root.Length) {
                if ((Test-Path -LiteralPath $ancestor) -and ((Get-Item -LiteralPath $ancestor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Destino contiene enlace o junction.' }
                $ancestor=[IO.Path]::GetDirectoryName($ancestor)
                if (!$ancestor) { break }
            }
            $back=Join-Path $Backup $name
            if (Test-Path -LiteralPath $dest) {
                [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($back)) | Out-Null
                Copy-Item -LiteralPath $dest -Destination $back
            }
            $applied.Add($name)
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest)) | Out-Null
            Copy-Item -LiteralPath (Join-Path $Stage $name) -Destination $dest -Force
        }
    } catch {
        $failure=$_
        $applied.Reverse()
        foreach($name in $applied) {
            $dest=Join-Path $Root $name; $back=Join-Path $Backup $name
            if (Test-Path -LiteralPath $back) { Copy-Item -LiteralPath $back -Destination $dest -Force }
            elseif (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Force }
        }
        throw $failure
    }
}
