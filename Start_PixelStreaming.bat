@echo off
title Kachi Wars — Pixel Streaming 2 Web Host
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\PixelStreaming\start_pixel_streaming.ps1" %*
pause
