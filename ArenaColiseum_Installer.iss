; ============================================================
;  Arena Coliseum - Script de instalador (Inno Setup 6)
; ============================================================

#define MyAppName "Arena Coliseum"
#define VersionFile FileOpen(SourcePath + "version.txt")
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
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableProgramGroupPage=yes
DisableWelcomePage=no

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo en el escritorio"; GroupDescription: "Opciones adicionales:"

[Files]
Source: "{#SourceBase}\build\Release\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\MenuSong.mp3";                     DestDir: "{app}\media\sfx";            Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\BlipSelectionsMenus.wav";    DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\Hit.wav";                    DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\Jump.wav";                   DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\Pickup.wav";                 DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\ShootGrenadeShooter.wav";   DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\ShootRiffle.wav";           DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\ShootSniper.wav";           DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\media\sfx\Bfxr\ShootShotgun1.wav";         DestDir: "{app}\media\sfx\Bfxr";       Flags: ignoreversion
Source: "{#SourceBase}\PRUEBA_LAN.md";                              DestDir: "{app}";                        Flags: ignoreversion
Source: "{#SourceBase}\Probar_LAN_Local.bat";                       DestDir: "{app}";                        Flags: ignoreversion
Source: "{#SourceBase}\Configurar_Red.bat";                         DestDir: "{app}";                        Flags: ignoreversion
Source: "{#SourceBase}\01_INSTALAR_Y_COMPARTIR_CON_AMIGOS.md";      DestDir: "{app}";                        Flags: ignoreversion
Source: "{#SourceBase}\02_JUGAR_PARTIDA_DE_PRUEBA_LAN.md";          DestDir: "{app}";                        Flags: ignoreversion

Source: "{#SourceBase}\Jugar.bat"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceBase}\Actualizar.ps1"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceBase}\version.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceBase}\build\Release\build-flavor.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceBase}\update-config.json"; DestDir: "{app}"; Flags: onlyifdoesntexist
Source: "{#SourceBase}\tools\UpdateCore.ps1"; DestDir: "{app}\tools"; Flags: ignoreversion
Source: "{#SourceBase}\assets\*"; DestDir: "{app}\assets"; Flags: ignoreversion recursesubdirs createallsubdirs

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
