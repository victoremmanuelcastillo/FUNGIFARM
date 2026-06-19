@echo off
:: Lanza el puente MQTT->Firebase sin problemas de politica de ejecucion
:: Doble clic para arrancar
title FUNGIFARM - Puente MQTT a Firebase
powershell.exe -ExecutionPolicy Bypass -File "%~dp0mqtt_a_firebase.ps1"
pause
