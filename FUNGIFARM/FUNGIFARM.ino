// =============================================================
//  FUNGIFARM v1.0.0
//  Sistema automatizado de cultivo de hongos Seta Rey
//  ESP32 + Firebase Realtime Database
// =============================================================

#include "credentials.h"

#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <ESP32Servo.h>

// =============================================================
//  PINES  — ajusta según tu cableado
// =============================================================
// I2C (AHT10)
#define PIN_SDA  21
#define PIN_SCL  22

// Sensores analógicos (GPIO 34/35 son solo entrada en ESP32)
#define PIN_MQ135  34   // MQ-135  → CO2 (ppm)
#define PIN_FC28   35   // FC-28   → humedad sustrato (%)

// HC-SR04 + Servo SG90
#define PIN_TRIG   26
#define PIN_ECHO   27
#define PIN_SERVO  13

// Relés  (KY-019: HIGH = relé activado = carga encendida)
// ⚠️ Si tu relé es activo-bajo (LOW = ON), invierte la lógica
//    en setActuator() al final del archivo.
#define PIN_RESISTENCIA  25   // Resistencia calentadora de inmersión
#define PIN_VALVULA      33   // Válvula solenoide + aspersor
#define PIN_FAN_EXT      32   // Ventilador extracción (reduce CO2)
#define PIN_FAN_CIR      14   // Ventilador circulación interna

// LED integrado (prueba de control remoto)
#define PIN_LED          2    // LED azul integrado del ESP32
#define LED_ACTIVE_LOW   true // En esta placa LOW = encendido, HIGH = apagado

// Servo: ángulos para cada posición del HC-SR04
#define SERVO_POS_HONGO  90   // Apunta arriba  → mide crecimiento hongo
#define SERVO_POS_AGUA    0   // Apunta abajo   → mide nivel de agua
#define SERVO_SETTLE_MS  600  // ms para que el servo llegue a la posición

// =============================================================
//  CONSTANTES
// =============================================================
#define FW_VERSION      "1.0.0"
#define DB_PREFIX       "fungifarm"

// Intervalo de guardado de historial (independiente del ciclo de sensores)
#define HIST_INTERVAL_MS  300000UL   // 5 minutos

// Intervalo de lectura de config desde Firebase
#define CONFIG_INTERVAL_MS  60000UL  // 1 minuto

// Intervalo de lectura de comandos manuales de actuadores
#define ACT_READ_INTERVAL_MS  1000UL // 1 segundo (respaldo del stream)

// =============================================================
//  OBJETOS FIREBASE
// =============================================================
FirebaseData    fbdo;
FirebaseData    fbStream;   // stream dedicado para actuadores
FirebaseAuth    auth;
FirebaseConfig  fbConfig;

// =============================================================
//  OBJETOS HARDWARE
// =============================================================
Adafruit_AHTX0  aht;
Servo           sensorServo;

// =============================================================
//  VARIABLES GLOBALES — lecturas de sensores
// =============================================================
float gTemp     = 0.0f;
float gHumRel   = 0.0f;
int   gCO2      = 0;
int   gSustrato = 0;    // % humedad sustrato
float gHongoCm  = 0.0f;
float gAguaCm   = 0.0f;

// =============================================================
//  VARIABLES GLOBALES — configuración leída de Firebase
// =============================================================
String gFase          = "fructificacion";
int    gIntervaloS    = 30;
float  gAlertaAguaCm  = 5.0f;
float  gTempMin       = 16.0f;
float  gTempMax       = 18.0f;
int    gHumMin        = 80;
int    gHumMax        = 90;
int    gCO2Max        = 1500;
bool   gVentilacion   = true;

// =============================================================
//  VARIABLES GLOBALES — estado de actuadores
// =============================================================
bool   gResistenciaOn = false;
bool   gValvulaOn     = false;
bool   gFanExtOn      = false;
bool   gFanCirOn      = false;

String gModoResistencia = "auto";
String gModoValvula     = "auto";
String gModoFanExt      = "auto";
String gModoFanCir      = "auto";

bool   gLedOn           = true;  // forzar cambio al iniciar (se corrige en primer stream)
String gModoLed         = "manual";

// =============================================================
//  TIMING
// =============================================================
unsigned long tLastSensor  = 0;
unsigned long tLastConfig  = 0;
unsigned long tLastHist    = 0;
unsigned long tLastActRead = 0;

