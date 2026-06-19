#include <ESP32MQTTClient.h>

#include <ESP32MQTTClient.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <Adafruit_Sensor.h>

#define PIR_PIN 2
#define SOUND_PIN A0
#define DHTPIN 4
#define DHTTYPE DHT11

const char* ssid = "MOTOROLA-E822C";
const char* password = "e512b14f828899fa82ad";
const char* mqtt_server = "192.168.1.100";

WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  dht.begin();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  client.setServer(mqtt_server, 1883);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  // Lectura de sensores
  int movimiento = digitalRead(PIR_PIN);
  int sonido = analogRead(SOUND_PIN);
  float temp = dht.readTemperature();

  // Publicar en MQTT
  if (movimiento == HIGH) {
    client.publish("estres/movimiento", "Detectado");
  }
  client.publish("estres/sonido", String(sonido).c_str());
  client.publish("estres/temperatura", String(temp).c_str());

  delay(2000);
}

void reconnect() {
  while (!client.connected()) {
    if (client.connect("ArduinoEstres")) {
      Serial.println("Conectado al broker MQTT");
    } else {
      delay(5000);
    }
  }
}


