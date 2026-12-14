@echo off
rem Starts one more copy of BioShock Infinite on this PC, to try the co-op mod alone (one copy
rem hosts, the other joins 127.0.0.1). Start the game from Steam first, then run this.
rem   SecondCopy.cmd -Window 960x540@960,40   in a window; your display settings are put back
rem                                           when the last copy of the game has closed
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0second_copy.ps1" %*
pause
