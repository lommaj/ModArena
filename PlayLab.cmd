@echo off
setlocal
set "UE=%USERPROFILE%\Epic Games\UE_5.9"
if defined UE_ROOT set "UE=%UE_ROOT%"
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0ModArena.uproject" -game -windowed -ResX=1440 -ResY=810 -NoSplash
