@echo off
title FUNGIFARM - Pruebas de Seguridad
powershell.exe -ExecutionPolicy Bypass -File "%~dp0probar_seguridad.ps1"
pause
