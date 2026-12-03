@echo off
setlocal
cd /d "%~dp0"
where gcc >nul 2>nul
if errorlevel 1 (
  echo GCC was not found. Install MSYS2 UCRT64 GCC and add its bin folder to PATH.
  exit /b 1
)
set "SCHEDULX_GCC=gcc"
if exist "C:\Qt\Tools\mingw1310_64\bin\gcc.exe" set "SCHEDULX_GCC=C:\Qt\Tools\mingw1310_64\bin\gcc.exe"
if not exist build mkdir build
echo Building SchedulX backend...
"%SCHEDULX_GCC%" -static -std=c11 -Wall -Wextra -Wpedantic -O2 -Ibackend backend/main.c backend/server.c backend/process.c backend/queue.c backend/scheduler.c backend/dsa.c backend/memory.c -o build\schedulx_v2.exe -lws2_32
if errorlevel 1 exit /b 1
echo Building C unit tests...
"%SCHEDULX_GCC%" -static -std=c11 -Wall -Wextra -Wpedantic -O2 -Ibackend backend/process.c backend/queue.c backend/scheduler.c tests/test_scheduler.c -o build\test_scheduler_v2.exe -lm
if errorlevel 1 exit /b 1
"%SCHEDULX_GCC%" -static -std=c11 -Wall -Wextra -Wpedantic -O2 -Ibackend backend/process.c tests/test_process.c -o build\test_process_v2.exe
if errorlevel 1 exit /b 1
"%SCHEDULX_GCC%" -static -std=c11 -Wall -Wextra -Wpedantic -O2 -Ibackend backend/dsa.c tests/test_dsa.c -o build\test_dsa_v2.exe
if errorlevel 1 exit /b 1
"%SCHEDULX_GCC%" -static -std=c11 -Wall -Wextra -Wpedantic -O2 -Ibackend backend/memory.c tests/test_memory.c -o build\test_memory_v2.exe
if errorlevel 1 exit /b 1
echo Build succeeded. Run test.bat to execute tests, then run.bat to launch the app.
endlocal
