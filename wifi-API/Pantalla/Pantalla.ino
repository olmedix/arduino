//#include <SoftwareSerial.h>
//#include <Servo.h>
#include <math.h>

#include <AltSoftSerial.h>
#include <ServoTimer2.h>
//Servo servo;
AltSoftSerial esp;   // RX=8, TX=9
ServoTimer2   servo;

// ===== Serial con ESP8266 (AT) =====
//SoftwareSerial esp(10, 11);  // ESP-TX -> D10, ESP-RX -> D11 (cruzados)

// ===== WiFi =====
const char* WIFI_SSID = "MIWIFI_QDGY_2G";
const char* WIFI_PASS = "xGST6s7C";

// ===== Server destino (tu PC con PHP) =====
const char* SERVER_HOST = "192.168.1.147";
const int SERVER_PORT = 80;
const char* SERVER_PATH = "/distance";
const unsigned long SEND_INTERVAL_MS = 500;

unsigned long lastSendAt = 0;
float lastDistanceCm = NAN;

// ===== HC-SR04 =====
const int trigPin = 5;
const int echoPin = 4;
float distEMA = NAN;
const float DIST_ALPHA = 0.3f;

// ===== SERVO =====
const int servoPin = 6;     // Pin PWM del servo
const float D_MIN = 1.0;    // cm -> 0°
const float D_MAX = 100.0;  // cm -> 180°
const int N_BUCKETS = 20;
float currentDistance = 90;
int servoPos = 90;  // inicia centrado (0–180)

// ===== Estado servidor/protocolo =====
bool inFrame = false;
uint8_t curLink = 0;
long bytesLeft = 0;
String headerBuf;

// ======== CONFIGURACION DEL MONITOR Y DEL SERIAL A 57600  ==========

// ==== util ====
static bool waitForOK(unsigned long timeoutMs) {
  unsigned long t0 = millis();
  String acc;
  while (millis() - t0 < timeoutMs) {
    while (esp.available()) acc += (char)esp.read();
    if (acc.indexOf("OK") >= 0) return true;
  }
  return false;
}

static bool probeBaud(long br) {
  esp.begin(br);
  delay(60);
  esp.println("AT");              // \r\n
  return waitForOK(300);          // pequeña ventana para OK
}

// ==== llama a esto en setup(), antes de usar el ESP ====
void ensureEspAt57600() {
  const long TARGET = 57600;
  // 1) Detecta el baud actual probando varios
  const long candidates[] = {57600, 115200, 38400, 19200, 9600};
  long found = -1;
  for (size_t i = 0; i < sizeof(candidates)/sizeof(candidates[0]); ++i) {
    if (probeBaud(candidates[i])) { found = candidates[i]; break; }
  }
  if (found < 0) {
    // no respondió; reintenta forzando 9600 (por si el módulo está de fábrica)
    esp.begin(9600);
    delay(100);
    esp.println("AT");
    if (!waitForOK(600)) return; // no hay ESP, salimos silenciosamente
    found = 9600;
  }

  // 2) Si ya está en 57600, nada más que hacer
  if (found == TARGET) return;

  // 3) Cambia a 57600 de forma permanente
  //    (AT+UART_DEF guarda en flash; requiere reset)
  esp.println("AT+UART_DEF=57600,8,1,0,0");
  if (!waitForOK(800)) {
    // si falla, no bloquees el programa
    return;
  }

  // 4) Reinicia el ESP y re-sincroniza a 57600
  esp.println("AT+RST");
  delay(800);           // tiempo de reboot del ESP
  esp.begin(TARGET);
  delay(120);
  esp.println("AT");
  (void)waitForOK(800); // verificación silenciosa
}



// ---------------- Utilidades AT ----------------
void flushIn(unsigned long ms = 300) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    while (esp.available()) {
      (void)esp.read();
      t0 = millis();
    }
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
      if (c == '>') {
        Serial.write('>');
        return true;
      }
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

bool getSTAIP(String& ip, unsigned long timeoutMs = 3000) {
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

bool waitForChar(char target, unsigned long timeoutMs) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeoutMs) {
    while (esp.available()) {
      char c = esp.read();
      Serial.write(c);  // debug
      if (c == target) return true;
    }
  }
  return false;
}

