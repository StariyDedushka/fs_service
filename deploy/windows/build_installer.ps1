<#
.SYNOPSIS
  Builds fs_service (Release) and packages it into a Windows installer.

.DESCRIPTION
  1. Configures + builds the project in Release mode against a Qt 6.10+ install,
     using all CPU cores (cl /MP for compilation, MSBuild /m via
     `cmake --build --parallel` for targets and their link steps), then runs the
     whole ctest suite -- an installer is only produced from a passing build.
     The companion daemon lives in this repo (daemon/) and is built by the same
     configure/build pass, so this one build also produces
     appfs_service_daemon.exe - nothing else to run for that.
  2. Runs windeployqt to stage fs_service.exe and appfs_service_daemon.exe plus
     every Qt/WebEngine runtime file either needs (DLLs, plugins, qml modules,
     QtWebEngineProcess.exe + its resources).
  3. Compiles deploy\windows\fs_service.iss with Inno Setup (ISCC.exe) into a
     single setup .exe under dist\.

  See deploy\windows\README.md for prerequisites and known limitations.

.PARAMETER QtDir
  Path to the Qt install to build/deploy against, e.g. C:\Qt\6.10.2\msvc2022_64.
  Auto-detected from qmake6/qmake on PATH if omitted.

.PARAMETER Generator
  CMake generator to use. Defaults to Ninja if available, else the CMake default
  (typically the latest installed Visual Studio).

.PARAMETER NoPause
  Skip the "press any key" pause at the end. Use this for CI/unattended runs -
  leave it off for interactive/double-clicked use, otherwise a failure's error
  message flashes and disappears when the console window closes (this is why an
  earlier version of this script could look like it "failed silently": it wasn't
  silent, the window just closed before the error could be read).
#>
param(
    [string]$QtDir = "",
    [string]$Generator = "",
    [switch]$NoPause
)

$ErrorActionPreference = "Stop"
$ExitCode = 0

function Pause-IfInteractive {
    if (-not $NoPause) {
        Write-Host ""
        Read-Host "Press Enter to close this window"
    }
}

