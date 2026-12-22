; Inno Setup 6.7 script for AFD Gate. Follows the studio's installer standard.
; Build the Release targets first, then: ISCC.exe Installer\AFDGate.iss
; /DPreview makes a copy that needs no administrator and installs under %TEMP%,
; for looking at the pages. Never ship it.

#define AppName   "AFD Gate"
#define Publisher "Amanorsac Studio"
#define Bundle    "AFD Gate.vst3"
#define Art       "..\build\DrumGate_artefacts\Release"
#ifndef JucePath
  #define JucePath "C:\JUCE"
#endif

; CMakeLists.txt is the one place the version is written.
#define Handle FileOpen("..\CMakeLists.txt")
#define Line ""
#sub FindVersion
  #expr Line = FileRead(Handle)
  #if Pos("project(DrumGate VERSION ", Line) == 1
    #expr Line = StringChange(StringChange(Line, "project(DrumGate VERSION ", ""), ")", "")
    #define public AppVersion Trim(Line)
  #endif
#endsub
#for {0; !FileEof(Handle); 0} FindVersion
#expr FileClose(Handle)
#if GetVersionNumbersString(Art + "\Standalone\AFD Gate.exe") != AppVersion + ".0" || GetVersionNumbersString(Art + "\VST3\AFD Gate.vst3\Contents\x86_64-win\AFD Gate.vst3") != AppVersion + ".0"
  #error The built files do not carry the version in CMakeLists.txt. Rebuild first.
#endif

#ifdef Preview
  #define PluginDir "{%TEMP}\afd-preview\VST3"
#else
  #define PluginDir "{commoncf64}\VST3"
#endif