// =============================================================
//  PROTOTIPOS
// =============================================================
void  connectWiFi();
void  initFirebase();
void  initStream();
void  streamCallback(FirebaseStream data);
void  streamTimeoutCallback(bool timeout);
void  readSensors();
float measureDistanceCm(int servoAngle);
void  controlLogic();
void  setActuator(int pin, bool &state, bool on, const char *name);
void  writeFirebaseSensores();
void  writeFirebaseSistema();
void  writeFirebaseAlertas();
void  writeFirebaseActuadores();
void  pushHistorial();
void  readFirebaseConfig();
void  readFirebaseActuadores();

// =============================================================
//  SETUP
// =============================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n=== FUNGIFARM v" FW_VERSION " iniciando ===");

  // --- Pines de actuadores: todo apagado al inicio ---
  pinMode(PIN_RESISTENCIA, OUTPUT);
  pinMode(PIN_VALVULA,     OUTPUT);
  pinMode(PIN_FAN_EXT,     OUTPUT);
  pinMode(PIN_FAN_CIR,     OUTPUT);
  pinMode(PIN_LED,         OUTPUT);
  digitalWrite(PIN_RESISTENCIA, LOW);
  digitalWrite(PIN_VALVULA,     LOW);
  digitalWrite(PIN_FAN_EXT,     LOW);
  digitalWrite(PIN_FAN_CIR,     LOW);
  digitalWrite(PIN_LED,         LOW);  // LED apagado al inicio

  // --- HC-SR04 ---
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  // --- Servo: ir a posición hongo al arrancar ---
  sensorServo.attach(PIN_SERVO);
  sensorServo.write(SERVO_POS_HONGO);
  delay(SERVO_SETTLE_MS);

  // --- I2C + AHT10 ---
  Wire.begin(PIN_SDA, PIN_SCL);
  if (!aht.begin()) {
    Serial.println("[ERROR] AHT10 no encontrado — verifica el cableado I2C");
  } else {
    Serial.println("[OK] AHT10 listo");
  }

  // --- WiFi + Firebase ---
  connectWiFi();
  initFirebase();

  // --- Leer configuración inicial desde Firebase ---
  readFirebaseConfig();

  // --- Iniciar stream en tiempo real para actuadores ---
  initStream();

  // --- Publicar estado online ---
  writeFirebaseSistema();

  Serial.println("[OK] Setup completo\n");
}

// =============================================================
//  LOOP
// =============================================================
void loop() {
  unsigned long now = millis();

  // Reconexión WiFi si se cae
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Desconectado — reconectando...");
    connectWiFi();
  }

  // Leer config de Firebase cada minuto
  if (now - tLastConfig >= CONFIG_INTERVAL_MS) {
    readFirebaseConfig();
    tLastConfig = now;
  }

  // Leer comandos manuales de actuadores cada 5 s
  if (now - tLastActRead >= ACT_READ_INTERVAL_MS) {
    readFirebaseActuadores();
    tLastActRead = now;
  }

  // Ciclo principal: sensores → control → publicar
  unsigned long intervaloMs = (unsigned long)gIntervaloS * 1000UL;
  if (now - tLastSensor >= intervaloMs) {
    readSensors();
    controlLogic();
    writeFirebaseSensores();
    writeFirebaseActuadores();
    writeFirebaseAlertas();
    writeFirebaseSistema();
    tLastSensor = now;
  }

  // Historial periódico (cada 5 min)
  if (now - tLastHist >= HIST_INTERVAL_MS) {
    pushHistorial();
    tLastHist = now;
  }
}

// =============================================================
//  WIFI
// =============================================================
void connectWiFi() {
  Serial.printf("[WiFi] Conectando a %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 40) {
    delay(500);
    Serial.print(".");
    intentos++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Conectado  IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n[WiFi] Sin conexión — continuando en modo offline");
  }
}

// =============================================================
//  FIREBASE INIT
// =============================================================
void initFirebase() {
  fbConfig.api_key      = FIREBASE_API_KEY;
  fbConfig.database_url = FIREBASE_HOST;

  auth.user.email    = FIREBASE_USER_EMAIL;
  auth.user.password = FIREBASE_USER_PASSWORD;

  fbConfig.token_status_callback = tokenStatusCallback; // de TokenHelper.h

  Firebase.begin(&fbConfig, &auth);
  Firebase.reconnectNetwork(true);
  fbdo.setResponseSize(4096);

  Serial.print("[Firebase] Autenticando");
  unsigned long t0 = millis();
  while (!Firebase.ready() && millis() - t0 < 15000) {
    delay(400);
    Serial.print(".");
  }
  if (Firebase.ready()) {
    Serial.println("\n[Firebase] Listo");
  } else {
    Serial.println("\n[Firebase] Timeout — se reintentará en el loop");
  }
}

