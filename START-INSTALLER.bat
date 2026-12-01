@echo off
rem PO-77 web installer: Web MIDI needs localhost (or https), not a file opened from the disk.
cd /d "%~dp0"
set "PY="
py -3 --version >nul 2>nul && set "PY=py -3"
if not defined PY python --version >nul 2>nul && set "PY=python"
if not defined PY (
  echo Python 3 was not found.
  echo Install it from python.org and tick "Add python.exe to PATH", then run this again.
  pause
  exit /b 1
)
echo Using: %PY%
echo Starting the installer at http://localhost:8000/install/  - keep this window open, close it when done.
start "" /min cmd /c "timeout /t 2 /nobreak >nul && start http://localhost:8000/install/"
%PY% -m http.server 8000 --bind 127.0.0.1
echo.
echo The server stopped (see the message above).
pause
