; Inno Setup script for AFD Gate.
; Build with: ISCC.exe Installer\AFDGate.iss
; Expects the packaged files in release\ beside this project.

#define AppName      "AFD Gate"
#define AppShortName "AFD Gate"
#define AppVersion   "2.0.0"
#define Publisher    "Amanorsac Studio"
#define PluginBundle "AFD Gate.vst3"

[Setup]
AppId={{7B4C1E92-3F58-4A6D-9C11-4D72A0E5B310}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#Publisher}
AppComments=Amanorsac Frequency Dependent Gate
DefaultDirName={localappdata}\Programs\{#Publisher}\{#AppShortName}
DefaultGroupName={#Publisher}
DisableProgramGroupPage=yes
DisableDirPage=yes
; The product was renamed during development. Without this, an upgrade reuses the old
; "Drum Gate" directory recorded against the same AppId.
UsePreviousAppDir=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename={#AppName} {#AppVersion} Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#AppName} {#AppVersion}
UninstallDisplayIcon={app}\{#AppName}.exe
LicenseFile=License.txt
SetupLogging=yes

[Types]
Name: "full";   Description: "VST3 plugin and standalone application"
Name: "plugin"; Description: "VST3 plugin only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plugin";            Types: full plugin custom; Flags: fixed
Name: "standalone"; Description: "Standalone application"; Types: full

[Tasks]
Name: "startmenu"; Description: "Create a Start Menu shortcut for the standalone application"; Components: standalone

[Dirs]
Name: "{localappdata}\Programs\Common\VST3\{#Publisher}"; Components: vst3

[Files]
; The VST3 is a bundle folder, so the whole tree goes across.
Source: "..\release\{#PluginBundle}\*"; \
    DestDir: "{localappdata}\Programs\Common\VST3\{#Publisher}\{#PluginBundle}"; \
    Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3

Source: "..\release\{#AppName}.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: standalone

Source: "..\release\README.md";       DestDir: "{app}"; Flags: ignoreversion
Source: "..\release\CHANGELOG.md";    DestDir: "{app}"; Flags: ignoreversion
Source: "..\release\THIRD_PARTY_NOTICES.md";  DestDir: "{app}"; Flags: ignoreversion
Source: "..\release\docs\*";          DestDir: "{app}\docs";     Flags: ignoreversion recursesubdirs
Source: "..\release\licenses\*";      DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\{#AppName}";      Filename: "{app}\{#AppName}.exe"; Components: standalone; Tasks: startmenu
Name: "{group}\{#AppShortName} read me"; Filename: "{app}\README.md"; Tasks: startmenu

[Run]
Filename: "{app}\{#AppName}.exe"; Description: "Launch the standalone application"; \
    Flags: nowait postinstall skipifsilent; Components: standalone

[UninstallDelete]
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\{#Publisher}\{#PluginBundle}"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  Bundle, Legacy: String;
begin
  if CurStep = ssInstall then
  begin
    // Remove any previous bundle so files dropped in a later version cannot linger.
    Bundle := ExpandConstant('{localappdata}\Programs\Common\VST3\{#Publisher}\{#PluginBundle}');
    if DirExists(Bundle) then
      DelTree(Bundle, True, True, True);

    // Earlier development builds were called Amanorsac Drum Gate. Remove that bundle
    // too, or a DAW scan finds both and lists the plugin twice.
    Bundle := ExpandConstant('{localappdata}\Programs\Common\VST3\{#Publisher}\Amanorsac Drum Gate.vst3');
    if DirExists(Bundle) then
      DelTree(Bundle, True, True, True);

    // And the old program directory, which is no longer {app}.
    Legacy := ExpandConstant('{localappdata}\Programs\{#Publisher}\Drum Gate');
    if DirExists(Legacy) and (CompareText(Legacy, ExpandConstant('{app}')) <> 0) then
      DelTree(Legacy, True, True, True);
  end;
end;
