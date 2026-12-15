; ASMBolt installer script for Inno Setup 6 (https://jrsoftware.org/isinfo.php)
; build.bat compiles this for you:   build.bat installer
; Manual compile:  ISCC.exe /DAppVersion=0.2.1 /DSourceDir=C:\path\to\dist\ASMBolt /DOutDir=C:\path\to\dist ASMBolt.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\ASMBolt"
#endif
#ifndef OutDir
  #define OutDir "..\dist"
#endif

[Setup]
; Fixed ID: lets a newer setup upgrade an older install instead of installing beside it. Never change it.
AppId={{F38A87B3-D07C-424F-B873-C70635673F97}
AppName=ASMBolt
AppVersion={#AppVersion}
AppVerName=ASMBolt {#AppVersion}
AppPublisher=ASMBolt
DefaultDirName={autopf}\ASMBolt
DefaultGroupName=ASMBolt
DisableProgramGroupPage=yes
; Per-user install by default (no admin prompt); the first wizard page offers "for all users" as well.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutDir}
OutputBaseFilename=ASMBolt-{#AppVersion}-win64-setup
SetupIconFile=..\resources\app.ico
UninstallDisplayIcon={app}\ASMBolt.exe
UninstallDisplayName=ASMBolt
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\ASMBolt"; Filename: "{app}\ASMBolt.exe"
Name: "{group}\Uninstall ASMBolt"; Filename: "{uninstallexe}"
Name: "{autodesktop}\ASMBolt"; Filename: "{app}\ASMBolt.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ASMBolt.exe"; Description: "Launch ASMBolt"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Assemblers that ASMBolt downloaded into its tools folder are removed with the app.
Type: filesandordirs; Name: "{app}\tools"
