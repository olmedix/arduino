#include <AltSoftSerial.h>

AltSoftSerial esp;  // RX=8, TX=9

// ===== WiFi =====
const char* WIFI_SSID = "MIWIFI_QDGY_2G";
const char* WIFI_PASS = "xGST6s7C";

// ===== Server destino (tu PC con Node) =====
const char* SERVER_HOST = "192.168.1.147";
const int SERVER_PORT = 4000;

// ===== Envío =====
const unsigned long SEND_INTERVAL_MS = 20;  // 20 ms -> ~50 Hz (ajusta aquí)
unsigned long lastSendAt = 0;

// ===== HC-SR04 =====
const int trigPin = 5;
const int echoPin = 4;
float distEMA = NAN;
const float DIST_ALPHA = 0.3f;


void flushIn(unsigned long ms = 200) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    while (esp.available()) {
      (void)esp.read();
      t0 = millis();
    }
  }
}

// Envia comando AT y lo mostramos por Serial.
void sendATraw(const String& cmd, unsigned long wait = 300) {
  esp.println(cmd);
  unsigned long t0 = millis();
  while (millis() - t0 < wait) {
    while (esp.available()) Serial.write(esp.read());
  }
}

// Espera hasta que el ESP envíe un '>'. Devuelve true si lo encuentra.
bool waitForChar(char target, unsigned long timeoutMs) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeoutMs) {
    while (esp.available()) {
      char c = esp.read();
      Serial.write(c);
      if (c == target) return true;
    }
  }
  return false;
}

// Lee lo que responde ESP buscando "SEND OK"
bool waitForSendOK(unsigned long timeout = 1000) {
  const char* needle = "SEND OK";
  size_t i = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    while (esp.available()) {
      char c = esp.read();
      Serial.write(c);
      i = (c == needle[i]) ? i + 1 : (c == needle[0] ? 1 : 0);
      if (!needle[i]) return true;
    }
  }
  return false;
}

// ---------------- Medición HC-SR04 ----------------
float measureDistanceCm() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  for (int k = 0; k < 3; ++k) {
    unsigned long dur = pulseIn(echoPin, HIGH, 30000UL);
    if (dur) return (dur * 0.034f) / 2.0f;
  }
  return NAN;
}

// ---------------- Gestión de conexión TCP persistente ----------------
bool tcpConnected = false;
unsigned long lastTcpCheck = 0;

// Envia petición a la IP/PORT
bool tcpStart() {
  flushIn(50);
  // CIPMUX=0
  String cmd = String("AT+CIPSTART=\"TCP\",\"") + SERVER_HOST + "\"," + SERVER_PORT;
  esp.println(cmd);
  unsigned long t0 = millis();
  while (millis() - t0 < 3000) {
    if (esp.available()) {
      String line = esp.readStringUntil('\n');
      line.trim();
      Serial.println(line);
      if (line.indexOf("CONNECT") >= 0 || line.indexOf("ALREADY CONNECTED") >= 0) {
        tcpConnected = true;
        return true;
      }
      if (line.indexOf("ERROR") >= 0 || line.indexOf("FAIL") >= 0) {
        break;
      }
    }
  }
  tcpConnected = false;
  return false;
}

void tcpClose() {
  esp.println("AT+CIPCLOSE");
  flushIn(100);
  tcpConnected = false;
}

// Enviar JSON (ya con '\n' al final)
bool tcpSendJsonLine(const String& line) {
  if (!tcpConnected) {
    if (!tcpStart()) return false;
    delay(20);
  }

  // calcular longitud exacta en bytes
  int len = line.length();
  esp.println(String("AT+CIPSEND=") + len);
  // esperar prompt '>' (rápido)
  if (!waitForChar('>', 1200)) {
    // intentar cerrar y marcar desconectado
    tcpClose();
    return false;
  }

  // enviar payload (no println -> no añadir CR/LF extra)
  esp.print(line);
  // opcional: esperar SEND OK breve
  bool ok = waitForSendOK(800);
  if (!ok) {
    // si falla, marca desconectado para reintentar
    tcpClose();
  }
  return ok;
}

// ---------------- Setup y loop ----------------
void setup() {
  Serial.begin(115200);
  esp.begin(57600);
  delay(800);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // Config WiFi
  sendATraw(F("AT"), 200);
  sendATraw(F("AT+CWMODE=1"), 200);
  sendATraw(String(F("AT+CWJAP=\"")) + WIFI_SSID + F("\",\"") + WIFI_PASS + F("\""), 8000);

  // Petición de single connection
  sendATraw(F("ATE0"), 200);         // sin eco
  sendATraw(F("AT+CIPMUX=0"), 200);  // SINGLE 

  // Abrir la conexion
  tcpStart();
}

void loop() {
  // lee cualquier output del ESP (debug)
  while (esp.available()) {
    char c = esp.read();
    Serial.write(c);
  }

  // Nueva petición cada 20ms
  unsigned long now = millis();
  if (now - lastSendAt >= SEND_INTERVAL_MS) {
    lastSendAt = now;

    float d = measureDistanceCm();
    // smoothing simple (EMA)
    if (!isnan(d)) {
      if (isnan(distEMA)) distEMA = d;
      else distEMA = DIST_ALPHA * d + (1.0f - DIST_ALPHA) * distEMA;
    }

    String json = String("{\"t\":") + now + ",\"d\":";
    if (isnan(distEMA)) json += "null";
    else json += String(distEMA, 1);
    json += "}\n";  // NDJSON: JSON por línea

    // enviar lo más rápido posible
    bool ok = tcpSendJsonLine(json);
    if (!ok) {
      // reintento rápido: intenta reconectar en breve
      tcpClose();
      delay(10);
      tcpStart();
    }
  }
}
