; SPDX-License-Identifier: AGPL-3.0-or-later
; Copyright (C) 2026 Jared Mathes
;
; The UltraGate installer (Inno Setup 6). Do not compile this by hand: installer\build-installer.ps1 builds the plug-in, stages the files
; and calls the compiler with the version and the staging folder.
;
;   - The VST3 goes in a folder you choose (the default is the standard VST3 folder: for all users, or for just you when Setup is not run as an administrator).
;   - The Standalone (optional) goes in a folder you choose too (the default is "UltraGate" in Program Files, or in your own programs folder). The licence files and the
;     uninstaller go in a folder of their own, "UltraGate" in Program Files. The uninstaller is kept out of the VST3 folder, which hosts scan.
;   - The preset banks (optional) go in %APPDATA%\UltraGate\Presets, where the plug-in looks for them. They are never removed by the uninstaller.
;   - Microsoft's Visual C++ runtime is installed only when the PC lacks a recent enough one.
;   - Setup makes no network requests.
;
; For silent runs and tests (/SILENT or /VERYSILENT):
;   /DIR="folder"          the VST3 folder              /CURRENTUSER or /ALLUSERS   without or with administrator rights
;   /STANDALONEDIR="folder"   the Standalone's folder
;   /PRESETS="folder"      where the banks go instead of %APPDATA%\UltraGate\Presets
;   /POLICY=keep|replace|skip   what to do with presets that exist already (default: keep)
;   /NOREDIST=1            do not install the Visual C++ runtime
;   /COMPONENTS="vst3,standalone,presets\essentials"   what to install (see [Components])

#ifndef AppVersion
  #error Compile with installer\build-installer.ps1 (it passes /DAppVersion and /DStagingDir).
#endif
#ifndef StagingDir
  #error Compile with installer\build-installer.ps1 (it passes /DAppVersion and /DStagingDir).
#endif
#ifndef RepositoryUrl
  #error Compile with installer\build-installer.ps1 (it passes /DRepositoryUrl, read from Source\ProjectInfo.h).
#endif

