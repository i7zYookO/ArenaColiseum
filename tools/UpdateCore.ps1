Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-UpdateNetworkError($Failure) {
    $message=$Failure.Exception.Message
    if ($message -match 'resolved|resolve|resolv|NameResolution') { return "DNS: no se pudo resolver el servidor. $message" }
    if ($message -match '403|429') { return "GitHub rechazo la consulta (limite de solicitudes o acceso). $message" }
    if ($message -match 'SSL|TLS|trust|certificate|certificado') { return "TLS: revisa fecha/hora de Windows y certificados. $message" }
    if ($message -match 'timed out|timeout|tiempo') { return "Tiempo de espera agotado al contactar el servidor. $message" }
    return $message
}

# Small window while files are downloaded: the game is closed at that moment.
function Show-UpdateWindow([string]$Version) {
    try {
        $state=[hashtable]::Synchronized(@{Close=$false;Version=$Version})
        $space=[runspacefactory]::CreateRunspace(); $space.ApartmentState='STA'; $space.Open()
        $space.SessionStateProxy.SetVariable('state',$state)
        $shell=[powershell]::Create(); $shell.Runspace=$space
        [void]$shell.AddScript({
            Add-Type -AssemblyName System.Windows.Forms, System.Drawing
            $form=[Windows.Forms.Form]::new(); $form.Text='Arena Coliseum'; $form.ClientSize=[Drawing.Size]::new(400,110)
            $form.FormBorderStyle='FixedDialog'; $form.ControlBox=$false; $form.StartPosition='CenterScreen'; $form.TopMost=$true
            $form.BackColor=[Drawing.Color]::FromArgb(34,29,62); $form.ForeColor=[Drawing.Color]::White
            $label=[Windows.Forms.Label]::new(); $label.Text="Actualizando a la version $($state.Version)...`nEl juego se abre solo al terminar."
            $label.Font=[Drawing.Font]::new('Segoe UI',11); $label.SetBounds(20,16,360,48)
            $bar=[Windows.Forms.ProgressBar]::new(); $bar.Style='Marquee'; $bar.SetBounds(20,74,360,16)
            $form.Controls.AddRange(@($label,$bar))
            $timer=[Windows.Forms.Timer]::new(); $timer.Interval=150
            $timer.Add_Tick({ if ($state.Close) { $timer.Stop(); $form.Close() } }); $timer.Start()
            [void]$form.ShowDialog()
        })
        return @{State=$state;Shell=$shell;Task=$shell.BeginInvoke();Space=$space}
    } catch { return $null }  # purely informative: never stops an update
}
function Close-UpdateWindow($Window) {
    if (!$Window) { return }
    $Window.State.Close=$true
    try { if ($Window.Task.AsyncWaitHandle.WaitOne(3000)) { $Window.Shell.Dispose(); $Window.Space.Dispose() } } catch { }
}

function Get-LatestGameRelease([string]$Root) {
    $config = Get-Content -LiteralPath (Join-Path $Root 'update-config.json') -Raw | ConvertFrom-Json
    if ($config.repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') { throw 'Configura repository (usuario/repositorio) en update-config.json.' }
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ 'User-Agent'='ArenaColiseum-Updater'; 'Accept'='application/vnd.github+json'; 'X-GitHub-Api-Version'='2022-11-28' }
    $failures=[Collections.Generic.List[string]]::new()
    # API remains first for compatibility with releases predating the manifest.
    # The separate HTTPS manifest also works when api.github.com is unavailable
    # or its unauthenticated per-IP quota is exhausted. Never trust cached status.
    foreach($source in @('api','manifest','api')) {
        try {
            if ($source -eq 'api') {
                $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$($config.repository)/releases/latest" -Headers $headers -TimeoutSec 8
            } else {
                $manifest=Invoke-RestMethod -Uri "https://github.com/$($config.repository)/releases/latest/download/arena-update.json" -Headers @{'User-Agent'='ArenaColiseum-Updater';'Cache-Control'='no-cache'} -TimeoutSec 8
                $release=[pscustomobject]@{tag_name=('v'+$manifest.version);assets=@([pscustomobject]@{
                    name=$config.asset;browser_download_url=$manifest.url;digest=('sha256:'+$manifest.sha256);size=$manifest.size
                })}
            }
            return ConvertTo-GameRelease $release $config
        } catch { $failures.Add("${source}: $(Get-UpdateNetworkError $_)") }
    }
    throw ($failures -join ' | ')
}

