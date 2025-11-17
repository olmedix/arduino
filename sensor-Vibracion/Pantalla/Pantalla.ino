int sensorPin = 2;   // Pin donde conectamos el sensor
int ledPin = 7;     // LED integrado en la placa
int estado = 0;      // Variable para leer el valor

void setup() {
  pinMode(sensorPin, INPUT);
  pinMode(ledPin, OUTPUT);
  Serial.begin(9600);
  Serial.println("Sensor de vibración listo...");
}

void loop() {
  estado = digitalRead(sensorPin);

  if (estado == HIGH) {
    Serial.println("¡Vibración detectada!");
    digitalWrite(ledPin, 1);  // Enciende el LED
    delay(200);                  // Pequeña pausa
  } else {
    digitalWrite(ledPin, 0);
  }

  delay(50); // Pequeño retardo para estabilizar
}
