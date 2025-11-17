#include <SoftwareSerial.h>
SoftwareSerial esp(10, 11);  // ESP-TX -> 10, ESP-RX -> 11 (cruzados)

// === LED control ===
bool ledState = false;
const int LED_PIN = LED_BUILTIN;

// ===== CONFIG WIFI =====
const char* WIFI_SSID = "MIWIFI_QDGY_2G";
const char* WIFI_PASS = "xGST6s7C";

// ===== UTILIDADES =====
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
      // imprime solo cosas “interesantes”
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

void httpRespond(uint8_t linkId, const String& bodyHtml) {
  // 1) Construye SOLO las cabeceras
  String head;
  head.reserve(160);
  head = F("HTTP/1.1 200 OK\r\n");
  head += F("Content-Type: text/html; charset=UTF-8\r\n");
  head += F("Connection: close\r\n");
  head += F("Content-Length: ");
  head += String(bodyHtml.length());  // <- SOLO el cuerpo
  head += F("\r\n\r\n");              // <- fin de headers

  // 2) Calcula el total a enviar (headers + body)
  size_t totalLen = head.length() + bodyHtml.length();

  // 3) Limpia entrada residual
  flushIn(80);

  // 4) CIPSEND con la longitud TOTAL
  String cmd = "AT+CIPSEND=" + String(linkId) + "," + String(totalLen);

  // Solución para no comernos ">" con sendAT()
  esp.println(cmd);

  if (!waitPrompt(5000)) {
    Serial.println(F("\r\n[X] No llegó '>'"));
    return;
  }

  // 5) Envía en dos pasos
  esp.print(head);
  esp.print(bodyHtml);

  if (!waitSendOK(6000)) Serial.println(F("\r\n[!] No llegó 'SEND OK'"));
  sendAT("AT+CIPCLOSE=" + String(linkId), 200);

  // Depuración: ver longitudes
  Serial.print(F("\r\n[dbg] head="));
  Serial.print(head.length());
  Serial.print(F(" body="));
  Serial.print(bodyHtml.length());
  Serial.print(F(" total="));
  Serial.println(totalLen);
}

// ===== ESTADO SERVIDOR =====
bool inFrame = false;
uint8_t curLink = 0;
long bytesLeft = 0;
String headerBuf;

void setup() {
  Serial.begin(9600);
  esp.begin(9600);
  delay(1000);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, ledState ? HIGH : LOW);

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

  sendAT(F("AT+CIPMUX=1"), 200);
  sendAT(F("AT+CIPSERVERMAXCONN=1"), 200);  // opcional: evitar varias conexiones a la vez
  sendAT(F("AT+CIPSERVER=1,80"), 300);
  sendAT(F("AT+CIPSTO=30"), 150);
  Serial.println(F("Servidor listo. Abre http://<STAIP>/"));
}

void loop() {
  // 1) Detecta inicio: +IPD,<id>,<len>:
  if (!inFrame) {
    if (esp.find((char*)"+IPD,")) {
      curLink = (uint8_t)esp.parseInt();
      if (esp.read() != ',') return;
      bytesLeft = esp.parseInt();
      if (esp.read() != ':') return;
      inFrame = true;
      headerBuf = "";
      Serial.print(F("\r\n[+] linkId="));
      Serial.print(curLink);
      Serial.print(F(" len="));
      Serial.println(bytesLeft);
    }
  }

  // 2) Leer datos; esperar fin de cabeceras (\r\n\r\n)
  while (inFrame && bytesLeft > 0 && esp.available()) {
    char c = esp.read();
    Serial.write(c);
    headerBuf += c;
    if (headerBuf.length() > 1024) headerBuf.remove(0, 512);
    bytesLeft--;

    // Fin de cabeceras detectado
    int n = headerBuf.length();
    bool headersDone = (n >= 4 &&
                        headerBuf[n - 4] == '\r' &&
                        headerBuf[n - 3] == '\n' &&
                        headerBuf[n - 2] == '\r' &&
                        headerBuf[n - 1] == '\n');

    if (headersDone) {
      // === UN SOLO BOTÓN: toggle ===
      if (headerBuf.indexOf("GET /led?toggle") >= 0) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        Serial.print(F("\r\n[LED] Estado: "));
        Serial.println(ledState ? F("ON") : F("OFF"));
      }

      // *** DRENAR LO QUE FALTE ANTES DE RESPONDER ***
      while (bytesLeft > 0) {
        if (esp.available()) { (void)esp.read(); bytesLeft--; }
      }

      // --- HTML mínimo con un único botón ---
      String html;
      html.reserve(256);
      unsigned long ms = millis();

      html  = F("<!doctype html><html lang='es'><head>");
      html += F("<meta charset='utf-8'><title>ESP-01</title>");
      html += F("</head><body>");
      html += F("<h1>ESP-01 OK</h1>");
      html += F("<p>Pagina servida por ESP01, Propietario: Luigi.</p>");
      html += F("<p><small>Uptime: ");
      html += String(ms);
      html += F(" ms</small></p>");
      html += F("<h2>LED ");
      html += (ledState ? F("ENCENDIDO") : F("APAGADO"));
      html += F("</h2>");
      html += F("<form action='/led' method='get'>");
      html += F("<button name='toggle' value='1' type='submit'>Encender / Apagar</button>");
      html += F("</form>");
      html += F("</body></html>");

      httpRespond(curLink, html);
      inFrame = false;
      break;
    }
  }
}

