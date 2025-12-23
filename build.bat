@echo off
setlocal enabledelayedexpansion

echo ========================================
echo Auto-detecting Qt and vcpkg...
echo ========================================

:: ===== DETECT VCPKG =====
set "VCPKG_ROOT="

:: Check common vcpkg locations
set "VCPKG_PATHS=C:\vcpkg;C:\dev\vcpkg;C:\tools\vcpkg;%USERPROFILE%\vcpkg;%LOCALAPPDATA%\vcpkg"

for %%p in (%VCPKG_PATHS%) do (
    if exist "%%p\scripts\buildsystems\vcpkg.cmake" (
        set "VCPKG_ROOT=%%p"
        goto :vcpkg_found
    )
)

:: Check if vcpkg is in PATH
where vcpkg >nul 2>&1
if !errorlevel! equ 0 (
    for /f "tokens=*" %%i in ('where vcpkg') do (
        set "VCPKG_PATH=%%i"
        for %%a in ("!VCPKG_PATH!") do set "VCPKG_ROOT=%%~dpa"
        set "VCPKG_ROOT=!VCPKG_ROOT:~0,-1!"
        if exist "!VCPKG_ROOT!\scripts\buildsystems\vcpkg.cmake" (
            goto :vcpkg_found
        )
    )
)

echo [ERROR] vcpkg not found! Please install vcpkg or set VCPKG_ROOT manually.
echo Searched locations: %VCPKG_PATHS%
pause
exit /b 1

:vcpkg_found
echo [OK] Found vcpkg: !VCPKG_ROOT!

:: ===== DETECT QT =====
set "QT_ROOT="
set "QT_VERSION="

:: Check common Qt installation locations
set "QT_BASE_PATHS=C:\Qt;C:\Program Files\Qt;C:\Program Files (x86)\Qt;%USERPROFILE%\Qt;D:\Qt"

for %%b in (!QT_BASE_PATHS!) do (
    if exist "%%b" (
        echo Searching in %%b...
        
        :: Find the latest Qt version (6.x preferred)
        for /f "tokens=*" %%v in ('dir "%%b" /b /ad /o-n 2^>nul ^| findstr /r "^6\.[0-9][0-9]*\.[0-9][0-9]*$"') do (
            :: Find msvc compiler directory
            for /f "tokens=*" %%c in ('dir "%%b\%%v" /b /ad 2^>nul ^| findstr /r "msvc.*_64$"') do (
                if exist "%%b\%%v\%%c\bin\qmake.exe" (
                    set "QT_ROOT=%%b\%%v\%%c"
                    set "QT_VERSION=%%v"
                    goto :qt_found
                )
            )
        )
        
        :: If no Qt6 found, try Qt5
        for /f "tokens=*" %%v in ('dir "%%b" /b /ad /o-n 2^>nul ^| findstr /r "^5\.[0-9][0-9]*\.[0-9][0-9]*$"') do (
            for /f "tokens=*" %%c in ('dir "%%b\%%v" /b /ad 2^>nul ^| findstr /r "msvc.*_64$"') do (
                if exist "%%b\%%v\%%c\bin\qmake.exe" (
                    set "QT_ROOT=%%b\%%v\%%c"
                    set "QT_VERSION=%%v"
                    goto :qt_found
                )
            )
        )
    )
)

echo [ERROR] Qt not found! Please install Qt or set QT_ROOT manually.
echo Searched locations: !QT_BASE_PATHS!
pause
exit /b 1

:qt_found
echo [OK] Found Qt !QT_VERSION!: !QT_ROOT!

:: ===== DETECT VISUAL STUDIO =====
set "VS_GENERATOR="
set "VS_YEAR="

