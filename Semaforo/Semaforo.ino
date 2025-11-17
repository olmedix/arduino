#define LED_PIN 8
#define BUTTON_PIN 7

#define LED_PIN_BLUE 9
#define SPEAKER_PIN 6

#define LED_VERDE 2
#define LED_AMARILLO 3
#define LED_ROJO 4

bool ledVerdeState = true;
bool ledAmarilloState = false;
bool ledRojoState = false;

const unsigned long ON_TIME_VERDE = 5000;
const unsigned long ON_TIME_AMARILLO = 2000;
const unsigned long ON_TIME_ROJO = 5000;

unsigned long previousMillis = 0; 
unsigned long intervalo = ON_TIME_VERDE;

void setup() {
  pinMode(LED_VERDE,OUTPUT);
  pinMode(LED_AMARILLO,OUTPUT);
  pinMode(LED_ROJO,OUTPUT);

}

void loop() {
  unsigned long currentMillis  = millis(); 

  if (currentMillis - previousMillis >= intervalo) {
    previousMillis = currentMillis;

    digitalWrite(LED_VERDE, LOW);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_ROJO, LOW);

    if (ledVerdeState) {
      digitalWrite(LED_VERDE, HIGH);
      intervalo = ON_TIME_VERDE; // Intervalo para el LED verde
      ledVerdeState = false;
      ledAmarilloState = true;
    } 
    else if (ledAmarilloState) {
      digitalWrite(LED_AMARILLO, HIGH);
      intervalo = ON_TIME_AMARILLO; // Intervalo para el LED amarillo
      ledAmarilloState = false;
      ledRojoState = true;
    } 
    else if (ledRojoState) {
      digitalWrite(LED_ROJO, HIGH);
      intervalo = ON_TIME_ROJO; // Intervalo para el LED rojo
      ledRojoState = false;
      ledVerdeState = true;  // Volver al LED verde
    }
  }
  
/*
  if (ledVerdeState) {
    digitalWrite(LED_VERDE, HIGH);
    delay(ON_TIME_VERDE);
     ledVerdeState= false;
     digitalWrite(LED_VERDE, LOW);
     ledAmarilloState= true;
  } else if(ledAmarilloState) {
    digitalWrite(LED_AMARILLO, HIGH);
    delay(ON_TIME_AMARILLO);
    ledAmarilloState= false;
    digitalWrite(LED_AMARILLO, LOW);
    ledRojoState = true;
    digitalWrite(LED_ROJO, HIGH);
  }else if(ledRojoState) {
    delay(ON_TIME_ROJO);
    ledRojoState = false;
    digitalWrite(LED_ROJO, LOW);
    ledVerdeState= true;
  }
*/
}
