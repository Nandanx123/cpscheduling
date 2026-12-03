@echo off
setlocal
cd /d "%~dp0"
if not exist frontend\vendor mkdir frontend\vendor
echo Downloading pinned Three.js r170 files into frontend\vendor...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $base='https://unpkg.com/three@0.170.0'; Invoke-WebRequest ($base+'/build/three.module.js') -OutFile 'frontend/vendor/three.module.js'; Invoke-WebRequest ($base+'/examples/jsm/controls/OrbitControls.js') -OutFile 'frontend/vendor/OrbitControls.js'"
if errorlevel 1 (
  echo Three.js setup failed. Check your internet connection and try again.
  exit /b 1
)
echo Three.js is installed locally. The app can now run without internet access.
endlocal
