#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Crear un objeto para controlar el LCD (0x27 es la dirección I2C)
LiquidCrystal_I2C lcd(0x27, 16, 2); // Dirección I2C, 16 columnas y 2 filas

void setup() {
  Wire.begin();     // Inicializar I2C
  lcd.begin(16, 2); // Inicializar LCD
  lcd.backlight();  // Encender la luz

  lcd.setCursor(0, 0);  // Establecer cursor en la primera fila, primera columna
  lcd.print("Hola World!"); // Mostrar mensaje en la primera fila

  lcd.setCursor(0, 1);  // Establecer cursor en la segunda fila
  lcd.print("Arduino I2C"); // Mostrar mensaje en la segunda fila
}

void loop() {
  // El loop se deja vacío porque solo necesitamos mostrar el mensaje una vez
}
