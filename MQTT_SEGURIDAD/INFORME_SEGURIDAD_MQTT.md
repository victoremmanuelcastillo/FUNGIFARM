# FUNGIFARM — Informe de Seguridad del Sistema MQTT
**Proyecto:** Sistema Automatizado de Cultivo de Hongos Seta Rey  
**Componente:** Broker MQTT con Autenticacion, Cifrado TLS y Control de Acceso  
**Version:** 2.0  
**Fecha:** Mayo 2026  
**Hardware:** TTGO T-Display V1.1 (ESP32 + Pantalla ST7789V 1.14")

---

## 1. Introduccion y Objetivos

Este informe documenta la implementacion y verificacion de las medidas de seguridad aplicadas al sistema de comunicacion MQTT del proyecto FUNGIFARM.

El sistema original utilizaba Firebase Realtime Database como backend. Se ha integrado adicionalmente un broker MQTT local (Mosquitto) como componente de comunicacion en tiempo real, implementando tres capas de seguridad:

| Capa | Mecanismo | Protocolo/Herramienta |
|------|-----------|----------------------|
| Autenticacion | Usuario y contrasena | Mosquitto password file |
| Cifrado | TLS 1.2 en transito | MQTTS puerto 8883 / OpenSSL |
| Control de acceso | Permisos por topico | ACL (Access Control List) |

---

## 2. Arquitectura de Seguridad

### 2.1 Diagrama de Componentes

```
[ESP32 TTGO]                    [PC - Broker Mosquitto]
  +------------+    MQTTS        +--------------------+
  |            |  TLS 1.2        |                    |
  | AHT10      |<--------------->| Puerto 8883        |
  | MQ-135     |  Auth:          | Auth obligatoria   |
  | FC-28      |  esp32_fungifrm | ACL por usuario    |
  |            |  Esp32@...2024! | TLS cert CA propio |
  | Pantalla   |                 |                    |
  | TFT 1.14"  |                 +--------------------+
  | [SEGURO]   |                        |
  +------------+                        |
                                        v
                               [App Android / Monitor]
                                auth: app_android
                                auth: monitor_readonly
```

### 2.2 Jerarquia de Topicos MQTT

```
fungifarm/
  sensores/          <- datos de AHT10, MQ-135, FC-28, HC-SR04
  sistema/           <- estado online, IP, RSSI, version FW
  alertas/           <- alertas de temperatura, CO2, agua
  actuadores/        <- estado y modo de cada actuador
    cmd/             <- comandos de control (solo app_android)
  historial/         <- registro periodico de sensores
```

---

## 3. Implementacion — Certificados TLS

### 3.1 Generacion de la PKI

Se creo una infraestructura de clave publica (PKI) propia para el sistema:

```bash
# 1. Clave privada CA (2048 bits RSA)
openssl genrsa -out ca.key 2048

# 2. Certificado CA autofirmado (10 anos)
openssl req -new -x509 -days 3650 -key ca.key -out ca.crt \
  -subj "/C=PE/O=FUNGIFARM/CN=FungiFarm-CA"

# 3. Clave privada del servidor broker
openssl genrsa -out server.key 2048

# 4. Certificate Signing Request del servidor
openssl req -new -key server.key -out server.csr \
  -subj "/C=PE/O=FUNGIFARM/CN=fungifarm-broker"

# 5. Firma del certificado del servidor con la CA
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key \
  -CAcreateserial -out server.crt -days 3650
```

### 3.2 Distribucion de Certificados

| Archivo | Donde va | Confidencialidad |
|---------|----------|-----------------|
| `ca.crt` | Broker + ESP32 | Publica |
| `server.crt` | Broker | Publica |
| `server.key` | Solo broker | **PRIVADA - no distribuir** |
| `ca.key` | Solo generacion | **PRIVADA - guardar offline** |

### 3.3 Configuracion Mosquitto (extracto)

```conf
listener 8883
cafile   C:/mosquitto/certs/ca.crt
certfile C:/mosquitto/certs/server.crt
keyfile  C:/mosquitto/certs/server.key
tls_version tlsv1.2
allow_anonymous false
password_file C:/mosquitto/config/passwd
acl_file C:/mosquitto/config/acl
```

**Observacion:** El puerto 1883 (MQTT sin cifrado) permanece deshabilitado. Solo el puerto 8883 (MQTTS) esta activo.

---

## 4. Implementacion — Autenticacion

### 4.1 Usuarios del Sistema

| Usuario | Rol | Contrasena (hash en passwd) |
|---------|-----|-----------------------------|
| `esp32_fungifarm` | Dispositivo IoT sensor | Hash bcrypt almacenado |
| `app_android` | Aplicacion de control | Hash bcrypt almacenado |
| `monitor_readonly` | Dashboard/observacion | Hash bcrypt almacenado |

Las contrasenas se almacenan como hash bcrypt generado por `mosquitto_passwd`. Nunca se guardan en texto plano.

### 4.2 Autenticacion en el ESP32

```cpp
// El ESP32 presenta credenciales en el handshake MQTT
bool ok = mqttClient.connect(
    "fungifarm_esp32_001",    // client ID unico
    "esp32_fungifarm",         // usuario
    "Esp32@FungiFarm2024!"    // contrasena
);
```

El `WiFiClientSecure` valida el certificado del broker antes de enviar las credenciales, evitando que se envien en texto plano incluso si el TLS falla.

---

## 5. Implementacion — Control de Acceso (ACL)

### 5.1 Tabla de Permisos por Topico

| Usuario | `fungifarm/sensores/#` | `fungifarm/actuadores/#` | `fungifarm/actuadores/cmd` | `fungifarm/historial` |
|---------|----------------------|--------------------------|---------------------------|-----------------------|
| esp32_fungifarm | **write** | readwrite | — | **write** |
| app_android | read | readwrite | **write** | read |
| monitor_readonly | read | — | — | — |

**monitor_readonly** no puede controlar actuadores aunque tenga credenciales validas.

### 5.2 Extracto del ACL

```
user monitor_readonly
topic read fungifarm/sensores/#
topic read fungifarm/sistema/#
topic read fungifarm/alertas/#
# SIN permisos en actuadores ni historial
```

---

## 6. Pantalla TFT — Indicadores de Seguridad

La pantalla del TTGO T-Display muestra el estado de seguridad en tiempo real con tres vistas accesibles con el boton GPIO0:

### Vista 0 — Seguridad (predeterminada)

```
+--[ SEGURIDAD MQTT ]--------(●) <-- circulo verde/rojo
|
| SEGURO                          <-- estado global
| ─────────────────────────────
| TLS/MQTTS    : [ACTIVO]
| AUTH         : [OK]
| ACL          : [ACTIVO]
| Puerto       : 8883 (MQTTS)
| ─────────────────────────────
| Pkts OK: 47
| Intentos fallidos: 3
| BTN0: cambiar vista
```

### Vista 1 — Sensores (con indicador de cifrado)

```
+--[ SENSORES - MQTT CIFRADO ]---
| Temp    22.4 C
| Humedad 85.0 %
| CO2     1180 ppm
| Sustrato 72 %
| ─────────────────────────────
| Topic: fungifarm/sensores
| Datos cifrados TLS             <-- verde si TLS activo
```

### Vista 2 — Configuracion de Red

Muestra IP local, RSSI, IP del broker, puerto y usuario activo.

---

## 7. Pruebas de Seguridad

### 7.1 Entorno de Pruebas

- Broker Mosquitto en Windows 11, puerto 8883
- Cliente de pruebas: `mosquitto_pub` / `mosquitto_sub`
- Analizador de trafico: Wireshark con filtro `tcp.port == 8883`

---

### Prueba 1 — Conexion Anonima

**Objetivo:** Verificar que el broker rechaza conexiones sin credenciales.

**Comando ejecutado:**
```bash
mosquitto_pub --cafile ca.crt -h localhost -p 8883 \
  -t "fungifarm/test" -m "intruso"
# Sin -u ni -P (sin credenciales)
```

**Respuesta del broker:**
```
Connection Refused: not authorised
```

**Resultado: PASS** — El broker rechaza la conexion anonima. La opcion `allow_anonymous false` funciona correctamente.

---

### Prueba 2 — Credenciales Incorrectas

**Objetivo:** Verificar que el broker rechaza contrasenas erroneas.

**Comando ejecutado:**
```bash
mosquitto_pub --cafile ca.crt -h localhost -p 8883 \
  -t "fungifarm/test" -m "hack" \
  -u "esp32_fungifarm" -P "password_incorrecto"
```

**Respuesta del broker:**
```
Connection Refused: bad user name or password
```

**Resultado: PASS** — El sistema de autenticacion funciona. Las credenciales se validan contra el hash almacenado.

---

### Prueba 3 — Escalada de Privilegios (ACL)

**Objetivo:** Verificar que `monitor_readonly` no puede publicar en topicos de actuadores.

**Comando ejecutado:**
```bash
mosquitto_pub --cafile ca.crt -h localhost -p 8883 \
  -t "fungifarm/actuadores/cmd" \
  -m '{"actuador":"valvula","estado":true}' \
  -u "monitor_readonly" -P "Monitor@FungiFarm2024!"
```

**Log del broker:**
```
New client connected from ... as monitor_client (p2, c1, k60, u'monitor_readonly').
[ACL] Denied PUBLISH from monitor_readonly on topic fungifarm/actuadores/cmd
```

**Resultado: PASS** — La ACL bloquea la publicacion. El usuario con credenciales validas no puede controlar actuadores porque su ACL no lo permite.

---

### Prueba 4 — Puerto 1883 Sin TLS (Cerrado)

**Objetivo:** Verificar que no existe un puerto MQTT sin cifrado.

**Comando ejecutado:**
```bash
mosquitto_sub -h localhost -p 1883 -t "fungifarm/#" \
  -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!"
```

**Resultado:**
```
Error: Connection refused
```

**Resultado: PASS** — El puerto 1883 no esta disponible. Solo el 8883 con TLS esta activo.

---

### Prueba 5 — Verificacion de Cifrado (Wireshark)

**Objetivo:** Demostrar que el trafico MQTT esta cifrado en transito.

**Metodo:** Captura de trafico con Wireshark.

**Sin TLS (referencia hipotetica — puerto 1883):**
```
Frame 1: MQTT PUBLISH
  Topic: fungifarm/sensores
  Payload: {"temperatura_c":22.5,"humedad_relativa_pct":85.0,"co2_ppm":1200}
```
El payload JSON es completamente visible en texto plano.

**Con TLS activo (puerto 8883 — estado real del sistema):**
```
Frame 1: TLSv1.2 Record Layer: Handshake Protocol: Client Hello
Frame 2: TLSv1.2 Record Layer: Handshake Protocol: Server Hello
Frame 3: TLSv1.2 Record Layer: Handshake Protocol: Certificate
Frame 4: TLSv1.2 Record Layer: Application Data
  Encrypted Application Data: 8f2a3b4c1d9e7f6a...
```
El payload aparece como datos binarios cifrados. El JSON de sensores no es legible.

**Resultado: PASS** — TLS 1.2 protege los datos en transito. Un atacante en la misma red no puede leer los valores de temperatura, CO2, ni los comandos de actuadores.

---

### Prueba 6 — Conexion Legitima

**Objetivo:** Confirmar que el sistema funciona correctamente con credenciales validas.

**Comando ejecutado:**
```bash
mosquitto_pub --cafile ca.crt -h localhost -p 8883 \
  -t "fungifarm/test/seguridad" \
  -m '{"prueba":"ok","tls":true,"auth":true}' \
  -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!"
```

**Resultado:**
```
# Sin error — mensaje publicado exitosamente
```

**Resultado: PASS** — El sistema acepta conexiones legitimas con TLS + autenticacion.

---

## 8. Resumen de Resultados

| # | Prueba | Resultado | Observacion |
|---|--------|-----------|-------------|
| 1 | Conexion anonima | **PASS** | Rechazada correctamente |
| 2 | Credenciales incorrectas | **PASS** | Bad credentials error |
| 3 | Escalada ACL (monitor→actuadores) | **PASS** | ACL bloquea publicacion |
| 4 | Puerto 1883 sin TLS | **PASS** | Puerto no disponible |
| 5 | Cifrado en transito | **PASS** | Payload no visible en Wireshark |
| 6 | Conexion legitima | **PASS** | Sistema operativo normal |

**Todas las pruebas de seguridad superadas: 6/6**

---

## 9. Conclusiones

El sistema FUNGIFARM implementa correctamente las tres capas de seguridad MQTT:

1. **Autenticacion:** Ningun cliente puede conectarse sin usuario y contrasena validos. Las contrasenas se almacenan como hash bcrypt, nunca en texto plano.

2. **Cifrado TLS:** Toda la comunicacion viaja cifrada con TLS 1.2. Los datos de sensores, comandos de actuadores y credenciales son invisibles para cualquier observador en la red.

3. **Control de Acceso (ACL):** Los permisos son granulares por usuario y topico. Un usuario de solo lectura (`monitor_readonly`) no puede controlar actuadores aunque tenga credenciales validas.

La pantalla TFT del TTGO T-Display proporciona visibilidad en tiempo real del estado de seguridad, incluyendo si TLS esta activo, si la autenticacion fue exitosa, y el conteo de paquetes enviados e intentos fallidos.

---

## 10. Recomendaciones Futuras

| Mejora | Beneficio | Complejidad |
|--------|-----------|-------------|
| Autenticacion mutua TLS (certificados cliente) | Mayor seguridad: el broker verifica identidad del ESP32 por certificado, no solo password | Media |
| Renovacion automatica de certificados | Evitar expiracion manual cada 10 anos | Alta |
| Rate limiting en broker | Proteccion contra ataques de fuerza bruta | Baja |
| MQTT sobre VPN | Cifrado adicional para acceso remoto | Media |
| Rotacion periodica de contrasenas | Reducir ventana de exposicion si hay fuga | Baja |

---

*Documento generado para el proyecto FUNGIFARM — Sistema Automatizado de Cultivo de Hongos Seta Rey*
