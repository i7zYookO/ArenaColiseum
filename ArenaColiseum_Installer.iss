; ============================================================
;  Arena Coliseum - Script de instalador (Inno Setup 6)
; ============================================================

#define MyAppName "Arena Coliseum"
#ifndef PackageRoot
  #error Define PackageRoot usando tools/CrearInstalador.ps1
#endif
#define VersionFile FileOpen(PackageRoot + "\version.txt")
#define MyAppVersion Trim(FileRead(VersionFile))
#expr FileClose(VersionFile)
#define MyAppExeName "ArenaColiseum.exe"
#define SourceBase SourcePath

[Setup]
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppName}
DefaultDirName={localappdata}\Programs\ArenaColiseum
DefaultGroupName={#MyAppName}
OutputDir={#SourceBase}\installer_output
OutputBaseFilename=ArenaColiseum_Setup
Compression=lzma2
SolidCompression=yes
; Keep the game per-user like version 1.0. The network helper requests UAC
; only for its narrowly-scoped firewall rule.
PrivilegesRequired=lowest
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableProgramGroupPage=yes
DisableWelcomePage=no

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo en el escritorio"; GroupDescription: "Opciones adicionales:"

[Files]
Source: "{#PackageRoot}\*"; DestDir: "{app}"; Excludes: "update-config.json"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PackageRoot}\update-config.json"; DestDir: "{app}"; Flags: onlyifdoesntexist

[Icons]
Name: "{group}\{#MyAppName}";          Filename: "{app}\Jugar.bat"; WorkingDir: "{app}"
Name: "{group}\Configurar red multijugador"; Filename: "{app}\Configurar_Red.bat"; WorkingDir: "{app}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\Jugar.bat"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Jugar.bat"; Description: "Abrir {#MyAppName} ahora"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\Configurar_Red.bat"; Parameters: "--remove --no-pause"; WorkingDir: "{app}"; Flags: runhidden waituntilterminated; RunOnceId: "ArenaFirewallRemove"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  NetworkScript: String;
  ResultCode: Integer;
  ErrorText: String;
begin
  if CurStep <> ssPostInstall then
    Exit;

  NetworkScript := ExpandConstant('{app}\Configurar_Red.bat');
  ErrorText := '';
  if not Exec(NetworkScript, '--no-pause', ExpandConstant('{app}'), SW_HIDE,
              ewWaitUntilTerminated, ResultCode) then
    ErrorText := 'No se pudo iniciar la configuracion de red: ' +
                 SysErrorMessage(ResultCode)
  else if ResultCode <> 0 then
    ErrorText := 'Windows no pudo crear el permiso de red (codigo ' +
                 IntToStr(ResultCode) + ').';

  if ErrorText <> '' then
    SuppressibleMsgBox(
      ErrorText + #13#10 + #13#10 +
      'El juego fue instalado. Ejecuta "Configurar red multijugador" ' +
      'desde el menu Inicio antes de actuar como Host.',
      mbError, MB_OK, IDOK);
end;