:: Check for Visual Studio installations
if exist "%ProgramFiles%\Microsoft Visual Studio\2022" (
    set "VS_GENERATOR=Visual Studio 17 2022"
    set "VS_YEAR=2022"
) else if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022" (
    set "VS_GENERATOR=Visual Studio 17 2022"
    set "VS_YEAR=2022"
) else if exist "%ProgramFiles%\Microsoft Visual Studio\2019" (
    set "VS_GENERATOR=Visual Studio 16 2019"
    set "VS_YEAR=2019"
) else if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2019" (
    set "VS_GENERATOR=Visual Studio 16 2019"
    set "VS_YEAR=2019"
) else (
    echo [WARNING] Visual Studio not auto-detected, using default: Visual Studio 17 2022
    set "VS_GENERATOR=Visual Studio 17 2022"
    set "VS_YEAR=2022"
)

echo [OK] Using Visual Studio: !VS_GENERATOR!

:: ===== BUILD =====
echo.
echo ========================================
echo Starting Build Process
echo ========================================
echo Qt Root: !QT_ROOT!
echo vcpkg Root: !VCPKG_ROOT!
echo Generator: !VS_GENERATOR!
echo ========================================
echo.

:: Create and enter build directory
if not exist "build" mkdir build
cd build

:: Run CMake configuration
echo [STEP 1/4] Configuring CMake...
cmake .. ^
    -DCMAKE_TOOLCHAIN_FILE="!VCPKG_ROOT!\scripts\buildsystems\vcpkg.cmake" ^
    -DCMAKE_PREFIX_PATH="!QT_ROOT!" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -G "!VS_GENERATOR!" ^
    -A x64

if !errorlevel! neq 0 (
    echo [ERROR] CMake configuration failed!
    cd ..
    pause
    exit /b 1
)

:: Build the project
echo.
echo [STEP 2/4] Building project...
cmake --build . --config Release

if !errorlevel! neq 0 (
    echo [ERROR] Build failed!
    cd ..
    pause
    exit /b 1
)

:: Deploy Qt dependencies
echo.
echo [STEP 3/4] Deploying Qt dependencies...
cd Release

if not exist "Map_Spec.exe" (
    echo [ERROR] Map_Spec.exe not found!
    cd ..\..
    pause
    exit /b 1
)

"!QT_ROOT!\bin\windeployqt.exe" Map_Spec.exe

if !errorlevel! neq 0 (
    echo [WARNING] windeployqt encountered issues, but continuing...
)

:: Get the full path to the executable
set "EXE_PATH=%CD%\Map_Spec.exe"
set "EXE_DIR=%CD%"

cd ..\..

echo.
echo [STEP 4/4] Creating desktop shortcut...

set "VBS_SCRIPT=%TEMP%\create_shortcut.vbs"
echo Set oWS = WScript.CreateObject("WScript.Shell") > "!VBS_SCRIPT!"
echo sLinkFile = oWS.SpecialFolders("Desktop") ^& "\Map_Spec.lnk" >> "!VBS_SCRIPT!"
echo Set oLink = oWS.CreateShortcut(sLinkFile) >> "!VBS_SCRIPT!"
echo oLink.TargetPath = "!EXE_PATH!" >> "!VBS_SCRIPT!"
echo oLink.WorkingDirectory = "!EXE_DIR!" >> "!VBS_SCRIPT!"
echo oLink.Description = "Map_Spec - Analyze Map_Spec maps" >> "!VBS_SCRIPT!"
echo oLink.IconLocation = "!EXE_PATH!,0" >> "!VBS_SCRIPT!"
echo oLink.Save >> "!VBS_SCRIPT!"

:: Execute VBScript
cscript //nologo "!VBS_SCRIPT!"

if !errorlevel! equ 0 (
    echo [OK] Desktop shortcut created successfully!
) else (
    echo [WARNING] Failed to create desktop shortcut
)

:: Clean up VBScript
del "!VBS_SCRIPT!" >nul 2>&1

echo.
echo ========================================
echo Build completed successfully!
echo ========================================
echo Executable location: build\Release\Map_Spec.exe
echo Desktop shortcut: Created on your Desktop
echo.

pause