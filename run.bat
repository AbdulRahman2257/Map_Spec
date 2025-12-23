@echo off
setlocal enabledelayedexpansion

echo ========================================
echo Map_Spec Launcher
echo ========================================
echo.

:: Check if executable exists
if not exist "build\Release\Map_Spec.exe" (
    echo [ERROR] Map_Spec.exe not found!
    echo.
    echo The application has not been built yet.
    echo Please run build_auto_fixed.bat or build_with_shortcut.bat first.
    echo.
    pause
    exit /b 1
)

echo Starting Map_Spec...
echo.

:: Run the application
cd build\Release
start "" "Map_Spec.exe"

:: Check if it started successfully
if !errorlevel! equ 0 (
    echo [OK] Application started successfully!
) else (
    echo [ERROR] Failed to start application
    pause
    exit /b 1
)

:: Return to original directory
cd ..\..

exit /b 0