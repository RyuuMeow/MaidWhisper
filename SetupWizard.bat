@echo off
setlocal

set "SETUP_SCRIPT=%~dp0tools\gpt-sovits-setup\setup-gpt-sovits.ps1"
if not exist "%SETUP_SCRIPT%" set "SETUP_SCRIPT=%~dp0packaging\gpt-sovits-setup\setup-gpt-sovits.ps1"

if not exist "%SETUP_SCRIPT%" (
    echo GPT-SoVITS setup script was not found.
    echo Expected: %SETUP_SCRIPT%
    pause
    exit /b 1
)

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SETUP_SCRIPT%" %*
set "SETUP_EXIT_CODE=%ERRORLEVEL%"

if not "%SETUP_EXIT_CODE%"=="0" (
    echo.
    echo GPT-SoVITS setup did not complete successfully.
    pause
)

exit /b %SETUP_EXIT_CODE%
