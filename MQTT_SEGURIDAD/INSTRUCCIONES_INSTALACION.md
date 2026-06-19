# FUNGIFARM - Instalacion del Sistema de Seguridad MQTT

## Requisitos

- Windows 10/11 con PowerShell
- Mosquitto broker: https://mosquitto.org/download/ (seleccionar Windows)
- Git for Windows (incluye OpenSSL): https://git-scm.com/download/win
- Arduino IDE con librerias: `PubSubClient`, `TFT_eSPI`, `ArduinoJson`

---

## PASO 1 — Instalar Mosquitto

1. Descargar e instalar Mosquitto para Windows
2. Durante la instalacion, marcar la opcion de agregar al PATH
3. Verificar con: `mosquitto --version` en CMD

---

## PASO 2 — Generar Certificados TLS

```
Doble click en: MQTT_SEGURIDAD\broker\generate_certs.bat
(Ejecutar como Administrador)
```

Esto genera en `C:\mosquitto\certs\`:
- `ca.crt` — CA publica (copiar al ESP32)
- `server.crt` — certificado del broker
- `server.key` — clave privada del broker

---

## PASO 3 — Crear Usuarios

```
Doble click en: MQTT_SEGURIDAD\broker\setup_users.bat
```

Usuarios creados:
| Usuario | Password | Permisos |
|---------|----------|----------|
| esp32_fungifarm | Esp32@FungiFarm2024! | Publicar sensores, leer/escribir actuadores |
| app_android | App@FungiFarm2024! | Leer todo, controlar actuadores |
| monitor_readonly | Monitor@FungiFarm2024! | Solo leer sensores/sistema/alertas |

---

## PASO 4 — Copiar Configuracion del Broker

Copiar `MQTT_SEGURIDAD\broker\mosquitto.conf` a `C:\Program Files\mosquitto\`
Copiar `MQTT_SEGURIDAD\broker\acl` a `C:\mosquitto\config\`

---

## PASO 5 — Iniciar el Broker

```cmd
mosquitto -c "C:\Program Files\mosquitto\mosquitto.conf" -v
```

Deberias ver:
```
Opening ipv4 listen socket on port 8883.
```

---

## PASO 6 — Configurar el ESP32

1. Obtener tu IP local: ejecutar `ipconfig` y anotar la IP de tu adaptador WiFi
2. Editar `MQTT_SEGURIDAD\esp32\mqtt_credentials.h`:
   - Cambiar `MQTT_BROKER_IP` por tu IP local
3. Abrir el contenido de `C:\mosquitto\certs\ca.crt` con el Bloc de Notas
4. Pegar el contenido (entre `-----BEGIN...` y `-----END...`) en la variable `CA_CERT` de `mqtt_credentials.h`
5. Instalar libreria `TFT_eSPI` en Arduino IDE y configurarla para TTGO T-Display:
   - En Arduino IDE: Herramientas > Gestionar Librerias > buscar TFT_eSPI
   - En el archivo `User_Setup_Select.h` de la libreria, descomentar: `#include <User_Setups/Setup25_TTGO_T_Display.h>`
6. Instalar `PubSubClient` y `ArduinoJson` desde el gestor de librerias
7. Compilar y subir `FUNGIFARM_MQTT_SEC.ino` al ESP32

---

## PASO 7 — Ejecutar Pruebas de Seguridad

```
Doble click en: MQTT_SEGURIDAD\pruebas\test_seguridad.bat
```

Los resultados se guardan en `resultados_pruebas.txt`.

---

## PASO 8 — Verificar con Wireshark (opcional)

1. Descargar Wireshark e instalar con Npcap
2. Iniciar captura en tu adaptador de red
3. Filtro: `tcp.port == 8883`
4. Enviar un mensaje de prueba con `sniffer_demo.bat`
5. Verificar que los paquetes muestran `TLSv1.2 Application Data` (no JSON visible)

---

## Topicos MQTT y sus permisos

```
fungifarm/sensores        <- ESP32 publica, App lee
fungifarm/sistema         <- ESP32 publica, App lee
fungifarm/alertas         <- ESP32 publica, App lee
fungifarm/actuadores/#    <- ESP32 y App leen/escriben
fungifarm/historial       <- ESP32 publica
fungifarm/actuadores/cmd  <- App publica, ESP32 suscrito
```

---

## Solucionar Problemas

**Error de certificado en ESP32:**
- Verificar que el CA_CERT en `mqtt_credentials.h` coincide exactamente con `C:\mosquitto\certs\ca.crt`
- Verificar que la fecha/hora del ESP32 es correcta (NTP)

**Error de conexion TLS:**
- Verificar que el broker esta corriendo en puerto 8883
- Verificar la IP del broker en `mqtt_credentials.h`

**Error de autenticacion:**
- Verificar usuario/password en `mqtt_credentials.h`
- Verificar que `setup_users.bat` se ejecuto correctamente
