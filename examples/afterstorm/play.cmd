@echo off
cd /d "%~dp0"
eve run
if errorlevel 1 pause
