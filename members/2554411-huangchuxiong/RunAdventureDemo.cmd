@echo off
setlocal
title DeckBuilder Adventure Demo
set "DEMO=%~dp0win32-build\Tests\Adventure\Debug\AdventureRunDemo.exe"
if not exist "%DEMO%" (
    echo Demo executable is missing. Build AdventureRunDemo in Visual Studio using Win32 Debug.
    echo Expected path: "%DEMO%"
    echo(
    pause
    exit /b 1
)

"%DEMO%"
set "DEMO_EXIT=%ERRORLEVEL%"
echo(
if "%DEMO_EXIT%"=="0" (
    echo All adventure demo checks passed.
) else (
    echo Adventure demo failed. Exit code: %DEMO_EXIT%
)
echo(
pause
exit /b %DEMO_EXIT%