// =============================================================
//  LECTURA DE SENSORES
// =============================================================
void readSensors() {
  // --- AHT10: temperatura y humedad relativa ---
  sensors_event_t hum_ev, temp_ev;
  if (aht.getEvent(&hum_ev, &temp_ev)) {
    gTemp   = temp_ev.temperature;
    gHumRel = hum_ev.relative_humidity;
  } else {
    Serial.println("[WARN] AHT10 falló la lectura");
  }

  // --- MQ-135: CO2 (ppm) ---
  // Mapeo lineal aproximado; calibra los extremos según tu sensor.
  // Raw ~300  ≈ 400 ppm (aire limpio al exterior)
  // Raw ~3800 ≈ 5000 ppm (ambiente muy cargado)
  int rawCO2 = analogRead(PIN_MQ135);
  gCO2 = (int)map(rawCO2, 300, 3800, 400, 5000);
  gCO2 = constrain(gCO2, 400, 9999);

  // --- FC-28: humedad de sustrato (%) ---
  // FC-28: valor analógico alto = seco, valor bajo = húmedo.
  // Calibra los límites sumergiendo el sensor en agua seca/mojada.
  int rawFC28 = analogRead(PIN_FC28);
  gSustrato = (int)map(rawFC28, 3200, 1200, 0, 100);
  gSustrato = constrain(gSustrato, 0, 100);

  // --- HC-SR04 + Servo: dos medidas ---
  gHongoCm = measureDistanceCm(SERVO_POS_HONGO); // crecimiento hongo
  delay(200);
  gAguaCm  = measureDistanceCm(SERVO_POS_AGUA);  // nivel de agua

  Serial.printf(
    "[Sensores] T:%.1f°C  H:%.1f%%  CO2:%dppm  Sust:%d%%  Hongo:%.1fcm  Agua:%.1fcm\n",
    gTemp, gHumRel, gCO2, gSustrato, gHongoCm, gAguaCm
  );
}

// --- Mueve el servo y mide distancia con HC-SR04 ---
float measureDistanceCm(int servoAngle) {
  sensorServo.write(servoAngle);
  delay(SERVO_SETTLE_MS);

  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long dur = pulseIn(PIN_ECHO, HIGH, 30000); // timeout 30 ms ≈ 5 m
  if (dur == 0) return -1.0f; // sin eco = fuera de rango
  return (dur * 0.0343f) / 2.0f;
}

// =============================================================
//  LÓGICA DE CONTROL AUTOMÁTICO
// =============================================================
void controlLogic() {
  // Resistencia calentadora — activa si temperatura baja del mínimo
  if (gModoResistencia == "auto") {
    setActuator(PIN_RESISTENCIA, gResistenciaOn, gTemp < gTempMin, "resistencia");
  }

  // Válvula solenoide — activa si humedad baja del mínimo
  if (gModoValvula == "auto") {
    setActuator(PIN_VALVULA, gValvulaOn, gHumRel < gHumMin, "valvula");
  }

  // Ventilador extracción — activo si CO2 excede el límite o la fase requiere ventilación
  if (gModoFanExt == "auto") {
    bool encender = (gCO2 > gCO2Max) || gVentilacion;
    setActuator(PIN_FAN_EXT, gFanExtOn, encender, "fan_ext");
  }

  // Ventilador circulación — acompaña al de extracción
  if (gModoFanCir == "auto") {
    setActuator(PIN_FAN_CIR, gFanCirOn, gFanExtOn, "fan_cir");
  }
}

// --- Activa/desactiva un actuador y actualiza su variable de estado ---
void setActuator(int pin, bool &state, bool on, const char *name) {
  if (state == on) return; // sin cambio
  digitalWrite(pin, on ? HIGH : LOW);
  state = on;
  Serial.printf("[ACT] %-20s → %s\n", name, on ? "ON" : "OFF");
}

// =============================================================
//  FIREBASE — ESCRITURAS
// =============================================================

// Timestamp en milisegundos (compatible con JS / Android)
static double nowMs() {
  return (double)Firebase.getCurrentTime() * 1000.0;
}

