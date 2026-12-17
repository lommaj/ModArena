@echo off
setlocal
set "editor=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%editor%" (echo Unreal Editor 5.9 missing. & pause & exit /b 1)
start "ModArena Private Client" "%editor%" "%~dp0ModArena.uproject" /Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup -game -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding -PrivateClient
