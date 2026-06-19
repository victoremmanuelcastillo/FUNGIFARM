// ================================================================
//  FUNGIFARM v2.0 - Seguridad MQTT
//  Modulo de seguridad: Autenticacion + TLS + Control de Acceso
//  Pantalla TFT: muestra estado de seguridad en tiempo real
//
//  Hardware: TTGO T-Display V1.1 (ESP32 + ST7789V 1.14")
//  Broker:   Mosquitto con MQTTS (puerto 8883)
// ================================================================

#include "mqtt_credentials.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <TFT_eSPI.h>           // Libreria para pantalla ST7789V del TTGO
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>

// ================================================================
//  PINES - TTGO T-Display V1.1
// ================================================================
#define PIN_BTN_0   0    // Boton izquierdo
#define PIN_BTN_35  35   // Boton derecho (GPIO35 input-only, no conflicto con FC28 en este sketch)
#define PIN_SDA     21
#define PIN_SCL     22
#define PIN_MQ135   33   // MQ-135 en GPIO33
#define PIN_FC28    32   // FC28 digital (2 pines: VCC+GND) en GPIO32

// ================================================================
//  TOPICOS MQTT - jerarquia fungifarm/
// ================================================================
#define TOPIC_SENSORES    "fungifarm/sensores"
#define TOPIC_SISTEMA     "fungifarm/sistema"
#define TOPIC_ALERTAS     "fungifarm/alertas"
#define TOPIC_ACTUADORES  "fungifarm/actuadores"
#define TOPIC_HISTORIAL   "fungifarm/historial"
#define TOPIC_CMD         "fungifarm/actuadores/cmd"   // recibe comandos

// ================================================================
//  INTERVALOS
// ================================================================
#define INTERVALO_SENSORES_MS   30000UL   // 30 segundos
#define INTERVALO_RECONEXION_MS  5000UL   // 5 segundos entre reintentos
#define INTERVALO_PANTALLA_MS    2000UL   // actualizar pantalla 0.5 Hz

// ================================================================
//  ESTADO DE SEGURIDAD (para mostrar en pantalla)
// ================================================================
enum EstadoSeguridad {
  SEC_DESCONOCIDO = 0,
  SEC_SIN_WIFI,
  SEC_CONECTANDO_TLS,
  SEC_TLS_ERROR,
  SEC_AUTH_ERROR,
  SEC_CONECTADO_SEGURO,
  SEC_PUBLICANDO
};

struct InfoSeguridad {
  EstadoSeguridad estado;
  bool           tls_activo;
  bool           auth_ok;
  bool           acl_ok;
  uint32_t       paquetes_enviados;
  uint32_t       intentos_fallidos;
  unsigned long  ultima_conexion_ms;
  String         ultimo_error;
};

// ================================================================
//  OBJETOS GLOBALES
// ================================================================
TFT_eSPI       tft;
WiFiClientSecure wifiClient;
PubSubClient   mqttClient(wifiClient);
Adafruit_AHTX0 aht;

InfoSeguridad  gSec = {SEC_DESCONOCIDO, false, false, false, 0, 0, 0, ""};

// Datos de sensores
float gTemp   = 0.0f;
float gHumRel = 0.0f;
int   gCO2    = 0;
int   gSustrato = 0;

// Timing
unsigned long tLastSensor    = 0;
unsigned long tLastReconexion = 0;
unsigned long tLastPantalla  = 0;

// Vista actual de la pantalla (boton cicla entre vistas)
uint8_t gVistaPantalla = 0;  // 0=seguridad, 1=sensores, 2=red

