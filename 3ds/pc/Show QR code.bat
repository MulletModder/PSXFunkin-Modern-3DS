@echo off
title Funkin PSX for 3DS
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\send.ps1"
if errorlevel 1 pause
