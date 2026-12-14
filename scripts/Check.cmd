@echo off
rem Shows what is installed on this PC and whether it is ready to play. Changes nothing.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Check %*
pause
