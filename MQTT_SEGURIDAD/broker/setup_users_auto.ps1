# ================================================================
#  FUNGIFARM - Crear usuarios Mosquitto via PowerShell
#  Ejecutar despues de instalar Mosquitto
# ================================================================

$mosqPasswd = "C:\Program Files\mosquitto\mosquitto_passwd.exe"
$passwdFile = "C:\mosquitto\config\passwd"

if (-not (Test-Path $mosqPasswd)) {
    Write-Error "mosquitto_passwd.exe no encontrado en: $mosqPasswd"
    exit 1
}

Write-Host "[1/3] Usuario ESP32..."
# -c crea el archivo, -b modo batch (no interactivo)
& $mosqPasswd -c -b $passwdFile "esp32_fungifarm" "Esp32@FungiFarm2024!"

Write-Host "[2/3] Usuario App Android..."
& $mosqPasswd -b $passwdFile "app_android" "App@FungiFarm2024!"

Write-Host "[3/3] Usuario Monitor (solo lectura)..."
& $mosqPasswd -b $passwdFile "monitor_readonly" "Monitor@FungiFarm2024!"

Write-Host ""
Write-Host "Usuarios creados en: $passwdFile"
Get-Content $passwdFile
