// Prueba SG90 - Arduino UNO - SSD10306
#include <Wire.h>
#include <Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Servo servo;
const int servoPin = 6;       // Pin PWM donde conectas la señal del servo
const int minCm = 5;          // distancia mínima que consideras útil
const int maxCm = 80;         // distancia máxima que mapearás a 180°
const float alpha = 0.2;      // suavizado exponencial (0.0–1.0). Más alto = más rápido, menos suave.
float distFilt = maxCm;       // arranque estable

// HC-SR04
const int trigPin = 9; 
const int echoPin = 8; 

// OLED 
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
const uint8_t OLED_ADDR = 0x3C;


// Medición del eco HC-SR04
long readDistanceCm() {
  // Disparo del pulso
  digitalWrite(trigPin, LOW); delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long dur = pulseIn(echoPin, HIGH, 30000UL); // timeout ~30ms (~5m)
  if (dur == 0) return -1; // sin lectura
  long cm = dur / 58;      // conversión a cm
  return cm;
}

// Pantalla OLED
void drawBar(int value, int vmin, int vmax) {
  // Barra horizontal simple 0..128 px
  int w = map(value, vmin, vmax, 0, SCREEN_WIDTH);
  if (w < 0) w = 0; if (w > SCREEN_WIDTH) w = SCREEN_WIDTH;
  display.drawRect(0, 52, SCREEN_WIDTH, 10, SSD1306_WHITE);   // marco
  display.fillRect(1, 53, w-2 < 0 ? 0 : w-2, 8, SSD1306_WHITE); // relleno
}

void setup() {
  // HC-SR04
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  // SERVO
  servo.attach(servoPin);     // attach al pin definido
  servo.write(0); 

  // OLED
  Wire.begin(); // UNO usa A4/A5
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    // Si falla, no bloqueamos: seguimos sin pantalla
    // (opcional: parpadear un LED, etc.)
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("HC-SR04 + Servo + OLED"));
  display.display();

  Serial.begin(9600);
}


void loop() {
  long d = readDistanceCm();
  if (d > 0 && d < 400) { // filtro de valores absurdos del HC-SR04
    // clamp
    int dClamp = constrain((int)d, minCm, maxCm);
    // suavizado EMA
    distFilt = alpha * dClamp + (1.0 - alpha) * distFilt;

    // mapeo lineal a ángulo (cerca=0°, lejos=180°). Invierte si prefieres al revés.
    int ang = map((int)distFilt, minCm, maxCm, 0, 180);
    servo.write(ang);

    // ---- OLED ----
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(0, 0);
    display.print((int)distFilt);
    display.println(F(" cm"));

    display.setTextSize(1);
    display.setCursor(0, 28);
    display.print(F("Angulo: "));
    display.print(ang);
    display.println(F(" deg"));

    display.setCursor(0, 40);
    display.print(F("Cerca"));
    display.setCursor(SCREEN_WIDTH - 30, 40);
    display.print(F("Lejos"));

    drawBar((int)distFilt, minCm, maxCm);

    display.display();

  }

  delay(30); // 20–50 ms da buen resultado sin jitter
}