// ================================================================
//  SETUP
// ================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n=== FUNGIFARM v2.0 MQTT-SEC iniciando ===");

  // Pantalla TFT
  tft.init();
  tft.setRotation(1);
  mostrarPantallaBoot();

  // Boton para cambiar vista
  pinMode(PIN_BTN_0, INPUT_PULLUP);

  // Sensor AHT10
  Wire.begin(PIN_SDA, PIN_SCL);
  aht.begin();

  // WiFi
  conectarWiFi();

  // TLS: cargar certificado CA del broker
  wifiClient.setCACert(CA_CERT);

  // MQTT: configurar broker y callbacks
  mqttClient.setServer(MQTT_BROKER_IP, MQTT_PORT_SECURE);
  mqttClient.setCallback(callbackMQTT);
  mqttClient.setBufferSize(1024);
  mqttClient.setKeepAlive(60);

  // Intentar conexion inicial
  conectarMQTT();

  Serial.println("[OK] Setup completo");
}

// ================================================================
//  LOOP
// ================================================================
void loop() {
  unsigned long now = millis();

  // Boton: cambiar vista de pantalla
  if (digitalRead(PIN_BTN_0) == LOW) {
    gVistaPantalla = (gVistaPantalla + 1) % 3;
    delay(200); // debounce
    actualizarPantalla();
  }

  // Mantener conexion MQTT
  if (!mqttClient.connected()) {
    if (now - tLastReconexion >= INTERVALO_RECONEXION_MS) {
      conectarMQTT();
      tLastReconexion = now;
    }
  } else {
    mqttClient.loop();
  }

  // Publicar sensores periodicamente
  if (now - tLastSensor >= INTERVALO_SENSORES_MS) {
    if (mqttClient.connected()) {
      leerSensores();
      publicarSensores();
      publicarSistema();
    }
    tLastSensor = now;
  }

  // Actualizar pantalla
  if (now - tLastPantalla >= INTERVALO_PANTALLA_MS) {
    actualizarPantalla();
    tLastPantalla = now;
  }
}

// ================================================================
//  WIFI
// ================================================================
void conectarWiFi() {
  gSec.estado = SEC_SIN_WIFI;
  mostrarPantallaEstado("Conectando WiFi...", TFT_YELLOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.printf("[WiFi] Conectando a %s", WIFI_SSID);
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 40) {
    delay(500);
    Serial.print(".");
    intentos++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Conectado. IP: %s\n", WiFi.localIP().toString().c_str());
    mostrarPantallaEstado("WiFi OK", TFT_GREEN);
    delay(500);
  } else {
    Serial.println("\n[WiFi] Sin conexion");
    gSec.ultimo_error = "WiFi: sin conexion";
  }
}

// ================================================================
//  CONEXION MQTT CON TLS Y AUTENTICACION
// ================================================================
void conectarMQTT() {
  if (WiFi.status() != WL_CONNECTED) {
    conectarWiFi();
    return;
  }

  gSec.estado = SEC_CONECTANDO_TLS;
  gSec.tls_activo = false;
  gSec.auth_ok    = false;

  Serial.printf("[MQTT] Conectando a %s:%d (TLS)...\n", MQTT_BROKER_IP, MQTT_PORT_SECURE);
  mostrarPantallaEstado("Negociando TLS...", TFT_CYAN);

  // El handshake TLS ocurre dentro de connect()
  // PubSubClient usa WiFiClientSecure que valida el certificado CA
  bool ok = mqttClient.connect(
    MQTT_CLIENT_ID,   // client ID unico
    MQTT_USER,         // usuario (autenticacion)
    MQTT_PASS          // contrasena (autenticacion)
  );

  if (ok) {
    gSec.estado            = SEC_CONECTADO_SEGURO;
    gSec.tls_activo        = true;
    gSec.auth_ok           = true;
    gSec.acl_ok            = true;
    gSec.ultima_conexion_ms = millis();
    gSec.ultimo_error       = "";

    Serial.println("[MQTT] Conectado con TLS + Autenticacion OK");

    // Suscribirse a comandos de actuadores (ACL permite readwrite)
    mqttClient.subscribe(TOPIC_CMD);
    Serial.printf("[MQTT] Suscrito a: %s\n", TOPIC_CMD);

    // Publicar mensaje de conexion segura
    publicarSistema();
    mostrarPantallaEstado("SEGURO", TFT_GREEN);

  } else {
    gSec.intentos_fallidos++;
    int rc = mqttClient.state();
    gSec.ultimo_error = "MQTT rc=" + String(rc);

    // Diagnosticar el error
    switch (rc) {
      case -2: // MQTT_CONNECT_FAILED (fallo TLS/red)
        gSec.estado = SEC_TLS_ERROR;
        Serial.println("[MQTT] FALLO TLS - certificado invalido o broker no responde");
        break;
      case 4:  // MQTT_CONNECT_BAD_CREDENTIALS
        gSec.estado = SEC_AUTH_ERROR;
        Serial.println("[MQTT] FALLO AUTENTICACION - usuario o contrasena incorrectos");
        break;
      case 5:  // MQTT_CONNECT_UNAUTHORIZED
        gSec.estado = SEC_AUTH_ERROR;
        Serial.println("[MQTT] ACCESO NO AUTORIZADO - ACL rechaza este cliente");
        break;
      default:
        gSec.estado = SEC_TLS_ERROR;
        Serial.printf("[MQTT] Error desconocido rc=%d\n", rc);
    }

    mostrarPantallaEstado("ERROR CONEXION", TFT_RED);
    Serial.printf("[MQTT] Intentos fallidos: %lu\n", gSec.intentos_fallidos);
  }
}

