#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppVersionMajor
  #define AppVersionMajor "0"
#endif
#ifndef AppVersionMinor
  #define AppVersionMinor "0"
#endif
#ifndef AppVersionPatch
  #define AppVersionPatch "0"
#endif
#ifndef AppVersionBuild
  #define AppVersionBuild "0"
#endif

[Setup]
AppId={{39EA69C7-D8C1-4545-BF9B-208AD30F7A80}
AppName=Throne Iris
AppVersion={#AppVersion}
AppVerName=Throne Iris {#AppVersion}
AppPublisher=Throne
VersionInfoVersion={#AppVersionMajor}.{#AppVersionMinor}.{#AppVersionPatch}.{#AppVersionBuild}
VersionInfoProductName=Throne Iris
VersionInfoDescription=Throne Iris Setup
VersionInfoCopyright=Throne
SourceDir=..
OutputDir=deployment
OutputBaseFilename=ThroneSetup
SetupIconFile=res\Throne.ico
UninstallDisplayName=Throne Iris
UninstallDisplayIcon={app}\Throne.exe
WizardStyle=modern
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Throne Iris
UsePreviousAppDir=no
DisableDirPage=yes
DirExistsWarning=no
DisableProgramGroupPage=yes
ArchitecturesInstallIn64BitMode=win64
CloseApplications=yes
RestartApplications=no
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
LZMANumBlockThreads=4
; The default block is 4x the dictionary (256 MB), which would leave two of the four threads idle.
LZMABlockSize=118784

[Files]
Source: "deployment\windows-amd64\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion; Check: IsX64OS; MinVersion: 10.0.17763
Source: "deployment\windowslegacy-amd64\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion; Check: IsX64OS; OnlyBelowVersion: 10.0.17763
Source: "deployment\windows-arm64\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion; Check: IsArm64
Source: "deployment\windowslegacy-386\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion; Check: IsX86OS

[Icons]
Name: "{autoprograms}\Throne Iris"; Filename: "{app}\Throne.exe"; Parameters: "-appdata ""{localappdata}\Throne Iris Data"""
Name: "{autodesktop}\Throne Iris"; Filename: "{app}\Throne.exe"; Parameters: "-appdata ""{localappdata}\Throne Iris Data"""

[Registry]
Root: HKA; Subkey: "Software\Throne Iris"; ValueType: string; ValueName: "InstallPath"; ValueData: "{app}"; Flags: uninsdeletevalue uninsdeletekeyifempty

[UninstallDelete]
Type: files; Name: "{app}\updater.old"

[Run]
Filename: "{app}\Throne.exe"; Parameters: "-appdata ""{localappdata}\Throne Iris Data"""; Description: "{cm:LaunchProgram,Throne Iris}"; Flags: postinstall nowait skipifsilent

[Code]
// The fork must not migrate over an upstream install, even with /DIR or /LOADINF.
// Runtime associations and the elevated-core task use upstream-compatible IDs;
// this installer owns neither and deliberately leaves them (and user data) alone.
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Chosen, Expected: String;
begin
  Chosen := RemoveBackslashUnlessRoot(ExpandFileName(WizardDirValue));
  Expected := RemoveBackslashUnlessRoot(ExpandFileName(ExpandConstant('{localappdata}\Throne Iris')));
  if CompareText(Chosen, Expected) <> 0 then
    Result := 'Throne Iris Setup installs only to "' + Expected + '" to keep it separate from Throne.'
  else
    Result := '';
end;