// Convierte distancia a ángulo y mueve el servo
void applyServoFromDistance(float distancia) {

  switch ((int)distancia) {
  case 0 ... 9:
    servo.write(1000);  // 0–9 cm → 0°
    break;
  case 10 ... 19:
    servo.write(1053);
    break;
  case 20 ... 29:
    servo.write(1105);
    break;
  case 30 ... 39:
    servo.write(1158);
    break;
  case 40 ... 49:
    servo.write(1211);
    break;
  case 50 ... 59:
    servo.write(1263);
    break;
  case 60 ... 69:
    servo.write(1316);
    break;
  case 70 ... 79:
    servo.write(1368);
    break;
  case 80 ... 89:
    servo.write(1421);
    break;
  case 90 ... 99:
    servo.write(1474);
    break;
  case 100 ... 109:
    servo.write(1526);
    break;
  case 110 ... 119:
    servo.write(1579);
    break;
  case 120 ... 129:
    servo.write(1632);
    break;
  case 130 ... 139:
    servo.write(1684);
    break;
  case 140 ... 149:
    servo.write(1737);
    break;
  case 150 ... 159:
    servo.write(1789);
    break;
  case 160 ... 169:
    servo.write(1842);
    break;
  case 170 ... 179:
    servo.write(1895);
    break;
  case 180 ... 189:
    servo.write(1947);
    break;
  case 190 ... 200:
  default:
    servo.write(2000);  // ≥190 cm → 180°
    break;
}

}

// -------------- Lectura de la respuesta del postJson --------------
String getResponseHttp(const String& s) {
  int pos = s.lastIndexOf('\n');
  if (pos == -1) {
    return s;  // sin salto -> todo
  }
  int start = pos + 1;
  if (start >= (int)s.length()) return String();
  String res = s.substring(start);
  if (res.length() > 0 && res.charAt(0) == '\r') res = res.substring(1);
  if (res.length() > 0 && res.charAt(res.length() - 1) == '\r') res.remove(res.length() - 1);
  return res;
}

float getDistance(const String& s) {
  const String key = "\"distance_cm\":";
  int k = s.indexOf(key);
  if (k == -1) return NAN;
  int start = k + key.length();
  while (start < (int)s.length() && isSpace(s.charAt(start))) start++;
  int end = start;
  bool seenDigit = false;
  if (end < (int)s.length() && (s.charAt(end) == '+' || s.charAt(end) == '-')) end++;
  while (end < (int)s.length()) {
    char c = s.charAt(end);
    if ((c >= '0' && c <= '9') || c == '.') {
      seenDigit = true;
      end++;
    } else break;
  }
  if (!seenDigit) return NAN;
  String num = s.substring(start, end);
  return num.toFloat();
}

// -------------- Envio JSON al servidor PHP --------------
const int CLIENT_ID = 2;

