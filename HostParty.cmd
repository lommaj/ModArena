@echo off
setlocal
title ModArena - Private server
cd /d "%~dp0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Tools\HostParty.ps1"
if errorlevel 1 pause