// ================================================================
//  CALLBACK: mensajes MQTT recibidos (comandos de actuadores)
// ================================================================
void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  String topicStr = String(topic);
  String msg = "";
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];

  Serial.printf("[MQTT IN] Topic: %s | Msg: %s\n", topicStr.c_str(), msg.c_str());

  if (topicStr == TOPIC_CMD) {
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, msg) == DeserializationError::Ok) {
      const char* actuador = doc["actuador"];
      bool        estado   = doc["estado"];
      Serial.printf("[CMD] %s -> %s\n", actuador, estado ? "ON" : "OFF");
      // Aqui se aplicaria el comando al actuador fisico
    }
  }
}

// ================================================================
//  SENSORES
// ================================================================
void leerSensores() {
  sensors_event_t hum_ev, temp_ev;
  if (aht.getEvent(&hum_ev, &temp_ev)) {
    gTemp   = temp_ev.temperature;
    gHumRel = hum_ev.relative_humidity;
  }

  int rawCO2 = analogRead(PIN_MQ135);
  gCO2 = (int)constrain(map(rawCO2, 300, 3800, 400, 5000), 400, 9999);

  int rawSust = analogRead(PIN_FC28);
  gSustrato = (int)constrain(map(rawSust, 4095, 1500, 0, 100), 0, 100);
}

// ================================================================
//  PUBLICAR DATOS MQTT (cifrados via TLS)
// ================================================================
void publicarSensores() {
  StaticJsonDocument<256> doc;
  doc["temperatura_c"]        = gTemp;
  doc["humedad_relativa_pct"] = gHumRel;
  doc["co2_ppm"]              = gCO2;
  doc["humedad_sustrato_pct"] = gSustrato;
  doc["timestamp"]            = millis();

  char buf[256];
  serializeJson(doc, buf);

  // QoS 1 = confirmacion de entrega, retain = false
  bool ok = mqttClient.publish(TOPIC_SENSORES, buf, false);

  if (ok) {
    gSec.estado = SEC_PUBLICANDO;
    gSec.paquetes_enviados++;
    Serial.printf("[MQTT] Sensores publicados (paquete #%lu)\n", gSec.paquetes_enviados);
    Serial.printf("       Payload cifrado en transito (TLS): %s\n", buf);
  } else {
    Serial.println("[MQTT] Error publicando sensores");
    gSec.ultimo_error = "Pub fallida";
  }
}

