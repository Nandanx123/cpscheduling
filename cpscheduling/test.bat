@echo off
setlocal
cd /d "%~dp0"
call build.bat
if errorlevel 1 exit /b 1
echo Running process registry tests...
build\test_process_v2.exe
if errorlevel 1 exit /b 1
echo Running DSA engine tests...
build\test_dsa_v2.exe
if errorlevel 1 exit /b 1
echo Running C memory manager tests...
build\test_memory_v2.exe
if errorlevel 1 exit /b 1
echo Running scheduler tests...
build\test_scheduler_v2.exe
if errorlevel 1 exit /b 1
echo All C tests passed.
endlocal
