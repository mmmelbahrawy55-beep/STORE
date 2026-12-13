@echo off
setlocal
cd /d "%~dp0"
if not exist bin mkdir bin
if exist bin\stockflow.exe (
  bin\stockflow.exe --version 2>nul | findstr /x /c:"StockFlow 2.2" >nul
  if not errorlevel 1 goto run
)
where g++ >nul 2>nul && goto gcc
for %%G in ("C:\Program Files\CodeBlocks\MinGW\bin" "C:\Program Files (x86)\CodeBlocks\MinGW\bin" "C:\msys64\ucrt64\bin" "C:\msys64\mingw64\bin" "C:\mingw64\bin") do if exist "%%~G\g++.exe" (
  set "PATH=%%~G;%PATH%"
  goto gcc
)
where cl >nul 2>nul && goto msvc
if not exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" goto missing
for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
if not defined VSROOT goto missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || goto fail
:msvc
cl /nologo /EHsc /utf-8 /std:c++14 /O2 /Iinclude src\api.cpp src\bubble_sort.cpp src\console.cpp src\linked_list.cpp src\main.cpp src\models.cpp src\order_queue.cpp src\persistence.cpp src\product_bst.cpp src\server.cpp src\store.cpp /Fobin\ /Febin\stockflow.exe /link ws2_32.lib shell32.lib
if errorlevel 1 goto fail
goto run
:gcc
g++ -std=c++11 -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 -static -Iinclude src\api.cpp src\bubble_sort.cpp src\console.cpp src\linked_list.cpp src\main.cpp src\models.cpp src\order_queue.cpp src\persistence.cpp src\product_bst.cpp src\server.cpp src\store.cpp -o bin\stockflow.exe -lws2_32 -lshell32
if errorlevel 1 goto fail
:run
if "%~1"=="" (
  bin\stockflow.exe --open
) else (
  bin\stockflow.exe %*
)
if errorlevel 1 goto fail
exit /b 0
:missing
start "" notepad "%~dp0README.md"
echo Install Code::Blocks with MinGW, GCC for Windows, or Visual Studio C++ Build Tools.
:fail
pause
exit /b 1
