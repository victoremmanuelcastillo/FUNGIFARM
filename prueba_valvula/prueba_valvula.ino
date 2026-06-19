// ============================================================
//  PRUEBA VALVULA SOLENOIDE con Rele KY-019 - Terminal NC
//  Pin de control: GPIO25
//
//  Logica NC (Normally Closed):
//    LOW  = rele desactivado = valvula ABIERTA  (agua fluye)
//    HIGH = rele activado    = valvula CERRADA  (agua cortada)
//
//  Ciclo: ABIERTA 3s -> CERRADA 3s (repite indefinidamente)
// ============================================================

#define PIN_RELE  21   // GPIO21 -> IN del modulo rele KY-019 (solo prueba, no usar con AHT10)

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELE, OUTPUT);
  digitalWrite(PIN_RELE, LOW);   // Arrancar con valvula ABIERTA
  Serial.println("=== PRUEBA VALVULA SOLENOIDE (NC) ===");
  Serial.println("LOW  = rele OFF = valvula ABIERTA");
  Serial.println("HIGH = rele ON  = valvula CERRADA");
  Serial.println("Ciclo: ABIERTA 3s -> CERRADA 3s");
}

void loop() {
  // Valvula ABIERTA: rele desactivado
  digitalWrite(PIN_RELE, LOW);
  Serial.println("[VALVULA] ABIERTA - agua fluyendo");
  delay(3000);

  // Valvula CERRADA: rele activado
  digitalWrite(PIN_RELE, HIGH);
  Serial.println("[VALVULA] CERRADA - agua cortada (escucha el clic)");
  delay(3000);
}
