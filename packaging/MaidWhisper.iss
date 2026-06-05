#ifndef MyAppVersion
  #define MyAppVersion "0.0.0-dev"
#endif

#ifndef MyStageDirectory
  #define MyStageDirectory "stage\MaidWhisper"
#endif

#define MyAppName "MaidWhisper"
#define MyAppExeName "MaidWhisperClient.exe"

[Setup]
AppId={{74626A73-992C-4B72-AE2E-2E899F9B2935}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=output
OutputBaseFilename=MaidWhisper-{#MyAppVersion}-Setup
SetupIconFile=..\client\resources\icons\MaidWhisperIcon.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "{#MyStageDirectory}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autoprograms}\{#MyAppName} GPT-SoVITS Setup"; Filename: "{app}\SetupWizard.bat"

[Run]
Filename: "{app}\SetupWizard.bat"; Description: "Set up GPT-SoVITS"; Flags: postinstall skipifsilent unchecked
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent
