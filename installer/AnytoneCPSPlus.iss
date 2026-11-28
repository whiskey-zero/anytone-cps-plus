; Inno Setup 6 script for Anytone CPS Plus.
; Per-user install: no administrator rights required to install or run.
;
; The build wrapper (build-installer.ps1) supplies these defines:
;   /dMyAppVersion=<version from VERSION>
;   /dMySourcePath=<path to the assembled portable folder>
;   /dMyOutputDir=<dist directory>
; Defaults below are only for editing the script by hand.

#ifndef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#ifndef MySourcePath
  #define MySourcePath "..\dist\AnytoneCPS-Plus-portable"
#endif
#ifndef MyOutputDir
  #define MyOutputDir "..\dist"
#endif

#define MyAppName "Anytone CPS Plus"
#define MyAppPublisher "Anytone CPS Plus contributors"
#define MyAppURL "https://github.com/whiskey-zero/anytone-cps-plus"
#define MyAppExeName "anytone-cps.exe"
#define MyAppId "{{7D8E9F0A-1B2C-4D5E-8F90-1A2B3C4D5E6F}"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={localappdata}\Programs\Anytone CPS Plus
DefaultGroupName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName} {#MyAppVersion}
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
OutputDir={#MyOutputDir}
OutputBaseFilename=AnytoneCPSPlus-{#MyAppVersion}-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
AllowNoIcons=yes
VersionInfoVersion={#MyAppVersion}
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription={#MyAppName} installer
VersionInfoTextVersion={#MyAppVersion}
VersionInfoCopyright=See LICENSE and THIRD_PARTY_NOTICES.md
DisableWelcomePage=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop icon"; GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
Source: "{#MySourcePath}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Read Me (START_HERE)"; Filename: "{app}\START_HERE.md"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent

; Backups and settings live per-user in %USERPROFILE%\anytone-cps and are
; deliberately kept after uninstall; the installer only removes {app}.
