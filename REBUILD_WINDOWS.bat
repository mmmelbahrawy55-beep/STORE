@echo off
setlocal
cd /d "%~dp0"
if exist bin\stockflow.exe del /q bin\stockflow.exe
if exist bin\stockflow.exe (
  echo Close the running StockFlow window before rebuilding.
  pause
  exit /b 1
)
call START_WINDOWS.bat %*