void publicarSistema() {
  StaticJsonDocument<256> doc;
  doc["online"]         = true;
  doc["ip"]             = WiFi.localIP().toString();
  doc["rssi"]           = WiFi.RSSI();
  doc["tls_activo"]     = gSec.tls_activo;
  doc["auth_ok"]        = gSec.auth_ok;
  doc["pkts_enviados"]  = gSec.paquetes_enviados;
  doc["version"]        = "2.0";

  char buf[256];
  serializeJson(doc, buf);
  mqttClient.publish(TOPIC_SISTEMA, buf, true); // retain=true: ultimo estado
}

// ================================================================
//  PANTALLA TFT - TTGO T-Display 1.14"  (135x240 px)
// ================================================================

void mostrarPantallaBoot() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN);
  tft.setTextSize(2);
  tft.setCursor(10, 20);
  tft.println("FUNGIFARM");
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(10, 50);
  tft.println("v2.0 - MQTT Seguro");
  tft.setCursor(10, 65);
  tft.println("Iniciando...");
  delay(1500);
}

void mostrarPantallaEstado(const char* msg, uint16_t color) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(color);
  tft.setTextSize(2);
  tft.setCursor(10, 55);
  tft.println(msg);
}

void actualizarPantalla() {
  switch (gVistaPantalla) {
    case 0: mostrarPantallaSeguridad(); break;
    case 1: mostrarPantallaSensores();  break;
    case 2: mostrarPantallaRed();       break;
  }
}

// --- Vista 0: Estado de Seguridad ---
void mostrarPantallaSeguridad() {
  tft.fillScreen(TFT_BLACK);

  // Cabecera
  tft.fillRect(0, 0, 240, 22, TFT_NAVY);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(1);
  tft.setCursor(5, 7);
  tft.print("[ SEGURIDAD MQTT ]");

  // Indicador de estado global
  uint16_t colorEstado;
  const char* textoEstado;
  switch (gSec.estado) {
    case SEC_CONECTADO_SEGURO:
    case SEC_PUBLICANDO:
      colorEstado = TFT_GREEN;
      textoEstado = "SEGURO";
      break;
    case SEC_CONECTANDO_TLS:
      colorEstado = TFT_YELLOW;
      textoEstado = "CONECTANDO";
      break;
    case SEC_TLS_ERROR:
      colorEstado = TFT_RED;
      textoEstado = "ERROR TLS";
      break;
    case SEC_AUTH_ERROR:
      colorEstado = TFT_ORANGE;
      textoEstado = "AUTH FALLO";
      break;
    default:
      colorEstado = TFT_DARKGREY;
      textoEstado = "OFFLINE";
  }

  tft.fillCircle(220, 11, 8, colorEstado);
  tft.setTextColor(colorEstado);
  tft.setTextSize(2);
  tft.setCursor(5, 28);
  tft.print(textoEstado);

  // Linea separadora
  tft.drawFastHLine(0, 48, 240, TFT_DARKGREY);

  // Indicadores de seguridad
  tft.setTextSize(1);
  int y = 55;
  int lineH = 18;

  // TLS
  dibujarIndicador(5, y, "TLS/MQTTS",
    gSec.tls_activo ? "[ACTIVO]" : "[OFF]",
    gSec.tls_activo ? TFT_GREEN : TFT_RED);
  y += lineH;

  // Autenticacion
  dibujarIndicador(5, y, "AUTH",
    gSec.auth_ok ? "[OK]" : "[FALLO]",
    gSec.auth_ok ? TFT_GREEN : TFT_RED);
  y += lineH;

  // ACL
  dibujarIndicador(5, y, "ACL",
    gSec.acl_ok ? "[ACTIVO]" : "[---]",
    gSec.acl_ok ? TFT_GREEN : TFT_DARKGREY);
  y += lineH;

  // Puerto
  dibujarIndicador(5, y, "Puerto", "8883 (MQTTS)", TFT_CYAN);
  y += lineH;

  // Linea separadora
  tft.drawFastHLine(0, y + 2, 240, TFT_DARKGREY);
  y += 8;

  // Estadisticas
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(5, y);
  tft.printf("Pkts OK: %lu", gSec.paquetes_enviados);
  y += 14;
  tft.setCursor(5, y);
  tft.printf("Intentos fallidos: %lu", gSec.intentos_fallidos);
  y += 14;

  // Error reciente
  if (gSec.ultimo_error.length() > 0) {
    tft.setTextColor(TFT_RED);
    tft.setCursor(5, y);
    tft.print("!" + gSec.ultimo_error);
  }

  // Pie: instruccion boton
  tft.setTextColor(TFT_DARKGREY);
  tft.setCursor(5, 125);
  tft.print("BTN0: cambiar vista");
}

