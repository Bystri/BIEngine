@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0newproject.ps1" %*
exit /b %errorlevel%
