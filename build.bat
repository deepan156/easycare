@echo off
echo Compiling EasyCare Hospital Management System (C + SQLite)...
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

gcc -Wall -Wextra -O2 -Ibackend backend\main.c backend\db.c backend\http.c -o hospital_server.exe -Wl,-Bstatic -lsqlite3 -Wl,-Bdynamic -lws2_32

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo Build failed! Make sure MSYS2 UCRT64 GCC and SQLite are installed at C:\msys64\ucrt64.
    pause
    exit /b 1
)

echo.
echo Build succeeded! Run run.bat or hospital_server.exe to start the server.
