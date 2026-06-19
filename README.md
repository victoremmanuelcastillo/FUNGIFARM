# FUNGIFARM

Sistema automatizado de cultivo de hongos **Seta Rey** (*Pleurotus eryngii*) en interiores.

La cámara está construida con perfiles de aluminio y acrílico, usando botellas PET como contenedores de sustrato (aserrín). Carcasas y soportes fabricados con impresora 3D en filamento PLA.

## Hardware principal

- **MCU**: ESP32 con pantalla IPS 1.14" integrada (TTGO T-Display V1.1, chip USB CH9102F, 16MB flash)
  - La pantalla muestra estado de conexión WiFi y última sincronización con Firebase
- **Backend**: Firebase Realtime Database
- **Control**: App Android

## Sensores

| Sensor | Tipo | Variable medida |
|--------|------|-----------------|
| AHT10 | I2C | Temperatura (°C) y humedad relativa (%) ambiental |
| MQ-135 | Analógico | Concentración de CO₂ (ppm) |
| FC-28 | Analógico 3.3V–5V | Humedad del sustrato de aserrín |
| HC-SR04 + SG90 | Ultrasonido + servo | Dos posiciones: crecimiento del hongo (cm) y nivel de agua en depósito |

El servo SG90 rota el HC-SR04 entre dos posiciones, logrando dos mediciones con un solo sensor.

## Actuadores

| Actuador | Función |
|----------|---------|
| Resistencia calentadora de inmersión (12V) | Genera vapor para aumentar humedad ambiental |
| Válvula solenoide 12V 3/4" | Controla flujo de agua al aspersor |
| Aspersor tipo riego | Atomización de agua (humidificación complementaria) |
| Ventilador grande de PC | Extracción de aire (reduce CO₂ y temperatura) |
| Ventilador pequeño de PC | Circulación interna de aire |
| Servo SG90 | Rota el HC-SR04 entre posición hongo y posición agua |

## Electrónica de soporte

- Módulo relé KY-019 de 1 canal (5V/12V)
- Protoboard, jumpers M-M y M-H
- Resistencias varias
- Fuente de alimentación ajustable 3V–12V

## Condiciones de cultivo

| Fase | Temperatura | Humedad | CO₂ | Ventilación |
|------|-------------|---------|-----|-------------|
| Incubación | 24–25 °C | 80–90% | > 5000 ppm | Sin ventilación activa |
| Fructificación | 16–18 °C | 80–90% | < 1500 ppm | Ventilación activa |

## Estructura del proyecto

```
FUNGIFARM/
├── FUNGIFARM/              # Código principal ESP32
│   └── FUNGIFARM.ino
├── MQTT_SEGURIDAD/         # Configuración MQTT con TLS + autenticación
│   ├── broker/             # Config Mosquitto (ACL, certificados, usuarios)
│   ├── FUNGIFARM_MQTT_SEC/ # Firmware ESP32 con MQTT seguro
│   ├── pruebas/            # Scripts de verificación de seguridad
│   └── mqtt_a_firebase.ps1 # Puente MQTT → Firebase
├── firebase/               # Reglas y estructura de la base de datos
├── dashboard.html          # Panel de monitoreo web
├── led_control.html        # Control básico de LED vía Firebase
├── prueba_valvula/         # Sketch de prueba de la válvula solenoide
└── presentacion.html       # Presentación del proyecto
```

## Credenciales

Los archivos `credentials.h` y `mqtt_credentials.h` **no están incluidos en el repositorio** por seguridad. Debes crearlos localmente con tus propios datos antes de compilar.
