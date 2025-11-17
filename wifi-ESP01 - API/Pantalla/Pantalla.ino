#include <SoftwareSerial.h>

// ===== Serial con ESP8266 (AT) =====
SoftwareSerial esp(10, 11);  // ESP-TX -> D10, ESP-RX -> D11 (cruzados)

// ===== WiFi =====
const char* WIFI_SSID = "MIWIFI_QDGY_2G";
const char* WIFI_PASS = "xGST6s7C";

// ===== HC-SR04 =====
const int trigPin = 9;
const int echoPin = 8;

// ===== Estado servidor/protocolo =====
bool    inFrame   = false;
uint8_t curLink   = 0;
long    bytesLeft = 0;
String  headerBuf;

// ===== Medición (último valor) =====
float lastDistanceCm = NAN;

// ---------------- Utilidades AT ----------------
void flushIn(unsigned long ms = 300) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    while (esp.available()) { (void)esp.read(); t0 = millis(); }
  }
}

void sendAT(const String& cmd, unsigned long wait = 500) {
  esp.println(cmd);
  unsigned long t0 = millis();
  while (millis() - t0 < wait) {
    if (esp.available()) Serial.write(esp.read());
  }
}

bool waitPrompt(unsigned long timeout = 3000) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    if (esp.available()) {
      char c = esp.read();
      if (c == '>') { Serial.write('>'); return true; }
      if (c == 'O' || c == 'K' || c == '\n') Serial.write(c);
    }
  }
  return false;
}

bool waitSendOK(unsigned long timeout = 4000) {
  const char* needle = "SEND OK";
  size_t i = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    if (esp.available()) {
      char c = esp.read();
      Serial.write(c);
      i = (c == needle[i]) ? i + 1 : (c == needle[0] ? 1 : 0);
      if (!needle[i]) return true;
    }
  }
  return false;
}

bool getSTAIP(String& ip, unsigned long timeoutMs = 6000) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeoutMs) {
    esp.println(F("AT+CIFSR"));
    delay(300);
    String buf;
    while (esp.available()) buf += (char)esp.read();
    Serial.print(buf);
    int p = buf.indexOf(F("+CIFSR:STAIP,\""));
    if (p >= 0) {
      int q = buf.indexOf('"', p + 14);
      if (q > p) {
        ip = buf.substring(p + 14, q);
        return (ip != "0.0.0.0");
      }
    }
    delay(350);
  }
  return false;
}

// ---------------- HTTP: responder JSON ----------------
void httpRespondJSON(uint8_t linkId, const String& json, int code = 200) {
  String head;
  head.reserve(180);
  head  = String("HTTP/1.1 ") + String(code) + (code == 200 ? " OK\r\n" : " ERROR\r\n");
  head += F("Content-Type: application/json; charset=UTF-8\r\n");
  head += F("Access-Control-Allow-Origin: *\r\n");  // CORS para peticiones desde otra IP
  head += F("Cache-Control: no-store\r\n");
  head += F("Connection: close\r\n");
  head += F("Content-Length: ");
  head += String(json.length());
  head += F("\r\n\r\n");

  size_t totalLen = head.length() + json.length();
  flushIn(80);
  esp.println("AT+CIPSEND=" + String(linkId) + "," + String(totalLen));
  if (!waitPrompt(5000)) { Serial.println(F("\r\n[X] No llegó '>'")); return; }

  esp.print(head);
  esp.print(json);

  if (!waitSendOK(6000)) Serial.println(F("\r\n[!] No llegó 'SEND OK'"));
  sendAT("AT+CIPCLOSE=" + String(linkId), 200);
}

// ---------------- Medición HC-SR04 ----------------
float measureDistanceCm() {
  // Trigger 10 µs
  digitalWrite(trigPin, LOW);  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  // Timeout 60 ms (~10 m). Reintenta hasta 3 veces.
  for (int k = 0; k < 3; ++k) {
    unsigned long dur = pulseIn(echoPin, HIGH, 60000UL);
    if (dur) return (dur * 0.034f) / 2.0f;
  }
  return NAN;
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(9600);
  esp.begin(9600);
  delay(800);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // Conexión Wi-Fi
  sendAT(F("AT"));
  sendAT(F("AT+CWMODE=1"), 300);
  sendAT(String(F("AT+CWJAP=\"")) + WIFI_SSID + F("\",\"") + WIFI_PASS + F("\""), 9000);

  String ip;
  if (getSTAIP(ip)) {
    Serial.print(F("[OK] STAIP: ")); Serial.println(ip);
  } else {
    Serial.println(F("[!] STAIP 0.0.0.0; revisa WiFi/clave/2.4GHz/3.3V."));
  }

  // Servidor HTTP (MUX=1)
  sendAT(F("AT+CIPMUX=1"), 200);
  sendAT(F("AT+CIPSERVERMAXCONN=1"), 200);
  sendAT(F("AT+CIPSERVER=1,80"), 300);
  sendAT(F("AT+CIPSTO=30"), 150);
  Serial.println(F("Servidor listo. Endpoint: http://<STAIP>/status"));
}

void loop() {
  // 1) Detectar inicio de frame: +IPD,<id>,<len>:
  if (!inFrame) {
    if (esp.find((char*)"+IPD,")) {
      curLink = (uint8_t)esp.parseInt();
      if (esp.read() != ',') return;
      bytesLeft = esp.parseInt();
      if (esp.read() != ':') return;
      inFrame = true;
      headerBuf = "";
      Serial.print(F("\r\n[+] linkId=")); Serial.print(curLink);
      Serial.print(F(" len="));           Serial.println(bytesLeft);
    }
  }

  // 2) Leer cabeceras y actuar cuando terminen (\r\n\r\n)
  while (inFrame && bytesLeft > 0 && esp.available()) {
    char c = esp.read();
    // Opcional: eco de depuración
    // Serial.write(c);

    headerBuf += c;
    if (headerBuf.length() > 1024) headerBuf.remove(0, 512);
    bytesLeft--;

    bool headersDone = (headerBuf.endsWith("\r\n\r\n"));
    if (!headersDone) continue;

    // --- Rutas soportadas ---
    if (headerBuf.indexOf("GET /status") >= 0) {
      float d = measureDistanceCm();
      lastDistanceCm = d;

      String json = "{";
      json += "\"ok\":true,";
      json += "\"distance_cm\":";
      json += (isnan(d) ? "null" : String(d, 1));
      json += ",";
      json += "\"ts_ms\":";
      json += String(millis());
      json += "}";

      httpRespondJSON(curLink, json, 200);

      // Drenar resto del request (por si viniera cuerpo)
      while (bytesLeft > 0) { if (esp.available()) { (void)esp.read(); bytesLeft--; } }
      inFrame = false;
      break;
    }

    // Cualquier otra ruta → 404 JSON
    while (bytesLeft > 0) { if (esp.available()) { (void)esp.read(); bytesLeft--; } }
    httpRespondJSON(curLink, "{\"ok\":false,\"error\":\"not found\"}", 404);
    inFrame = false;
    break;
  }
}
