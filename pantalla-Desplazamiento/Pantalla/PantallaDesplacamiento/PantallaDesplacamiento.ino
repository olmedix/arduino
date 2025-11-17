#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Crear un objeto para controlar el LCD (0x27 es la dirección I2C)
LiquidCrystal_I2C lcd(0x27, 16, 2); // Dirección I2C, 16 columnas y 2 filas

void setup() {
  // Inicializar el LCD
  lcd.init();
  lcd.backlight();
  
  // Escribimos el Mensaje en el LCD en una posición  central.
  lcd.setCursor(10, 0);
  lcd.print("WWW.MANO-WEB.COM");
  lcd.setCursor(4, 1);
  lcd.print("Tutorial LCD, Test de desplazamiento  ");
}

void loop() {
  //desplazamos una posición a la izquierda
  lcd.scrollDisplayLeft(); 
  delay(400);
}