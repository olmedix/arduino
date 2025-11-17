#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2); 

unsigned long previousMillis = 0;   
const long interval = 11000;       

bool mostrarMensaje = true;       

unsigned long desplazamientoMillis = 0; 
const long intervaloDesplazamiento = 400;    

void setup() {
  lcd.init();          
  lcd.backlight(); 
}

void loop() {
  unsigned long currentMillis = millis();  

  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    mostrarMensaje = !mostrarMensaje;
    lcd.clear();  
  }


  if (mostrarMensaje) {
    lcd.setCursor(10, 0);
    lcd.print("WWW.OLMEDIX.COM");
    lcd.setCursor(11, 1);
    lcd.print("Desarrollo WEB");
  } else {
    lcd.setCursor(10, 0);
    lcd.print("WWW.MANO-WEB.COM");
    lcd.setCursor(11, 1);
    lcd.print("Desarrollo WEB");
  }


  if (currentMillis - desplazamientoMillis >= intervaloDesplazamiento) {
    desplazamientoMillis = currentMillis;  
    lcd.scrollDisplayLeft();            
  }
}
