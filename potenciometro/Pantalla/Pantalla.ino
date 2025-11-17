#include <Wire.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27, 16, 2); 

#define ledVerde 5
#define ledRojo 6

#define vRead A1 
float vOut;
int analogVal;

//Sensor luz
#define pinLdr A0

String mensaje;
String mensajeAnterior;


void setup() {
  lcd.init();          
  lcd.backlight(); 
  pinMode(ledVerde, OUTPUT);
  pinMode(ledRojo, OUTPUT);
  pinMode(pinLdr, INPUT);

  Serial.begin(9600);
}

void loop() {
  analogVal = analogRead(vRead);
  int valorLuz = analogRead(pinLdr); 
  
  // Convertirlo a voltaje
  vOut = (5.0 * analogVal) / 1023.0;
  // valor a rango PWM (0–255)
  int pwmVal = map(analogVal, 0, 1023, 0, 255);


  if(valorLuz > 30){
  analogWrite(ledVerde, 0);
  analogWrite(ledRojo, 0);
  mensaje = "Buenos Dias";
  }
  else{
  analogWrite(ledVerde, pwmVal);
  analogWrite(ledRojo, pwmVal);
   
    if(valorLuz <= 4){
      mensaje = "Buenas Noches";
    }else{
      mensaje = "Buenos Tardes";
    }
  }

  if (mensaje != mensajeAnterior) {
    lcd.clear();
    lcd.setCursor(2, 0);
    lcd.print(mensaje);
    mensajeAnterior = mensaje;

    lcd.setCursor(3, 1);
    lcd.print("luz: ");
    lcd.print(valorLuz);
  }
  
 

}
