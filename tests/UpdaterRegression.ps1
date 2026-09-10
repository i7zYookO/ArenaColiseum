$ErrorActionPreference='Stop'
. (Join-Path (Split-Path $PSScriptRoot -Parent) 'tools/UpdateCore.ps1')
Add-Type -AssemblyName System.IO.Compression.FileSystem
$testRoot=Join-Path ([IO.Path]::GetTempPath()) ('ArenaUpdaterTest-'+[Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($testRoot) | Out-Null
function Assert($Condition,[string]$Message) { if (!$Condition) { throw $Message } }
function Make-Zip([string]$Name,[hashtable]$Files) {
    $path=Join-Path $testRoot $Name
    $zip=[IO.Compression.ZipFile]::Open($path,'Create')
    try { foreach($key in $Files.Keys) { $entry=$zip.CreateEntry($key); $writer=[IO.StreamWriter]::new($entry.Open()); $writer.Write($Files[$key]); $writer.Dispose() } }
    finally { $zip.Dispose() }
    return $path
}
$valid=@{'ArenaColiseum.exe'='fake-test-binary';'version.txt'='1.2.0';'build-flavor.txt'='public';'Jugar.bat'='launcher';'Actualizar.ps1'='script';'update-config.json'='{}';'tools/UpdateCore.ps1'='core'}
$zip=Make-Zip 'valid.zip' $valid
$stage=Join-Path $testRoot 'stage'
$files=Expand-ValidatedGamePackage $zip $stage '1.2.0'
Assert ($files.Count -eq 7) 'Valid package rejected'
$dest=Join-Path $testRoot 'installed'; [IO.Directory]::CreateDirectory($dest) | Out-Null
Set-Content -LiteralPath (Join-Path $dest 'ArenaColiseum.exe') -Value 'old'
Set-Content -LiteralPath (Join-Path $dest 'version.txt') -Value '1.1.0'
Set-Content -LiteralPath (Join-Path $dest 'update-config.json') -Value 'pinned-repo'
Set-Content -LiteralPath (Join-Path $dest 'custom_map.acmap') -Value 'my-map'
Install-GamePackage $dest $stage $files (Join-Path $testRoot 'backup')
Assert ((Get-Content -LiteralPath (Join-Path $dest 'version.txt') -Raw).Trim() -eq '1.2.0') 'Version not installed'
Assert ((Get-Content -LiteralPath (Join-Path $dest 'custom_map.acmap') -Raw).Trim() -eq 'my-map') 'User map modified'
Assert ((Get-Content -LiteralPath (Join-Path $dest 'update-config.json') -Raw).Trim() -eq 'pinned-repo') 'Repository pin modified'
foreach($case in @('traversal','admin','version','incomplete','script')) {
    $data=$valid.Clone()
    switch($case) {
        traversal { $data['../outside.txt']='bad' }
        admin { $data['build-flavor.txt']='admin' }
        version { $data['version.txt']='9.9.9' }
        incomplete { $data.Remove('ArenaColiseum.exe') }
        script { $data['assets/evil.ps1']='bad' }
    }
    $bad=Make-Zip "$case.zip" $data; $rejected=$false
    try { Expand-ValidatedGamePackage $bad (Join-Path $testRoot $case) '1.2.0' | Out-Null } catch { $rejected=$true }
    Assert $rejected "Unsafe package accepted: $case"
}
# Force a failure after a successful overwrite; verify rollback restores the old binary.
Set-Content -LiteralPath (Join-Path $dest 'ArenaColiseum.exe') -Value 'old-for-rollback'
$failed=$false
try { Install-GamePackage $dest $stage @('ArenaColiseum.exe','missing-file.png') (Join-Path $testRoot 'rollback') } catch { $failed=$true }
Assert $failed 'Expected installation failure'
Assert ((Get-Content -LiteralPath (Join-Path $dest 'ArenaColiseum.exe') -Raw).Trim() -eq 'old-for-rollback') 'Rollback failed'
# Exercise GitHub metadata parsing against controlled responses without external credentials or a test repository.
Set-Content -LiteralPath (Join-Path $testRoot 'update-config.json') -Value '{"repository":"example/arena","asset":"ArenaColiseum-win-x64.zip"}'
$script:releaseFixture=[pscustomobject]@{
    tag_name='v1.2.0'
    assets=@([pscustomobject]@{name='ArenaColiseum-win-x64.zip';browser_download_url='https://github.com/example/arena/releases/download/v1.2.0/ArenaColiseum-win-x64.zip';digest=('sha256:'+('a'*64));size=100})
}
function Invoke-RestMethod { param($Uri,$Headers,$TimeoutSec) return $script:releaseFixture }
$metadata=Get-LatestGameRelease $testRoot
Assert ($metadata.Version -eq '1.2.0' -and $metadata.Hash -eq ('a'*64)) 'Release version/digest parsing'
$script:releaseFixture.assets[0].browser_download_url='https://example.org/untrusted.zip'
$rejected=$false
try { Get-LatestGameRelease $testRoot | Out-Null } catch { $rejected=$true }
Assert $rejected 'Untrusted release URL accepted'
Remove-Item Function:\Invoke-RestMethod
# API failure must use the public manifest without accepting a different repo.
$script:requests=[Collections.Generic.List[string]]::new()
$script:badManifest=$false
function Invoke-RestMethod {
    param($Uri,$Headers,$TimeoutSec)
    $script:requests.Add($Uri)
    if ($Uri -like 'https://api.github.com/*') { throw '403 rate limit' }
    $repo=if ($script:badManifest) {'attacker/other'} else {'example/arena'}
    return [pscustomobject]@{version='1.2.0';url="https://github.com/$repo/releases/download/v1.2.0/ArenaColiseum-win-x64.zip";sha256=('b'*64);size=200}
}
$metadata=Get-LatestGameRelease $testRoot
Assert ($metadata.Version -eq '1.2.0' -and $metadata.Hash -eq ('b'*64)) 'Manifest fallback failed'
Assert ($script:requests.Count -eq 2) 'Fallback did not stop after success'
$script:badManifest=$true
$rejected=$false
try { Get-LatestGameRelease $testRoot | Out-Null } catch { $rejected=$true }
Assert $rejected 'Manifest changed pinned repository'
Remove-Item Function:\Invoke-RestMethod
$script:attempts=0
function Invoke-WebRequest {
    param($Uri,$OutFile,[switch]$UseBasicParsing,$TimeoutSec,$Headers)
    $script:attempts++
    if ($script:attempts -lt 2) { throw 'connection reset' }
    Set-Content -LiteralPath $OutFile -Value 'complete'
}
Save-GameDownload 'https://github.com/example/download' (Join-Path $testRoot 'download.zip')
Assert ($script:attempts -eq 2) 'Download did not retry'
Remove-Item Function:\Invoke-WebRequest
Write-Output 'PASS: validation, rollback, manifest fallback, repository pinning, download retries'
