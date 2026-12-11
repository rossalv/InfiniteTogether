@echo off
rem Adds (or with -Remove removes) the optional firewall rule for the host. Asks for admin.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0firewall.ps1" %*
pause
