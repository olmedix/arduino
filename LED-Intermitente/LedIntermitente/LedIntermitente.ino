

#define LED_PIN_BLUE 2
#define SPEAKER_PIN 6



const unsigned long ON_TIME = 500;
const unsigned long OFF_TIME = 1500;
unsigned long lastChange = 0;
bool ledBlueState = false;

void setup() {


  pinMode(LED_PIN_BLUE, OUTPUT);
  digitalWrite(LED_PIN_BLUE, LOW);

  //pinMode(SPEAKER_PIN, OUTPUT);
}

void loop() {

  // ALTAVOZ
  //tone(SPEAKER_PIN, 1000); // tono a 1 kHz
  //delay(500);
  //noTone(SPEAKER_PIN);
  //delay(500);

  //INTERVALO DE LUCES
  
  unsigned long now = millis();
  unsigned long interval;

  if (ledBlueState) {
    interval = ON_TIME;  // 500 ms
  } else {
    interval = OFF_TIME;  // 1500 ms
  }

  if (now - lastChange >= interval) {
    ledBlueState = !ledBlueState;

    if (ledBlueState) {
      digitalWrite(LED_PIN_BLUE, HIGH);
    } else {
      digitalWrite(LED_PIN_BLUE, LOW);
    }  
    lastChange = now;
  }

}