void writeFirebaseSensores() {
  if (!Firebase.ready()) return;
  FirebaseJson j;
  j.set("temperatura_c",        gTemp);
  j.set("humedad_relativa_pct", gHumRel);
  j.set("co2_ppm",              gCO2);
  j.set("humedad_sustrato_pct", gSustrato);
  j.set("crecimiento_hongo_cm", gHongoCm);
  j.set("nivel_agua_cm",        gAguaCm);
  j.set("timestamp",            nowMs());

  if (!Firebase.RTDB.updateNode(&fbdo, DB_PREFIX "/sensores", &j))
    Serial.printf("[FB] Error sensores: %s\n", fbdo.errorReason().c_str());
}

void writeFirebaseSistema() {
  if (!Firebase.ready()) return;
  FirebaseJson j;
  j.set("online",          true);
  j.set("wifi_rssi",       (int)WiFi.RSSI());
  j.set("ip_local",        WiFi.localIP().toString());
  j.set("ultima_conexion", nowMs());
  j.set("version_fw",      FW_VERSION);

  if (!Firebase.RTDB.updateNode(&fbdo, DB_PREFIX "/sistema", &j))
    Serial.printf("[FB] Error sistema: %s\n", fbdo.errorReason().c_str());
}

void writeFirebaseAlertas() {
  if (!Firebase.ready()) return;
  FirebaseJson j;
  j.set("temperatura_alta", gTemp   > gTempMax);
  j.set("temperatura_baja", gTemp   < gTempMin);
  j.set("humedad_baja",     gHumRel < (float)gHumMin);
  j.set("co2_alto",         gCO2    > gCO2Max);
  j.set("agua_baja",        gAguaCm >= 0.0f && gAguaCm < gAlertaAguaCm);
  j.set("sustrato_seco",    gSustrato < 30);

  if (!Firebase.RTDB.updateNode(&fbdo, DB_PREFIX "/alertas", &j))
    Serial.printf("[FB] Error alertas: %s\n", fbdo.errorReason().c_str());
}

void writeFirebaseActuadores() {
  if (!Firebase.ready()) return;
  FirebaseJson j;
  j.set("resistencia_calentadora/encendido", gResistenciaOn);
  j.set("resistencia_calentadora/modo",      gModoResistencia);
  j.set("valvula_solenoide/encendido",       gValvulaOn);
  j.set("valvula_solenoide/modo",            gModoValvula);
  j.set("ventilador_extraccion/encendido",   gFanExtOn);
  j.set("ventilador_extraccion/modo",        gModoFanExt);
  j.set("ventilador_circulacion/encendido",  gFanCirOn);
  j.set("ventilador_circulacion/modo",       gModoFanCir);
  j.set("led_integrado/encendido",           gLedOn);
  j.set("led_integrado/modo",                gModoLed);

  if (!Firebase.RTDB.updateNode(&fbdo, DB_PREFIX "/actuadores", &j))
    Serial.printf("[FB] Error actuadores: %s\n", fbdo.errorReason().c_str());
}

void pushHistorial() {
  if (!Firebase.ready()) return;
  FirebaseJson j;
  j.set("ts",       nowMs());
  j.set("temp",     gTemp);
  j.set("hum",      gHumRel);
  j.set("co2",      gCO2);
  j.set("sust",     gSustrato);
  j.set("hongo_cm", gHongoCm);
  j.set("agua_cm",  gAguaCm);

  if (!Firebase.RTDB.push(&fbdo, DB_PREFIX "/historial", &j))
    Serial.printf("[FB] Error historial: %s\n", fbdo.errorReason().c_str());
  else
    Serial.println("[FB] Historial guardado");
}

// =============================================================
//  FIREBASE — LECTURAS
// =============================================================

