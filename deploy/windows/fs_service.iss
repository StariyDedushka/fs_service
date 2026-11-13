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
; AppVersion only fills ProductVersion; without this the setup exe's FileVersion is
; blank in Explorer -> Properties -> Details.
VersionInfoVersion={#MyAppVersion}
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

[InstallDelete]
; Versioned exe names change every release (fs_service-<version>.exe). Remove the
; previous ones before copying the new payload: otherwise stale copies accumulate
; and an old shortcut/autostart entry keeps launching an old build even after a
; successful install (the 1.3.1 setup packaged fs_service-1.3.0.exe this way).
; The pattern deliberately does NOT match appfs_service_daemon.exe.
Type: files; Name: "{app}\fs_service-*.exe"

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

[Code]
// Shared by both install (PrepareToInstall) and uninstall (InitializeUninstall)
// below -- Inno's compiler pulls this into whichever of the two programs
// (setup.exe / unins000.exe) actually calls it, so one definition covers both.
procedure TerminateRunningProcesses;
var
  ResultCode: Integer;
begin
  // Auto-closes the running app + its background daemon right before install/
  // uninstall starts, so the user no longer has to close them by hand first
  // (Windows refuses to overwrite -- or delete, on uninstall -- an exe/DLL
  // that's still in use). Daemon killed first: if fs_service.exe were killed
  // alone, the still-running daemon could detect the device again and relaunch
  // it before this function returns.
  //
  // /IM wildcard for fs_service, not the exact {#MyAppExeName} of the version
  // being installed: this is very often an upgrade over an older, differently-
  // versioned exe (fs_service-<old version>.exe, see the root CMakeLists.txt's
  // OUTPUT_NAME) that's the one actually still running, not the new one -- and
  // on uninstall, {#MyAppExeName} may not even match what's installed at all.
  // taskkill's exit code is ignored either way -- "not found" (the app simply
  // wasn't running) isn't an error worth surfacing to the user.
  Exec('taskkill.exe', '/F /IM appfs_service_daemon.exe', '', SW_HIDE,
    ewWaitUntilTerminated, ResultCode);

  // taskkill /IM does NOT accept wildcards: with an older versioned GUI still open,
  // '/IM fs_service-*.exe' reports "process not found", the exe stays locked, and the
  // upgrade aborts (setup exit code 5). Enumerate by name via PowerShell instead.
  Exec('powershell.exe',
    '-NoProfile -ExecutionPolicy Bypass -Command "Get-Process | Where-Object { $_.ProcessName -like ''fs_service-*'' } | Stop-Process -Force -ErrorAction SilentlyContinue"',
    '', SW_HIDE, ewWaitUntilTerminated, ResultCode);

  // Brief pause so Windows fully releases the just-killed processes' file/DLL
  // handles before installation/removal starts touching them -- taskkill /F
  // returns as soon as termination is requested, not necessarily once every
  // handle is actually released.
  Sleep(1000);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  TerminateRunningProcesses;
  Result := '';
end;

// Keep an existing autostart entry pointing at the freshly installed exe. The app
// normally rewrites this itself on start, but it must already be correct at the
// next login even if the user launches the app only after a reboot. Only an
// existing value is updated -- if autostart is disabled (no value), it stays off.
procedure UpdateAutostartPath;
var
  Existing: String;
begin
  if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run',
                         'FSServiceDaemon', Existing) then
    RegWriteStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run',
                        'FSServiceDaemon',
                        '"' + ExpandConstant('{app}\appfs_service_daemon.exe') +
                        '" --execpath "' + ExpandConstant('{app}\{#MyAppExeName}') + '"');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    UpdateAutostartPath;
end;

function InitializeUninstall(): Boolean;
begin
  TerminateRunningProcesses;
  Result := True;
end;