[Setup]
AppId={{C745631F-D957-4929-A1EF-1974644D9C32}
AppName=UltraGate
AppVersion={#AppVersion}
AppVerName=UltraGate {#AppVersion}
AppPublisher=Jared Mathes
AppPublisherURL={#RepositoryUrl}
AppSupportURL={#RepositoryUrl}/issues
AppUpdatesURL={#RepositoryUrl}/releases
AppCopyright=Copyright (C) 2026 Jared Mathes
VersionInfoVersion={#AppVersion}
VersionInfoCompany=Jared Mathes
VersionInfoDescription=UltraGate Setup
VersionInfoProductName=UltraGate
; The VST3 folder: {autocf} is "Common Files" for all users, or %LOCALAPPDATA%\Programs\Common when Setup is not run as an administrator.
DefaultDirName={autocf}\VST3
AppendDefaultDirName=no
DisableDirPage=no
DirExistsWarning=no
UsePreviousAppDir=yes
DisableProgramGroupPage=yes
DefaultGroupName=UltraGate
UninstallFilesDir={autopf}\UltraGate
UninstallDisplayName=UltraGate {#AppVersion}
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile={#StagingDir}\docs\LICENSE
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
OutputDir=..\dist
OutputBaseFilename=UltraGate-{#AppVersion}-Setup

[Messages]
WizardSelectDir=VST3 folder
SelectDirDesc=Where should the UltraGate plug-in go?
SelectDirLabel3=Setup will put UltraGate.vst3 in the following folder. Your host has to scan it for VST3 plug-ins (the default is the standard folder).

[Types]
Name: "full"; Description: "Plug-in, Standalone and all preset banks"
Name: "compact"; Description: "Plug-in only"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3"; Description: "UltraGate VST3 plug-in"; Types: full compact custom; Flags: fixed
Name: "standalone"; Description: "UltraGate Standalone application"; Types: full
Name: "presets"; Description: "Preset banks (in %APPDATA%\UltraGate\Presets)"; Types: full
Name: "presets\starter"; Description: "Starter: the Init preset"; Types: full
Name: "presets\essentials"; Description: "UltraGate Essentials: 127 usable starting points"; Types: full
Name: "presets\explorations"; Description: "UltraGate Explorations: 127 bolder variations"; Types: full
Name: "presets\motion"; Description: "UltraGate Motion: 127 sounds that move by themselves"; Types: full

[Files]
; The plug-in and the Standalone.
Source: "{#StagingDir}\vst3\UltraGate.vst3\*"; DestDir: "{app}\UltraGate.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StagingDir}\standalone\UltraGate.exe"; DestDir: "{code:StandaloneDir}"; Components: standalone; Flags: ignoreversion
Source: "{#StagingDir}\docs\*"; DestDir: "{autopf}\UltraGate\docs"; Flags: ignoreversion

; The Visual C++ runtime is only unpacked when it is needed (see InstallRuntime).
Source: "{#StagingDir}\redist\vc_redist.x64.exe"; Flags: dontcopy

; The preset banks: each one twice, for "keep what is there" (only files that do not exist) and "replace" (the files that come with UltraGate). The preset
; files are never uninstalled.
Source: "{#StagingDir}\presets\Starter\*"; DestDir: "{code:PresetsDir}\Starter"; Components: presets\starter; Check: KeepExisting; Flags: onlyifdoesntexist recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\Starter\*"; DestDir: "{code:PresetsDir}\Starter"; Components: presets\starter; Check: ReplaceExisting; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Essentials\*"; DestDir: "{code:PresetsDir}\UltraGate Essentials"; Components: presets\essentials; Check: KeepExisting; Flags: onlyifdoesntexist recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Essentials\*"; DestDir: "{code:PresetsDir}\UltraGate Essentials"; Components: presets\essentials; Check: ReplaceExisting; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Explorations\*"; DestDir: "{code:PresetsDir}\UltraGate Explorations"; Components: presets\explorations; Check: KeepExisting; Flags: onlyifdoesntexist recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Explorations\*"; DestDir: "{code:PresetsDir}\UltraGate Explorations"; Components: presets\explorations; Check: ReplaceExisting; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Motion\*"; DestDir: "{code:PresetsDir}\UltraGate Motion"; Components: presets\motion; Check: KeepExisting; Flags: onlyifdoesntexist recursesubdirs createallsubdirs uninsneveruninstall
Source: "{#StagingDir}\presets\UltraGate Motion\*"; DestDir: "{code:PresetsDir}\UltraGate Motion"; Components: presets\motion; Check: ReplaceExisting; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall

[Icons]
Name: "{autoprograms}\UltraGate"; Filename: "{code:StandaloneDir}\UltraGate.exe"; Components: standalone

[Run]
Filename: "{code:StandaloneDir}\UltraGate.exe"; Description: "Start the UltraGate Standalone"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[Code]
const
  // The plug-in is built with Visual Studio 2022 17.14 (runtime 14.44). The runtime has to be 14.40 or newer: an older one crashes
  // programs built with the newer standard library.
  RuntimeKey = 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';
  RuntimeMinimumMinor = 40;

var
  PolicyPage: TInputOptionWizardPage;
  StandalonePage: TInputDirWizardPage;
  RestartIsNeeded: Boolean;
  RestartingElevated: Boolean;

{ The folder of the Standalone: the one chosen on its page (the page also holds the default when it is not shown, as in a silent install). }
function StandaloneDir(Param: String): String;
begin
  Result := RemoveBackslashUnlessRoot(StandalonePage.Values[0]);
end;

{ ---- the folders: can Setup write there? --------------------------------------------------------------------------- }

{ The folder, or the nearest folder above it that exists (where the first new folder would be made). }
function ExistingFolder(Path: String): String;
var
  Above: String;
begin
  Result := RemoveBackslashUnlessRoot(Path);
  while (Result <> '') and not DirExists(Result) do
  begin
    Above := ExtractFileDir(Result);
    if Above = Result then
      Above := '';
    Result := Above;
  end;
end;

function CanWriteTo(Path: String): Boolean;
var
  Folder, Probe: String;
begin
  Result := False;
  Folder := ExistingFolder(Path);
  if Folder = '' then
    Exit;

  Probe := AddBackslash(Folder) + 'ultragate-setup-' + GetDateTimeString('yyyymmddhhnnss', #0, #0) + '.tmp';
  Result := SaveStringToFile(Probe, 'test', False);
  if Result then
    DeleteFile(Probe);
end;

{ Setup ran without administrator rights and a folder needs them: start Setup again with them, on the same folders. }
procedure RestartWithAdministratorRights();
var
  Code: Integer;
begin
  if ShellExec('runas', ExpandConstant('{srcexe}'), '/ALLUSERS /DIR="' + WizardDirValue + '" /STANDALONEDIR="' + StandaloneDir('') + '"', '',
               SW_SHOWNORMAL, ewNoWait, Code) then
  begin
    RestartingElevated := True;
    WizardForm.Close;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if RestartingElevated then
    Confirm := False;
end;

{ True when Setup can write in the folder; otherwise it says what to do, and this is False. }
function FolderIsUsable(Dir: String): Boolean;
begin
  Result := CanWriteTo(Dir);

  if not Result then
  begin
    if IsAdminInstallMode then
      MsgBox('Setup cannot write to this folder, even with administrator rights:' + #13#10 + Dir + #13#10#13#10 + 'Choose another folder.', mbError, MB_OK)
    else if MsgBox('This folder needs administrator rights:' + #13#10 + Dir + #13#10#13#10 +
                   'Start Setup again with administrator rights, with the folders already chosen? (Choose No to pick another folder, for example one in your own profile.)',
                   mbConfirmation, MB_YESNO) = IDYES then
      RestartWithAdministratorRights();
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;

  if CurPageID = wpSelectDir then
    Result := FolderIsUsable(WizardDirValue)
  else if CurPageID = StandalonePage.ID then
    Result := FolderIsUsable(StandaloneDir(''));
end;

{ ---- where the presets go -------------------------------------------------------------------------------------- }

function PresetsDir(Param: String): String;
begin
  Result := ExpandConstant('{param:PRESETS|}');
  if Result = '' then
    Result := ExpandConstant('{userappdata}\UltraGate\Presets');
end;

function BankFolder(Component: String): String;
begin
  if Component = 'presets\starter' then Result := 'Starter'
  else if Component = 'presets\essentials' then Result := 'UltraGate Essentials'
  else if Component = 'presets\explorations' then Result := 'UltraGate Explorations'
  else Result := 'UltraGate Motion';
end;

{ A bank that was chosen and is in the presets folder already. }
function ChosenBankExists(): Boolean;
var
  Components: TArrayOfString;
  I: Integer;
begin
  Components := ['presets\starter', 'presets\essentials', 'presets\explorations', 'presets\motion'];
  Result := False;
  for I := 0 to GetArrayLength(Components) - 1 do
    if WizardIsComponentSelected(Components[I]) and DirExists(PresetsDir('') + '\' + BankFolder(Components[I])) then
      Result := True;
end;

{ ---- what to do with presets that exist already: 0 keep, 1 replace, 2 install none ------------------------------ }

function Policy(): Integer;
var
  Given: String;
begin
  Given := Lowercase(ExpandConstant('{param:POLICY|}'));
  if Given = 'replace' then Result := 1
  else if Given = 'skip' then Result := 2
  else if Given = 'keep' then Result := 0
  else if (PolicyPage <> nil) and PolicyPage.Values[1] then Result := 1
  else if (PolicyPage <> nil) and PolicyPage.Values[2] then Result := 2
  else Result := 0;
end;

function KeepExisting(): Boolean;
begin
  Result := Policy() = 0;
end;

function ReplaceExisting(): Boolean;
begin
  Result := Policy() = 1;
end;

procedure InitializeWizard();
var
  Given: String;
begin
  PolicyPage := CreateInputOptionPage(wpSelectComponents, 'Presets that are there already',
    'Some of the banks you chose are in your presets folder already.', 'What should Setup do with them?', True, False);
  PolicyPage.Add('Keep my presets. Add only the presets that are not there yet.');
  PolicyPage.Add('Replace the presets that come with UltraGate with the new versions. Presets of your own are kept.');
  PolicyPage.Add('Do not install any presets.');
  PolicyPage.Values[0] := True;

  { Created after the page above, so that it comes first: right after the choice of components. }
  StandalonePage := CreateInputDirPage(wpSelectComponents, 'Standalone folder', 'Where should the UltraGate Standalone go?',
    'Setup will put UltraGate.exe in the following folder. To continue, click Next. To choose another folder, click Browse.', False, '');
  StandalonePage.Add('');

  Given := ExpandConstant('{param:STANDALONEDIR|}');
  if Given = '' then
    Given := GetPreviousData('StandaloneDir', ExpandConstant('{autopf}\UltraGate'));
  StandalonePage.Values[0] := Given;
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'StandaloneDir', StandaloneDir(''));
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  if PageID = PolicyPage.ID then
    Result := not ChosenBankExists()
  else if PageID = StandalonePage.ID then
    Result := not WizardIsComponentSelected('standalone');
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
var
  Text: String;
begin
  Text := MemoDirInfo + NewLine + NewLine + MemoComponentsInfo;

  if WizardIsComponentSelected('standalone') then
    Text := Text + NewLine + NewLine + 'Standalone folder:' + NewLine + Space + StandaloneDir('');

  if WizardIsComponentSelected('presets') then
  begin
    Text := Text + NewLine + NewLine + 'Presets folder:' + NewLine + Space + PresetsDir('');
    if ChosenBankExists() then
      case Policy() of
        0: Text := Text + NewLine + Space + 'Banks that are there already: your presets are kept.';
        1: Text := Text + NewLine + Space + 'Banks that are there already: the presets that come with UltraGate are replaced.';
        2: Text := Text + NewLine + Space + 'No presets will be installed.';
      end;
  end;

  Result := Text;
end;

{ ---- the Visual C++ runtime ---------------------------------------------------------------------------------- }

function RuntimeNeeded(): Boolean;
var
  Installed, Major, Minor: Cardinal;
begin
  Result := True;

  if ExpandConstant('{param:NOREDIST|}') <> '' then
    Result := False
  else if RegQueryDWordValue(HKLM64, RuntimeKey, 'Installed', Installed) and (Installed = 1) and
          RegQueryDWordValue(HKLM64, RuntimeKey, 'Major', Major) and RegQueryDWordValue(HKLM64, RuntimeKey, 'Minor', Minor) then
    Result := not ((Major > 14) or ((Major = 14) and (Minor >= RuntimeMinimumMinor)));
end;

procedure InstallRuntime();
var
  Code: Integer;
  Started: Boolean;
  Path: String;
begin
  ExtractTemporaryFile('vc_redist.x64.exe');
  Path := ExpandConstant('{tmp}\vc_redist.x64.exe');
  WizardForm.StatusLabel.Caption := 'Installing the Microsoft Visual C++ runtime...';

  { Installing the runtime needs administrator rights: Setup asks for them now when it was started without. }
  if IsAdminInstallMode then
    Started := Exec(Path, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, Code)
  else
    Started := ShellExec('runas', Path, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, Code);

  { 0: done, 1638: a newer one is installed, 3010: done, and Windows has to restart. }
  if Started and (Code = 3010) then
    RestartIsNeeded := True
  else if (not Started) or ((Code <> 0) and (Code <> 1638)) then
    SuppressibleMsgBox('The Microsoft Visual C++ runtime could not be installed (code ' + IntToStr(Code) + ').' + #13#10 +
      'UltraGate needs it to load. Install "Microsoft Visual C++ Redistributable 2015-2022 (x64)" from Microsoft, then try your host again.',
      mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    if RuntimeNeeded() then
    begin
      Log('Visual C++ runtime: installing');
      InstallRuntime();
    end
    else
      Log('Visual C++ runtime: not needed');
  end;
end;

function NeedRestart(): Boolean;
begin
  Result := RestartIsNeeded;
end;