void readFirebaseConfig() {
  if (!Firebase.ready()) return;

  FirebaseJson      json;
  FirebaseJsonData  result;

  if (!Firebase.RTDB.getJSON(&fbdo, DB_PREFIX "/config", &json)) {
    Serial.printf("[FB] Error leyendo config: %s\n", fbdo.errorReason().c_str());
    return;
  }

  if (json.get(result, "fase_actual")        && result.success) gFase        = result.to<String>();
  if (json.get(result, "intervalo_lectura_s")&& result.success) gIntervaloS  = result.to<int>();
  if (json.get(result, "alerta_agua_cm")     && result.success) gAlertaAguaCm= result.to<float>();

  // Umbrales de la fase activa
  String base = "umbrales/" + gFase + "/";
  if (json.get(result, base + "temp_min_c")  && result.success) gTempMin    = result.to<float>();
  if (json.get(result, base + "temp_max_c")  && result.success) gTempMax    = result.to<float>();
  if (json.get(result, base + "humedad_min") && result.success) gHumMin     = result.to<int>();
  if (json.get(result, base + "humedad_max") && result.success) gHumMax     = result.to<int>();
  if (json.get(result, base + "co2_max_ppm") && result.success) gCO2Max     = result.to<int>();
  if (json.get(result, base + "ventilacion") && result.success) gVentilacion= result.to<bool>();

  Serial.printf("[Config] Fase:%s  T:%.0f–%.0f°C  H:%d–%d%%  CO2_max:%dppm  Vent:%s\n",
    gFase.c_str(), gTempMin, gTempMax, gHumMin, gHumMax, gCO2Max,
    gVentilacion ? "si" : "no");
}

void readFirebaseActuadores() {
  if (!Firebase.ready()) return;

  FirebaseJson     json;
  FirebaseJsonData result;

  if (!Firebase.RTDB.getJSON(&fbdo, DB_PREFIX "/actuadores", &json)) return;

  // Helper lambda: lee modo y, si es manual, aplica el estado encendido
  auto syncActuador = [&](const char *path, String &modo, bool &estado, int pin) {
    FirebaseJsonData r;
    if (json.get(r, String(path) + "/modo") && r.success)
      modo = r.to<String>();
    if (modo == "manual") {
      if (json.get(r, String(path) + "/encendido") && r.success)
        setActuator(pin, estado, r.to<bool>(), path);
    }
  };

  syncActuador("resistencia_calentadora", gModoResistencia, gResistenciaOn, PIN_RESISTENCIA);
  syncActuador("valvula_solenoide",       gModoValvula,     gValvulaOn,     PIN_VALVULA);
  syncActuador("ventilador_extraccion",   gModoFanExt,      gFanExtOn,      PIN_FAN_EXT);
  syncActuador("ventilador_circulacion",  gModoFanCir,      gFanCirOn,      PIN_FAN_CIR);
  syncActuador("led_integrado",           gModoLed,         gLedOn,         PIN_LED);
}

// =============================================================
//  STREAM EN TIEMPO REAL — actuadores
// =============================================================
void streamCallback(FirebaseStream data) {
  String path = data.dataPath();
  Serial.printf("[Stream] path=%s tipo=%s\n", path.c_str(), data.dataType().c_str());

  // Helper: aplica cambio según el campo recibido
  auto apply = [&](const char *key, String &modo, bool &estado, int pin) {
    if (path == String("/") + key + "/encendido" && modo == "manual") {
      setActuator(pin, estado, data.boolData(), key);
    } else if (path == String("/") + key + "/modo") {
      modo = data.stringData();
    } else if (path == "/" || path == String("/") + key) {
      // Nodo completo recibido como JSON
      FirebaseJson &j = data.jsonObject();
      FirebaseJsonData r;
      if (j.get(r, String(key) + "/modo") && r.success)  modo = r.to<String>();
      if (modo == "manual") {
        if (j.get(r, String(key) + "/encendido") && r.success)
          setActuator(pin, estado, r.to<bool>(), key);
      }
    }
  };

  apply("led_integrado",           gModoLed,         gLedOn,         PIN_LED);
  apply("resistencia_calentadora", gModoResistencia, gResistenciaOn, PIN_RESISTENCIA);
  apply("valvula_solenoide",       gModoValvula,     gValvulaOn,     PIN_VALVULA);
  apply("ventilador_extraccion",   gModoFanExt,      gFanExtOn,      PIN_FAN_EXT);
  apply("ventilador_circulacion",  gModoFanCir,      gFanCirOn,      PIN_FAN_CIR);
}

void streamTimeoutCallback(bool timeout) {
  if (timeout) Serial.println("[Stream] Timeout — reconectando...");
}

void initStream() {
  if (!Firebase.ready()) return;
  Firebase.RTDB.setStreamCallback(&fbStream, streamCallback, streamTimeoutCallback);
  if (!Firebase.RTDB.beginStream(&fbStream, DB_PREFIX "/actuadores"))
    Serial.printf("[Stream] Error: %s\n", fbStream.errorReason().c_str());
  else
    Serial.println("[Stream] Escuchando actuadores en tiempo real");
}
