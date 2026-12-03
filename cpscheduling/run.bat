@echo off
setlocal
cd /d "%~dp0"
call build.bat
if errorlevel 1 exit /b 1
if not exist frontend\vendor\three.module.js (
  echo Three.js is not installed locally yet.
  echo Run setup-three.bat once while online, then run this file again.
  exit /b 1
)
echo Opening SchedulX at http://127.0.0.1:8080
start "" http://127.0.0.1:8080
build\schedulx_v2.exe 8080
if errorlevel 1 echo SchedulX stopped. Check whether port 8080 is already in use.
endlocal
