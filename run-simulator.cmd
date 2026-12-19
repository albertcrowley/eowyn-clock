@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\simulator.ps1" -Action run
if errorlevel 1 pause