function ConvertTo-GameRelease($release,$config) {
    if ($release.tag_name -notmatch '^v?(\d+\.\d+\.\d+)$') { throw 'La release debe usar un tag vMAJOR.MINOR.PATCH.' }
    $version = $Matches[1]
    $asset = @($release.assets | Where-Object { $_.name -eq $config.asset })
    if ($asset.Count -ne 1) { throw 'No se encontro el ZIP de Windows en la release.' }
    $url = [Uri]$asset[0].browser_download_url
    $expectedPath="/$($config.repository)/releases/download/$($release.tag_name)/$($config.asset)"
    if ($url.Scheme -ne 'https' -or $url.Host -ne 'github.com' -or $url.AbsolutePath -cne $expectedPath -or $url.Query -or $url.Fragment -or $url.UserInfo -or !$url.IsDefaultPort) { throw 'URL de descarga no permitida.' }
    if (!$asset[0].PSObject.Properties['digest'] -or $asset[0].digest -notmatch '^sha256:([0-9a-fA-F]{64})$') { throw 'GitHub no proporciono un digest SHA256 valido.' }
    $hash=$Matches[1]
    if ([long]$asset[0].size -le 0 -or [long]$asset[0].size -gt 512MB) { throw 'Tamano de descarga fuera de limites.' }
    return @{ Version=$version; Url=$url.AbsoluteUri; Hash=$hash; Size=[long]$asset[0].size }
}

function Save-GameDownload([string]$Url,[string]$Destination) {
    for($attempt=1;$attempt -le 3;$attempt++) {
        try {
            Invoke-WebRequest -Uri $Url -OutFile $Destination -UseBasicParsing -TimeoutSec 120 -Headers @{'User-Agent'='ArenaColiseum-Updater'}
            return
        } catch { if ($attempt -eq 3) { throw }; Start-Sleep -Seconds $attempt }
    }
}

function Write-GameDiagnostics([string]$Root,[string]$PlayitEndpoint='') {
    $lines=[Collections.Generic.List[string]]::new()
    $lines.Add("Arena Coliseum - $(Get-Date -Format o)")
    $lines.Add("Windows: $([Environment]::OSVersion.VersionString); SO 64 bits: $([Environment]::Is64BitOperatingSystem); PowerShell: $($PSVersionTable.PSVersion)")
    $lines.Add("Instalacion: $Root")
    foreach($name in @('ArenaColiseum.exe','Actualizar.ps1','tools/UpdateCore.ps1','update-config.json','version.txt','build-flavor.txt')) {
        $lines.Add("${name}: $(Test-Path -LiteralPath (Join-Path $Root $name))")
    }
    try { $lines.Add("Version local: $((Get-Content -LiteralPath (Join-Path $Root 'version.txt') -Raw).Trim())") } catch { $lines.Add($_.Exception.Message) }
    foreach($server in @('api.github.com','github.com','api.playit.gg')) {
        try { $addresses=[Net.Dns]::GetHostAddresses($server); $lines.Add("DNS ${server}: $($addresses.IPAddressToString -join ', ')") }
        catch { $lines.Add("DNS ${server}: $($_.Exception.Message)") }
    }
    try { $latest=Get-LatestGameRelease $Root; $lines.Add("GitHub OK: version $($latest.Version)") }
    catch { $lines.Add("GitHub ERROR: $($_.Exception.Message)") }
    try {
        $response=Invoke-WebRequest -Uri 'https://api.playit.gg' -UseBasicParsing -TimeoutSec 8
        $lines.Add("Playit HTTPS: $($response.StatusCode) (no verifica el tunel UDP)")
    } catch {
        if ($_.Exception.Response) { $lines.Add("Playit responde HTTP: $([int]$_.Exception.Response.StatusCode) (no verifica autenticacion ni tunel)") }
        else { $lines.Add("Playit HTTPS ERROR: $(Get-UpdateNetworkError $_)") }
    }
    $agents=@(Get-Process -Name '*playit*' -ErrorAction SilentlyContinue)
    $lines.Add("Procesos Playit: $($agents.Name -join ', ') (proceso activo no significa agente Online)")
    try {
        $listeners=@(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction Stop)
        foreach($listener in $listeners) { $lines.Add("UDP local: $($listener.LocalAddress):7777 PID $($listener.OwningProcess)") }
    } catch { $lines.Add('No se pudo confirmar un socket UDP 7777. Abre Host en el juego y repite.') }
    if ($PlayitEndpoint) {
        if ($PlayitEndpoint -match '^([A-Za-z0-9.-]+):(\d{1,5})$' -and [int]$Matches[2] -ge 1 -and [int]$Matches[2] -le 65535) {
            $server=$Matches[1]; $port=$Matches[2]
            try {
                foreach($address in [Net.Dns]::GetHostAddresses($server)) {
                    if ($address.AddressFamily -eq [Net.Sockets.AddressFamily]::InterNetwork) { $lines.Add("Direccion para Unirse: ${address}:$port") }
                }
            } catch { $lines.Add("DNS del tunel ERROR: $($_.Exception.Message)") }
        } else { $lines.Add('Direccion Playit invalida; usa hostname:puerto o IPv4:puerto.') }
    }
    $lines.Add('Tunel esperado: Custom UDP, 1 puerto, destino 127.0.0.1:7777 si agente y Host estan en la misma PC; Proxy Protocol desactivado.')
    $lines.Add('La conectividad publica solo queda probada cuando otro jugador entra al lobby por la direccion publica.')
    $directory=Join-Path $env:LOCALAPPDATA 'ArenaColiseum'
    [IO.Directory]::CreateDirectory($directory) | Out-Null
    $path=Join-Path $directory 'diagnostico.txt'
    $lines | Set-Content -LiteralPath $path -Encoding UTF8
    $lines | Write-Output
    Write-Output "Reporte: $path"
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