bool postJson(const String& json) {

  flushIn(60);

  // 1) Abrir conexión TCP en el canal CLIENT_ID
  String cmd = String("AT+CIPSTART=") + CLIENT_ID + ",\"TCP\",\"" + SERVER_HOST + "\"," + String(SERVER_PORT);
  esp.println(cmd);

  bool connected = false;
  unsigned long t0 = millis();
  while (millis() - t0 < 7000) {  // hasta 7s para conectar
    if (esp.available()) {
      // Verifica si en la linea que retorna contiene CONNECT o ERROR
      String line = esp.readStringUntil('\n');
      line.trim();
      if (line.indexOf("CONNECT") >= 0 || line.indexOf("ALREADY CONNECTED") >= 0) {
        connected = true;
        break;
      }
      if (line.indexOf("ERROR") >= 0 || line.indexOf("FAIL") >= 0) {
        break;
      }
    }
  }

  if (!connected) {
    Serial.println(F("[ERR] No CONNECT"));
    sendAT(String(F("AT+CIPCLOSE=")) + CLIENT_ID, 200);
    return false;
  }

  // 2) Construir petición HTTP
  String head;
  head.reserve(200);
  head = String("POST ") + SERVER_PATH + " HTTP/1.1\r\n";
  head += String("Host: ") + SERVER_HOST + "\r\n";
  head += "Content-Type: application/json\r\n";
  head += "Connection: close\r\n";
  head += "Content-Length: " + String(json.length()) + "\r\n\r\n";
  String httpReq = head + json;

  // 3) CIPSEND con ID
  esp.println(String("AT+CIPSEND=") + CLIENT_ID + "," + String(httpReq.length()));
  (void)waitForChar('\n', 1200);  // drena una línea rápida (si hay)

  // Espera al prompt '>'
  if (!waitForChar('>', 3000)) {  // 6s para el prompt
    Serial.println(F("\r\n[ERR] No prompt '>' en CIPSEND"));
    sendAT(String(F("AT+CIPCLOSE=")) + CLIENT_ID, 200);
    return false;
  }

  // 4) Enviar el bloque HTTP entero
  esp.print(httpReq);

  // Extracción "antigua": lee distance del request que enviamos
  String responseHttp = getResponseHttp(httpReq);
  float distancia = getDistance(responseHttp);
  Serial.println("=====================");
  Serial.println(distancia);
  Serial.println("=====================");


  // ====== SERVO ======
  //currentDistance = distancia;
  applyServoFromDistance(distancia);


  // 5) Leer respuesta y buscar estado HTTP (opcional)
  bool gotAny = false;
  int httpCode = -1;
  String acc;
  acc.reserve(512);
  unsigned long t2 = millis();
  while (millis() - t2 < 8000) {  // 8s para recibir respuesta
    while (esp.available()) {
      char c = esp.read();
      Serial.write(c);
      acc += c;
      if (acc.length() > 2048) acc.remove(0, acc.length() - 1024);  // guarda últimas 1KB
      if (acc.indexOf("+IPD," + String(CLIENT_ID) + ",") >= 0) gotAny = true;
      int p = acc.indexOf("HTTP/1.1 ");
      if (p >= 0 && acc.length() >= p + 12) {
        String codeStr = acc.substring(p + 9, p + 12);
        httpCode = codeStr.toInt();
      }
    }
  }

  // 6) Cerrar el canal del cliente
  sendAT(String(F("AT+CIPCLOSE=")) + CLIENT_ID, 200);

  // 7) Resultado
  if (httpCode >= 200 && httpCode < 300) return true;
  if (gotAny) {
    Serial.print(F("[WARN] HTTP code inesperado: "));
    Serial.println(httpCode);
  } else {
    Serial.println(F("[ERR] Sin respuesta +IPD/HTTP"));
  }
  return false;
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(9600);
  esp.begin(57600);
  servo.attach(servoPin);  // attach al pin definido
  servo.write(1500);   // inicializa el servo en esa posición

  delay(800);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // Conexión Wi-Fi
  sendAT(F("AT"));
  sendAT(F("AT+CWMODE=1"), 300);
  sendAT(String(F("AT+CWJAP=\"")) + WIFI_SSID + F("\",\"") + WIFI_PASS + F("\""), 9000);

  String ip;
  if (getSTAIP(ip)) {
    Serial.print(F("[OK] STAIP: "));
    Serial.println(ip);
  } else {
    Serial.println(F("[!] STAIP 0.0.0.0; revisa WiFi/clave/2.4GHz/3.3V."));
  }

  // Activa la multi conexión y el servidor HTTP
  sendAT(F("ATE0"), 200);         // sin eco
  sendAT(F("AT+CIPMUX=1"), 200);  // porque quieres servidor + cliente
  sendAT(F("AT+CIPSERVERMAXCONN=1"), 200);
  sendAT(F("AT+CIPSERVER=1,80"), 300);
  sendAT(F("AT+CIPSTO=30"), 150);

  Serial.println(F("Servidor listo. Endpoints:"));
}

void loop() {
  float d = measureDistanceCm();
  if (!isnan(d)) {
    lastDistanceCm = d;
  }

  unsigned long now = millis();

  // Envío cada 2 segundos
  if (now - lastSendAt >= SEND_INTERVAL_MS) {
    String json = "{";
    json += "\"ok\":true,";
    json += "\"distance_cm\":";
    if (isnan(d)) {
      json += "null";
    } else {
      json += String(d, 1);
    }
    json += ",\"ts_ms\":";
    json += String(now);
    json += "}";

    Serial.print(F("[POST] "));
    Serial.println(json);

    bool ok = postJson(json);
    if (ok) {
      lastSendAt = now;

      //applyServoFromDistance(currentDistance);
      Serial.println(F("[OK] Enviado al servidor PHP."));
    } else {
      Serial.println(F("[ERR] Falló el envío al servidor PHP."));
    }
  }

  // Mensaje periódico de vida (heartbeat)
  static unsigned long hb = 0;
  if (now - hb > 5000) {
    hb = now;
    Serial.println(F("[heartbeat] vivo y conectado..."));
  }
}