// --- Vista 1: Sensores ---
void mostrarPantallaSensores() {
  tft.fillScreen(TFT_BLACK);

  tft.fillRect(0, 0, 240, 22, TFT_DARKGREEN);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(1);
  tft.setCursor(5, 7);
  tft.print("[ SENSORES - MQTT CIFRADO ]");

  int y = 30;
  tft.setTextSize(1);

  dibujarSensor(5, y, "Temp",    String(gTemp, 1) + " C",    TFT_YELLOW);  y += 20;
  dibujarSensor(5, y, "Humedad", String(gHumRel, 1) + " %",  TFT_CYAN);   y += 20;
  dibujarSensor(5, y, "CO2",     String(gCO2) + " ppm",       TFT_ORANGE); y += 20;
  dibujarSensor(5, y, "Sustrato",String(gSustrato) + " %",   TFT_GREEN);  y += 20;

  tft.drawFastHLine(0, y + 4, 240, TFT_DARKGREY);
  y += 10;
  tft.setTextColor(TFT_DARKGREY);
  tft.setCursor(5, y);
  tft.print("Topic: " TOPIC_SENSORES);
  y += 12;
  tft.setTextColor(gSec.tls_activo ? TFT_GREEN : TFT_RED);
  tft.setCursor(5, y);
  tft.print(gSec.tls_activo ? "Datos cifrados TLS" : "SIN CIFRADO");
}

// --- Vista 2: Red ---
void mostrarPantallaRed() {
  tft.fillScreen(TFT_BLACK);

  tft.fillRect(0, 0, 240, 22, TFT_MAROON);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(1);
  tft.setCursor(5, 7);
  tft.print("[ CONFIGURACION RED ]");

  int y = 30;
  tft.setTextSize(1);

  dibujarIndicador(5, y, "WiFi SSID", WIFI_SSID, TFT_WHITE); y += 16;
  dibujarIndicador(5, y, "IP Local", WiFi.localIP().toString().c_str(), TFT_CYAN); y += 16;
  dibujarIndicador(5, y, "RSSI", String(WiFi.RSSI()) + " dBm", TFT_YELLOW); y += 16;
  dibujarIndicador(5, y, "Broker IP", MQTT_BROKER_IP, TFT_WHITE); y += 16;
  dibujarIndicador(5, y, "Puerto", "8883 (MQTTS)", TFT_GREEN); y += 16;
  dibujarIndicador(5, y, "Usuario", MQTT_USER, TFT_CYAN); y += 16;
  dibujarIndicador(5, y, "Client ID", MQTT_CLIENT_ID, TFT_WHITE); y += 16;
}

// --- Helpers de dibujo ---
void dibujarIndicador(int x, int y, const char* label, const char* valor, uint16_t colorValor) {
  tft.setTextColor(TFT_DARKGREY);
  tft.setCursor(x, y);
  tft.print(label);
  tft.print(": ");
  tft.setTextColor(colorValor);
  tft.print(valor);
}

void dibujarIndicador(int x, int y, const char* label, String valor, uint16_t colorValor) {
  dibujarIndicador(x, y, label, valor.c_str(), colorValor);
}

void dibujarSensor(int x, int y, const char* nombre, String valor, uint16_t color) {
  tft.setTextColor(TFT_DARKGREY);
  tft.setCursor(x, y);
  tft.printf("%-8s", nombre);
  tft.setTextColor(color);
  tft.setTextSize(2);
  tft.print(valor);
  tft.setTextSize(1);
}