try {
    $ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
    $ProjectRoot = (Resolve-Path (Join-Path $ScriptDir "..\..")).Path
    Set-Location $ProjectRoot
    Write-Host "== fs_service Windows installer build ==" -ForegroundColor Cyan
    Write-Host "Project root: $ProjectRoot"

    # --- Locate Qt ---
    Write-Host "`n[1/6] Locating Qt..." -ForegroundColor Cyan
    if (-not $QtDir) {
        $qmake = Get-Command qmake6.exe -ErrorAction SilentlyContinue
        if (-not $qmake) { $qmake = Get-Command qmake.exe -ErrorAction SilentlyContinue }
        if (-not $qmake) {
            throw "No Qt install found. Pass -QtDir <path> (e.g. -QtDir C:\Qt\6.10.2\msvc2022_64) or put qmake6.exe/qmake.exe on PATH."
        }
        $QtDir = Split-Path -Parent (Split-Path -Parent $qmake.Source)
    }
    if (-not (Test-Path $QtDir)) {
        throw "QtDir does not exist: $QtDir"
    }
    $qmakeExe = Join-Path $QtDir "bin\qmake6.exe"
    if (-not (Test-Path $qmakeExe)) { $qmakeExe = Join-Path $QtDir "bin\qmake.exe" }
    if (-not (Test-Path $qmakeExe)) {
        throw "No qmake6.exe/qmake.exe found under $QtDir\bin - is this really a Qt install directory?"
    }
    Write-Host "Using Qt at $QtDir"

    $qtVersion = (& $qmakeExe -query QT_VERSION).Trim()
    Write-Host "Qt version: $qtVersion"
    if ($qtVersion -match "^6\.(\d+)\." ) {
        $minor = [int]$Matches[1]
        if ($minor -lt 10) {
            throw "Project requires Qt 6.10 or newer (found $qtVersion)."
        }
    } else {
        Write-Warning "Could not parse Qt version '$qtVersion' - continuing anyway, but expect trouble if this isn't Qt 6.10+."
    }

    # --- Version, read from the same single-source-of-truth VERSION file
    # CMakeLists.txt itself reads (see its own comment on this) -- not parsed out
    # of CMakeLists.txt's project() call, which no longer has the literal version
    # number in it, so it never drifts out of sync with what actually gets built.
    Write-Host "`n[2/6] Reading app version..." -ForegroundColor Cyan
    $AppVersion = (Get-Content "VERSION" -Raw).Trim()
    if (-not $AppVersion) {
        throw "VERSION file is empty or missing at the project root."
    }
    Write-Host "App version: $AppVersion"

    # --- Configure + build ---
    Write-Host "`n[3/6] Configuring + building (Release)..." -ForegroundColor Cyan
    $BuildDir = Join-Path $ProjectRoot "build-windows-release"
    $cmakeArgs = @("-S", ".", "-B", $BuildDir, "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=$QtDir")
    if ($Generator) {
        $cmakeArgs += @("-G", $Generator)
    } elseif (Get-Command ninja.exe -ErrorAction SilentlyContinue) {
        $cmakeArgs += @("-G", "Ninja")
    }

    Write-Host "cmake $($cmakeArgs -join ' ')"
    & cmake @cmakeArgs
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed (exit $LASTEXITCODE) - see the CMake output above for the actual error." }

    & cmake --build $BuildDir --config Release --parallel $env:NUMBER_OF_PROCESSORS
    if ($LASTEXITCODE -ne 0) { throw "cmake build failed (exit $LASTEXITCODE) - see the compiler output above for the actual error." }

    # Installers are only ever produced for a tested build (this project's release
    # rule): run the whole test suite before staging/packaging. ctest is invoked on
    # the build dir so it picks up the exact binaries just built, and a single
    # failure aborts the release instead of shipping an untested installer.
    Write-Host "`n[3b/6] Running tests (ctest)..." -ForegroundColor Cyan
    & ctest --test-dir $BuildDir -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "ctest failed (exit $LASTEXITCODE) - not packaging an untested build." }

    # Explicit real-device gate: these tests parse committed captures from actual
    # 102/212/SI-3K hardware (tests/data) and run them through the report pipeline.
    # They fail (not skip) when a sample is missing, so a synthetic-only build cannot
    # produce an installer.
    Write-Host "`n[3c/6] Running real-device regression samples (ctest -L realdata)..." -ForegroundColor Cyan
    & ctest --test-dir $BuildDir -C Release -L realdata --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "real-device sample tests failed (exit $LASTEXITCODE) - not packaging." }

    # The exe is versioned (fs_service-<version>.exe, via CMakeLists.txt's
    # OUTPUT_NAME). Resolve EXACTLY the version being packaged: a wildcard
    # "fs_service*.exe" + First picked the previous release's exe left in the build
    # tree (1.3.1 setup shipped fs_service-1.3.0.exe because both files existed), and
    # the installer then created shortcuts/launch entries for the wrong version.
    $ExeItem = Get-ChildItem -Path $BuildDir -Recurse -Filter "fs_service-$AppVersion.exe" -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notlike "*daemon*" } | Select-Object -First 1
    if (-not $ExeItem) {
        $found = (Get-ChildItem -Path $BuildDir -Recurse -Filter "fs_service-*.exe" -File -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -notlike "*daemon*" } | Select-Object -ExpandProperty Name) -join ", "
        throw "fs_service-$AppVersion.exe not found under $BuildDir after a successful build (found: $found)."
    }
    $exeVersion = $ExeItem.VersionInfo.ProductVersion
    if ($exeVersion -ne $AppVersion) {
        throw "Built exe '$($ExeItem.Name)' reports ProductVersion '$exeVersion', expected '$AppVersion' - refusing to package a mismatched binary."
    }
    if ($ExeItem.Name -ne "fs_service-$AppVersion.exe") {
        throw "Resolved exe '$($ExeItem.Name)' does not match fs_service-$AppVersion.exe - refusing to package it."
    }
    Write-Host "Built: $($ExeItem.FullName) (ProductVersion $exeVersion)"

    # fs_service_daemon is built from daemon/ in this repo by the root CMakeLists.txt
    # (add_subdirectory(daemon ...)), so the same build above always produces
    # appfs_service_daemon.exe - nothing extra to configure/build here. Missing it is
    # a hard error, not a warning: the installer is the only way users get autostart,
    # and a setup package silently shipped without the daemon is exactly the
    # "works until they restart" failure this project already had.
    $DaemonExeItem = Get-ChildItem -Path $BuildDir -Recurse -Filter "appfs_service_daemon.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $DaemonExeItem) { throw "appfs_service_daemon.exe not found anywhere under $BuildDir after a successful build - daemon/ is part of this repo, so this shouldn't happen; check the build output above." }
    Write-Host "Built: $($DaemonExeItem.FullName)"

    # --- Stage a clean deploy directory ---
    Write-Host "`n[4/6] Staging deploy directory..." -ForegroundColor Cyan
    $StageDir = Join-Path $ProjectRoot "deploy-stage"
    if (Test-Path $StageDir) { Remove-Item $StageDir -Recurse -Force }
    New-Item -ItemType Directory -Path $StageDir | Out-Null
    Copy-Item $ExeItem.FullName -Destination $StageDir
    Copy-Item $DaemonExeItem.FullName -Destination $StageDir

    # --- windeployqt: stages every Qt/WebEngine runtime file the exe needs ---
    $WinDeployQt = Join-Path $QtDir "bin\windeployqt6.exe"
    if (-not (Test-Path $WinDeployQt)) { $WinDeployQt = Join-Path $QtDir "bin\windeployqt.exe" }
    if (-not (Test-Path $WinDeployQt)) { throw "windeployqt not found under $QtDir\bin" }

    # Use the exe's actual (versioned) staged name, not a hardcoded literal - it was
    # copied above preserving $ExeItem.Name, so a literal "fs_service.exe" here would
    # silently point windeployqt at a file that no longer exists under that name.
    $stagedExe = Join-Path $StageDir $ExeItem.Name
    $stagedVersion = (Get-Item $stagedExe).VersionInfo.ProductVersion
    if ($stagedVersion -ne $AppVersion) {
        throw "Staged exe '$stagedExe' reports ProductVersion '$stagedVersion', expected '$AppVersion'."
    }
    & $WinDeployQt --release --compiler-runtime --qmldir "src\ui\qml" $stagedExe
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed (exit $LASTEXITCODE)" }

    # Separate windeployqt pass for the daemon: it links a different, smaller set of
    # Qt modules (Core/SerialPort/Gui only, no Quick/WebEngine/Multimedia) than
    # fs_service.exe, so its own dependency walk can surface files (e.g. a platform
    # plugin) the fs_service pass alone wouldn't necessarily have staged. Same target
    # directory as above - windeployqt only adds what's missing, doesn't disturb what's
    # already staged there.
    $stagedDaemonExe = Join-Path $StageDir "appfs_service_daemon.exe"
    & $WinDeployQt --release --compiler-runtime $stagedDaemonExe
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed for appfs_service_daemon.exe (exit $LASTEXITCODE)" }

    # windeployqt has auto-detected and copied QtWebEngineProcess.exe + its resources
    # for a while now, but this is a safety net in case that ever silently regresses
    # for this Qt build - same rationale as the explicit copy on the Linux side.
    $webEngineProcess = Join-Path $StageDir "QtWebEngineProcess.exe"
    if (-not (Test-Path $webEngineProcess)) {
        Write-Warning "windeployqt did not stage QtWebEngineProcess.exe - copying it and its resources manually."
        Copy-Item (Join-Path $QtDir "bin\QtWebEngineProcess.exe") -Destination $StageDir
        Copy-Item (Join-Path $QtDir "resources") -Destination $StageDir -Recurse -ErrorAction SilentlyContinue
        Copy-Item (Join-Path $QtDir "translations\qtwebengine_locales") -Destination (Join-Path $StageDir "translations\qtwebengine_locales") -Recurse -ErrorAction SilentlyContinue
    }
    Write-Host "Staged: $StageDir"

    # --- Inno Setup ---
    Write-Host "`n[5/6] Locating Inno Setup..." -ForegroundColor Cyan
    $IsccCmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    $IsccPath = $null
    if ($IsccCmd) {
        $IsccPath = $IsccCmd.Source
    } else {
        $defaultIscc = "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"
        if (Test-Path $defaultIscc) { $IsccPath = $defaultIscc }
    }
    if (-not $IsccPath) {
        throw "ISCC.exe (Inno Setup Compiler) not found. Install Inno Setup 6 (https://jrsoftware.org/isinfo.php) or put ISCC.exe on PATH."
    }
    Write-Host "Using ISCC at $IsccPath"

    Write-Host "`n[6/6] Compiling installer..." -ForegroundColor Cyan
    $DistDir = Join-Path $ProjectRoot "dist"
    New-Item -ItemType Directory -Path $DistDir -Force | Out-Null

    & $IsccPath "/DMyAppVersion=$AppVersion" "/DMyAppExeName=$($ExeItem.Name)" "/DSourceDir=$StageDir" (Join-Path $ScriptDir "fs_service.iss")
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup compile failed (exit $LASTEXITCODE) - see the ISCC output above for the actual error." }

    Write-Host "`nDone. Installer(s):" -ForegroundColor Green
    Get-ChildItem $DistDir -Filter "FSServiceSetup-*.exe" | ForEach-Object { Write-Host $_.FullName }
}
catch {
    Write-Host "`nFAILED: $($_.Exception.Message)" -ForegroundColor Red
    if ($_.InvocationInfo -and $_.InvocationInfo.ScriptName) {
        Write-Host "  at $($_.InvocationInfo.ScriptName):$($_.InvocationInfo.ScriptLineNumber)" -ForegroundColor Red
    }
    $ExitCode = 1
}
finally {
    Pause-IfInteractive
}

exit $ExitCode
