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
; Per user: installing never asks for an administrator.
PrivilegesRequired=lowest
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableDirPage=yes
DisableReadyPage=yes
WizardStyle=modern
SetupIconFile={#SourceBase}\assets_icon\arena.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo en el escritorio"; GroupDescription: "Opciones adicionales:"
Name: "lanrule"; Description: "Permitir entradas directas en la red de casa (pide administrador; con codigo de sala no hace falta)"; GroupDescription: "Opciones adicionales:"; Flags: unchecked

[Files]
Source: "{#PackageRoot}\*"; DestDir: "{app}"; Excludes: "update-config.json"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PackageRoot}\update-config.json"; DestDir: "{app}"; Flags: onlyifdoesntexist

[Icons]
Name: "{group}\{#MyAppName}";          Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"
Name: "{group}\Permitir red de casa"; Filename: "{app}\Configurar_Red.bat"; WorkingDir: "{app}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Jugar ahora"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent


[UninstallRun]
Filename: "{app}\Configurar_Red.bat"; Parameters: "--remove --no-pause"; WorkingDir: "{app}"; Flags: runhidden waituntilterminated; RunOnceId: "ArenaFirewallRemove"; Tasks: lanrule

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  NetworkScript: String;
  ResultCode: Integer;
  ErrorText: String;
begin
  if (CurStep <> ssPostInstall) or (not WizardIsTaskSelected('lanrule')) then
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
      'El juego fue instalado. Con codigo de sala puedes jugar igual. Para entrar por ' +
      'direccion en casa, usa "Permitir red de casa" del menu Inicio.',
      mbError, MB_OK, IDOK);
end;
