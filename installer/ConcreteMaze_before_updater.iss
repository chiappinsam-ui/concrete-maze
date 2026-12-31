
#define Src "build\Windows"
[Setup]
AppId={{6E0D2C51-7B1C-4C55-9C6E-3F0B7A51D9A2}
AppName=Concrete Maze
AppVersion=1.0.0
AppPublisher=Sam
DefaultDirName={autopf}\Concrete Maze
DefaultGroupName=Concrete Maze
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
UninstallDisplayName=Concrete Maze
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
[Icons]
Name: "{autoprograms}\Concrete Maze"; Filename: "{app}\ConcreteMaze.exe"
Name: "{autodesktop}\Concrete Maze"; Filename: "{app}\ConcreteMaze.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\ConcreteMaze.exe"; Description: "{cm:LaunchProgram,Concrete Maze}"; Flags: nowait postinstall skipifsilent
