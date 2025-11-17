#define LED_PIN 8
#define BUTTON_PIN 7

#define SPEAKER_PIN 6

byte lastButtonState = LOW;
byte ledState = LOW;

void setup() {

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT);

  pinMode(SPEAKER_PIN, OUTPUT);
}

void loop() {

  // ALTAVOZ
  //tone(SPEAKER_PIN, 1000); // tono a 1 kHz
  //delay(500);
  //noTone(SPEAKER_PIN);
  //delay(500);


  // PULSADOR PARA LED ROJO
  byte buttonState = digitalRead(BUTTON_PIN);
  if (buttonState != lastButtonState) {
    lastButtonState = buttonState;
    if (buttonState == LOW) {
      ledState = (ledState == HIGH) ? LOW : HIGH;
      digitalWrite(LED_PIN, ledState);
    }
  }
}
