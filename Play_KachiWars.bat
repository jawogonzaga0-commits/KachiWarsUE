@echo off
title Kachi Wars - PC Worth MOBA Arena
set "UE_EDITOR=C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "UPROJECT=%~dp0KachiWarsUE.uproject"

if not exist "%UE_EDITOR%" (
    echo [ERROR] Unreal Engine 5.8 was not found at:
    echo   %UE_EDITOR%
    pause
    exit /b 1
)

echo Launching Kachi Wars (Local Solo + LAN Multiplayer)...
start "" "%UE_EDITOR%" "%UPROJECT%" /Game/KachiWars/Maps/L_Arena -game -windowed -ResX=1600 -ResY=900 -nosplash %*
