@echo off
setlocal
set "GAME_DIR=%~dp0win32-build\bin\DeckBuilder\Debug"
if not exist "%GAME_DIR%\DeckBuilder.exe" (
    echo DeckBuilder is missing. Build the DeckBuilder target using Win32 Debug.
    pause
    exit /b 1
)
start "" /d "%GAME_DIR%" "%GAME_DIR%\DeckBuilder.exe"
exit /b %ERRORLEVEL%
