@echo off
cd /d "%~dp0"
if not exist "hospital_server.exe" (
    echo hospital_server.exe not found. Building it first...
    call build.bat
    if %ERRORLEVEL% NEQ 0 exit /b 1
)

echo Starting Hospital Management Server on http://localhost:8080 ...
echo Keep this window open while using the app in your browser.
echo.
hospital_server.exe 8080