[Setup]
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#Publisher}
AppPublisherURL=https://amanorsac.studio
AppSupportURL=https://amanorsac.studio
VersionInfoVersion={#AppVersion}
VersionInfoDescription={#AppName} installer
#ifdef Preview
AppId=AFDGatePreview
DefaultDirName={%TEMP}\afd-preview\App
PrivilegesRequired=lowest
OutputDir=..\build\preview
OutputBaseFilename=preview
Uninstallable=no
#else
AppId={{7B4C1E92-3F58-4A6D-9C11-4D72A0E5B310}
DefaultDirName={commonpf64}\{#Publisher}\{#AppName}
; The shared VST3 folder and Program Files both need it. The first page says so.
PrivilegesRequired=admin
OutputDir=..\dist
OutputBaseFilename=AFDGate-{#AppVersion}-Windows
#endif
UsePreviousAppDir=yes
DisableWelcomePage=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2/max
SolidCompression=yes
SetupIconFile=art\AFDGate.ico
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\AFDGate.ico
LicenseFile=Licence.txt
SetupLogging=yes
WizardStyle=modern dark hidebevels
WizardSizePercent=120
WizardBackColor=#000000
WizardImageFile=art\banner.png
WizardImageBackColor=#000000
WizardSmallImageFile=art\icon-128.png
WizardSmallImageBackColor=#000000

[LangOptions]
DialogFontName=Inter
WelcomeFontName=Inter

[Messages]
SetupAppTitle=AFD Gate {#AppVersion}
SetupWindowTitle=AFD Gate {#AppVersion}
WelcomeLabel1=AFD Gate {#AppVersion}
WelcomeLabel2=A drum gate that keeps the note and closes the cymbals.%n%nNo account and no activation. It never connects to the internet.%n%nWindows asked for permission because AFD Gate goes in the folders every user and every DAW on this computer shares.
WizardLicense=Licence
LicenseLabel=
LicenseLabel3=
LicenseAccepted=I &accept the licence agreement
LicenseNotAccepted=I &do not accept it
WizardInstalling=Installing
InstallingLabel=This takes a few seconds.
FinishedHeadingLabel=AFD Gate is installed
ButtonFinish=&Close
ClickNext=

[Types]
Name: "full"; Description: "Everything"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-in";           Types: full
Name: "standalone"; Description: "Standalone application"; Types: full

[InstallDelete]
; Files dropped in a later version must not linger inside the bundle.
Type: filesandordirs; Name: "{#PluginDir}\{#Bundle}"; Components: vst3
Type: filesandordirs; Name: "{code:ExtraDir}\{#Bundle}"; Components: vst3; Check: HasExtra

[Files]
Source: "Inter-Setup.ttf"; Flags: dontcopy
Source: "{#Art}\VST3\{#Bundle}\*"; DestDir: "{#PluginDir}\{#Bundle}"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "{#Art}\VST3\{#Bundle}\*"; DestDir: "{code:ExtraDir}\{#Bundle}"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3; Check: HasExtra
Source: "{#Art}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: standalone
Source: "..\build\README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "art\AFDGate.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}"; DestName: "What's new.txt"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}\Notices"; DestName: "Third-party notices.txt"; Flags: ignoreversion
Source: "{#JucePath}\LICENSE.md"; DestDir: "{app}\Notices"; DestName: "JUCE-LICENSE.txt"; Flags: ignoreversion
Source: "..\Assets\*-OFL.txt"; DestDir: "{app}\Notices"; Flags: ignoreversion

#ifndef Preview
[Icons]
Name: "{commonprograms}\{#Publisher}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: standalone
#endif

[Code]
var
  Page: TWizardPage;
  VstCheck, AppCheck: TNewCheckBox;
  AppEdit, ExtraEdit: TNewEdit;
  Track, Fill: TBitmapImage;
  Done: TNewMemo;

function AddFontResourceEx(Name: String; Flags, Reserved: LongWord): Integer; external 'AddFontResourceExW@gdi32.dll stdcall';

function InitializeSetup: Boolean;
begin
  ExtractTemporaryFile('Inter-Setup.ttf');
  AddFontResourceEx(ExpandConstant('{tmp}\Inter-Setup.ttf'), 16, 0);
  Result := True;
end;

function ExtraDir(Param: String): String;
begin
  Result := RemoveBackslashUnlessRoot(Trim(ExtraEdit.Text));
end;

function HasExtra: Boolean;
begin
  Result := ExtraDir('') <> '';
end;

function IsFullPath(S: String): Boolean;
begin
  Result := (Length(S) > 3) and ((Copy(S, 2, 2) = ':\') or (Copy(S, 1, 2) = '\\'));
end;

function PathProblem: String;
begin
  Result := '';
  if WizardIsComponentSelected('standalone') and not IsFullPath(WizardDirValue) then
    Result := 'Choose a full path for the standalone application, such as C:\Program Files\Amanorsac Studio\AFD Gate.'
  else if HasExtra and not IsFullPath(ExtraDir('')) then
    Result := 'Choose a full path for the second VST3 folder, such as D:\Plug-ins, or leave it empty.'
  else if HasExtra and (CompareText(ExtraDir(''), ExpandConstant('{#PluginDir}')) = 0) then
    Result := 'The second folder is the same as the standard VST3 folder. Choose another one, or leave it empty.';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := PathProblem;
end;

procedure SyncControls(Sender: TObject);
begin
  AppEdit.Enabled := AppCheck.Checked;
  ExtraEdit.Enabled := VstCheck.Checked;
end;

procedure Browse(Sender: TObject);
var
  Target: TNewEdit; Dir: String;
begin
  if TNewButton(Sender).Tag = 1 then Target := AppEdit else Target := ExtraEdit;
  Dir := Target.Text;
  if BrowseForFolder('Choose a folder', Dir, True) then
  begin
    if (Target = AppEdit) and (CompareText(ExtractFileName(RemoveBackslashUnlessRoot(Dir)), '{#AppName}') <> 0) then
      Dir := AddBackslash(Dir) + '{#AppName}';
    Target.Text := Dir;
  end;
end;

function Words(S: String; X, Y: Integer): TNewStaticText;
begin
  Result := TNewStaticText.Create(Page);
  Result.Parent := Page.Surface;
  Result.Left := ScaleX(X); Result.Top := ScaleY(Y);
  Result.Caption := S;
end;

function Tick(S: String; Y: Integer): TNewCheckBox;
begin
  Result := TNewCheckBox.Create(Page);
  Result.Parent := Page.Surface;
  Result.Top := ScaleY(Y); Result.Width := Page.SurfaceWidth; Result.Height := ScaleY(20);
  Result.Caption := S; Result.Checked := True; Result.Font.Style := [fsBold];
  Result.OnClick := @SyncControls;
end;

function Field(S: String; Y, Which: Integer): TNewEdit;
var
  B: TNewButton;
begin
  B := TNewButton.Create(Page);
  B.Parent := Page.Surface;
  B.Width := ScaleX(84); B.Height := ScaleY(25); B.Top := ScaleY(Y) - ScaleY(1);
  B.Left := Page.SurfaceWidth - B.Width; B.Caption := 'Browse'; B.Tag := Which; B.OnClick := @Browse;
  Result := TNewEdit.Create(Page);
  Result.Parent := Page.Surface;
  Result.Left := ScaleX(20); Result.Top := ScaleY(Y); Result.Width := B.Left - ScaleX(28);
  Result.Text := S;
end;

procedure MakeComponentsPage;
var
  L: TNewStaticText;
begin
  Page := CreateCustomPage(wpLicense, 'Choose what to install', 'Each part shows exactly where it goes.');
  VstCheck := Tick('VST3 plug-in', 0);
  Words(ExpandConstant('{#PluginDir}\{#Bundle}'), 20, 23);
  L := Words('DAWs look for plug-ins here, so this folder is fixed.', 20, 41);
  L.Font.Color := $A3A7A6;
  Words('Also copy the VST3 to a second folder (optional)', 20, 70);
  ExtraEdit := Field(ExpandConstant('{param:extracopy|}'), 89, 2);
  AppCheck := Tick('Standalone application', 137);
  AppEdit := Field(WizardDirValue, 162, 1);
  VstCheck.Checked := WizardIsComponentSelected('vst3');
  AppCheck.Checked := WizardIsComponentSelected('standalone');
  SyncControls(nil);
end;

function Bar(Colour: TColor): TBitmapImage;
begin
  Result := TBitmapImage.Create(WizardForm);
  Result.Parent := WizardForm.InstallingPage;
  Result.Left := WizardForm.ProgressGauge.Left; Result.Top := WizardForm.ProgressGauge.Top;
  Result.Height := ScaleY(6); Result.Width := WizardForm.ProgressGauge.Width;
  Result.Stretch := True;
  Result.Bitmap.Width := 4; Result.Bitmap.Height := 4;
  Result.Bitmap.Canvas.Brush.Color := Colour;
  Result.Bitmap.Canvas.Pen.Color := Colour;
  Result.Bitmap.Canvas.Rectangle(0, 0, 4, 4);
end;

procedure InitializeWizard;
var
  W, H: Integer;
begin
  // The studio lockup runs across the top of the first and last pages.
  W := WizardForm.WelcomePage.Width; H := W * 460 div 1200;
  WizardForm.WizardBitmapImage.SetBounds(0, 0, W, H);
  WizardForm.WizardBitmapImage.Stretch := True;
  WizardForm.WelcomeLabel1.SetBounds(ScaleX(40), H + ScaleY(4), W - ScaleX(80), ScaleY(34));
  WizardForm.WelcomeLabel2.SetBounds(ScaleX(40), H + ScaleY(42), W - ScaleX(80), WizardForm.WelcomePage.Height - H - ScaleY(42));
  WizardForm.WizardBitmapImage2.Visible := False;
  WizardForm.FinishedHeadingLabel.SetBounds(ScaleX(40), ScaleY(28), W - ScaleX(80), ScaleY(34));
  WizardForm.FinishedLabel.Visible := False;

  MakeComponentsPage;

  H := WizardForm.LicenseMemo.Top;
  WizardForm.LicenseMemo.Top := 0;
  WizardForm.LicenseMemo.Height := WizardForm.LicenseMemo.Height + H;

  Track := Bar($322E2C); Fill := Bar($F0CB8E); Fill.Width := 0;
  WizardForm.ProgressGauge.Visible := False;

  Done := TNewMemo.Create(WizardForm);
  Done.Parent := WizardForm.FinishedPage;
  Done.SetBounds(ScaleX(40), ScaleY(76), W - ScaleX(80), WizardForm.FinishedPage.Height - ScaleY(96));
  Done.ReadOnly := True; Done.ScrollBars := ssVertical;
end;

procedure CurInstallProgressChanged(CurProgress, MaxProgress: Integer);
begin
  if MaxProgress > 0 then Fill.Width := Round(Track.Width * (CurProgress / MaxProgress));
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := PageID = wpSelectComponents;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Pick, Problem: String;
begin
  Result := True;
  if CurPageID <> Page.ID then Exit;
  if not (VstCheck.Checked or AppCheck.Checked) then
  begin
    MsgBox('Choose at least one part to install.', mbInformation, MB_OK);
    Result := False; Exit;
  end;
  if not VstCheck.Checked then ExtraEdit.Text := '';
  WizardForm.TypesCombo.ItemIndex := 1;
  if VstCheck.Checked then Pick := 'vst3' else Pick := '!vst3';
  if AppCheck.Checked then Pick := Pick + ',standalone' else Pick := Pick + ',!standalone';
  WizardSelectComponents(Pick);
  if AppCheck.Checked then WizardForm.DirEdit.Text := RemoveBackslashUnlessRoot(Trim(AppEdit.Text));
  Problem := PathProblem;
  if Problem <> '' then
  begin
    MsgBox(Problem, mbError, MB_OK);
    Result := False;
  end;
end;

// 1.0.0 installed for one user, in that user's own folder. Left alone, a DAW
// would list the plug-in twice. Its own uninstaller removes it, without this
// installer's administrator rights. Other plug-ins share the folder and stay.
function OldBundle: String;
begin
  Result := ExpandConstant('{localappdata}\Programs\Common\VST3\{#Publisher}\{#Bundle}');
end;

#ifndef Preview
procedure CurStepChanged(CurStep: TSetupStep);
var
  Old: String; Code: Integer;
begin
  if CurStep = ssInstall then
  begin
    Old := ExpandConstant('{localappdata}\Programs\{#Publisher}\{#AppName}\unins000.exe');
    if FileExists(Old) then
      ExecAsOriginalUser(Old, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code);
  end;
end;
#endif

procedure CurPageChanged(CurPageID: Integer);
var
  S: String;
begin
  if CurPageID = wpLicense then SendMessage(WizardForm.LicenseMemo.Handle, $0115, 6, 0);   // back to the first line
  if CurPageID = Page.ID then WizardForm.NextButton.Caption := '&Install';
  if CurPageID <> wpFinished then Exit;
  S := '';
  if WizardIsComponentSelected('vst3') then
  begin
    S := S + 'VST3 plug-in' + #13#10 + ExpandConstant('{#PluginDir}\{#Bundle}') + #13#10;
    if HasExtra then S := S + ExtraDir('') + '\{#Bundle}' + #13#10;
    S := S + #13#10;
  end;
  if WizardIsComponentSelected('standalone') then
    S := S + 'Standalone application' + #13#10 + ExpandConstant('{app}\{#AppName}.exe') + #13#10#13#10;
  S := S + 'Read me, notices and uninstaller' + #13#10 + ExpandConstant('{app}') + #13#10#13#10;
  if WizardIsComponentSelected('vst3') then
    S := S + 'What next' + #13#10 + 'Open your DAW, rescan plug-ins, and put AFD Gate on a drum track.'
  else
    S := S + 'What next' + #13#10 + 'Open AFD Gate from the Start menu and drop in a drum recording.';
#ifndef Preview
  if DirExists(OldBundle) then
    S := S + #13#10#13#10 + 'An older copy could not be removed. Close your DAW, then delete:' + #13#10 + OldBundle;
#endif
  Done.Text := S;
end;
