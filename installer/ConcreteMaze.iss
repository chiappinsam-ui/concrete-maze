
#define Src "build\Windows"
#ifndef AppVer
  #error Build this with release.py, which passes the version
#endif
[Setup]
AppId={{6E0D2C51-7B1C-4C55-9C6E-3F0B7A51D9A2}
AppName=TRIALS
AppVersion={#AppVer}
VersionInfoVersion={#AppVer}
AppPublisher=Sam
DefaultDirName={autopf}\TRIALS
DefaultGroupName=TRIALS
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
OutputDir=output
OutputBaseFilename=ConcreteMaze-Setup
SetupIconFile=..\Unreal\ConcreteMaze\Build\Windows\Application.ico
UninstallDisplayIcon={app}\ConcreteMaze.exe
UninstallDisplayName=TRIALS
Compression=lzma2/fast
SolidCompression=no
WizardStyle=modern dark
CloseApplications=yes
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"
[Files]
Source: "{#Src}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "*.pdb,Manifest_*.txt"
[InstallDelete]
; shortcuts from before the game was called TRIALS
Type: files; Name: "{autoprograms}\Concrete Maze.lnk"
Type: files; Name: "{autodesktop}\Concrete Maze.lnk"
[Icons]
Name: "{autoprograms}\TRIALS"; Filename: "{app}\ConcreteMaze.exe"
Name: "{autodesktop}\TRIALS"; Filename: "{app}\ConcreteMaze.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\ConcreteMaze.exe"; Description: "{cm:LaunchProgram,TRIALS}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\ConcreteMaze.exe"; Flags: nowait runasoriginaluser skipifnotsilent; Check: IsUpdate
[Code]
function OpenProcess(Access: DWORD; Inherit: BOOL; Pid: DWORD): THandle; external 'OpenProcess@kernel32.dll stdcall';
function WaitForSingleObject(H: THandle; Ms: DWORD): DWORD; external 'WaitForSingleObject@kernel32.dll stdcall';
function CloseHandle(H: THandle): BOOL; external 'CloseHandle@kernel32.dll stdcall';
function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;
function InitializeSetup: Boolean;
var Pid: Integer; H: THandle;
begin
  Result := True;
  { Started by the game itself: give it time to close before replacing it. }
  Pid := StrToIntDef(ExpandConstant('{param:WAITPID|0}'), 0);
  if Pid > 0 then begin
    H := OpenProcess($00100000, False, Pid);
    if H <> 0 then begin WaitForSingleObject(H, 60000); CloseHandle(H); end;
    Sleep(1500);
  end;
end;
