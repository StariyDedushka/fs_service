; deploy/windows/fs_service.iss — Inno Setup script for fs_service.
; Built via deploy/windows/build_installer.ps1, which passes MyAppVersion,
; MyAppExeName, and SourceDir (the windeployqt-staged directory) in via /D defines.
; Running ISCC directly against this file without those defines falls back to the
; defaults below.
#ifndef MyAppVersion
  #define MyAppVersion "1.0"
#endif
#ifndef MyAppExeName
  ; The real built exe is versioned (fs_service-<version>.exe, see the root
  ; CMakeLists.txt's OUTPUT_NAME) -- build_installer.ps1 resolves the actual staged
  ; filename and passes it in. This default only applies when running ISCC directly
  ; against a manually-populated deploy-stage.
  #define MyAppExeName "fs_service-" + MyAppVersion + ".exe"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\deploy-stage"
#endif

#define MyAppName "FS Service"
#define MyAppPublisher "fs_corp"

[Setup]
AppId={{B6C2D6C1-3F1D-4B7A-9C3D-8A1E2C4F9B70}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
; Per-user install under LocalAppData rather than Program Files: no admin rights
; needed, AND it sidesteps two pre-existing app behaviors that don't play well with
; an admin-owned install directory (settings written next to the exe, a logs/
; directory relative to CWD — both need a writable app directory to work at all).
; See deploy/windows/README.md ("Why LocalAppData").
PrivilegesRequired=lowest
OutputBaseFilename=FSServiceSetup-{#MyAppVersion}
OutputDir=..\..\dist
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#MyAppExeName}
ArchitecturesInstallIn64BitMode=x64compatible
; The installer .exe's own icon (wizard window, taskbar while running) and the
; Add/Remove Programs entry's icon. resources/icon.ico is a plain committed asset
; (see src/core/version.rc.in's comment) -- guarded the same
; exists-or-gracefully-skip way as everywhere else this icon is referenced, so
; running ISCC before it exists still produces a working installer, just with
; Inno's own default icon.
#if FileExists(SourcePath + "..\..\resources\icon.ico")
SetupIconFile=..\..\resources\icon.ico
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; Everything windeployqt staged (the exe, Qt DLLs, plugins, qml modules,
; QtWebEngineProcess.exe + its resources/translations, the MSVC runtime via
; --compiler-runtime) — copied wholesale, recursing into subdirectories.
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
