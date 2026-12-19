; The Windows installer. make-installer.ps1 runs this on the package from the zip: it installs that
; tree and builds nothing. The game asks for the disc itself on first launch.
#define AppVersion GetEnv("VERDITE_VERSION")
#define Stage      GetEnv("VERDITE_STAGE")
#define OutDir     GetEnv("VERDITE_OUT")
#if AppVersion == "" || Stage == "" || OutDir == ""
  #error Run packaging\windows\make-installer.ps1 rather than iscc directly.
#endif

[Setup]
; How Windows tells an upgrade of Verdite1 from another program. Never change it, and never give
; another port this one.
AppId={{6F0E4B1C-3A7D-4C52-9E18-B2D7A45C1F60}
AppName=Verdite1
AppVersion={#AppVersion}
AppPublisher=Voicedrew11
AppPublisherURL=https://github.com/Voicedrew11/verdite1
AppUpdatesURL=https://github.com/Voicedrew11/verdite1/releases
; Per user, in %LOCALAPPDATA%\Programs\Verdite1: no administrator, and the game can keep its "data"
; folder beside it.
PrivilegesRequired=lowest
DefaultDirName={autopf}\Verdite1
DefaultGroupName=Verdite1
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\verdite1.exe
OutputDir={#OutDir}
OutputBaseFilename=Verdite1-{#AppVersion}-win-x64-setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
LicenseFile={#Stage}\licenses\Verdite1-MIT.txt

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

; An upgrade drops what the last version shipped and a new one may not, as Verdite2's and Verdite3's
; do. The game's "data" folder is not in the list: it stays, as do saves in the user folder.
[InstallDelete]
Type: filesandordirs; Name: "{app}\mods"
Type: filesandordirs; Name: "{app}\licenses"

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Verdite1"; Filename: "{app}\verdite1-launcher.exe"
Name: "{group}\Verdite1 launcher (English, saves folder)"; Filename: "{app}\verdite1-launcher.exe"; Parameters: "--launcher"
Name: "{autodesktop}\Verdite1"; Filename: "{app}\verdite1-launcher.exe"; Tasks: desktopicon

; The mods site's install links (verdite1://install/<id>), for this user, as the launcher writes them at each start
; (launcher/link_registration_windows.cpp); an uninstall takes them away.
[Registry]
Root: HKCU; Subkey: "Software\Classes\verdite1"; ValueType: string; ValueName: ""; ValueData: "URL:Verdite1 mod install link"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\verdite1"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\verdite1\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{app}\verdite1-launcher.exe"",0"
Root: HKCU; Subkey: "Software\Classes\verdite1\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\verdite1-launcher.exe"" ""%1"""

[Run]
Filename: "{app}\verdite1-launcher.exe"; Description: "{cm:LaunchProgram,Verdite1}"; Flags: nowait postinstall skipifsilent
; The launcher updating itself runs this installer silently with /VERDITE1RELAUNCH, and the new
; launcher starts once it is done (launcher/installation_windows.cpp).
Filename: "{app}\verdite1-launcher.exe"; Flags: nowait; Check: RelaunchAsked

[Code]
function RelaunchAsked: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/VERDITE1RELAUNCH') = 0 then
      Result := True;
end;
