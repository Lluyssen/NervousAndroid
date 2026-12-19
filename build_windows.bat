@echo off
rem Build Windows de Nervous : voir build_windows.ps1 et BUILD_WINDOWS.md.
rem Usage : build_windows.bat [Release^|Debug]
setlocal
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_windows.ps1" -Config %CONFIG%
exit /b %ERRORLEVEL%
