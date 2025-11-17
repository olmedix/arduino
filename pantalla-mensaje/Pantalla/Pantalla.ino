#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Crear un objeto para controlar el LCD (0x27 es la dirección I2C)
LiquidCrystal_I2C lcd(0x27, 16, 2); // Dirección I2C, 16 columnas y 2 filas

String nombre = "Juanjo";

void setup() {
  lcd.init();           // Inicializar LCD
  lcd.backlight();  

  lcd.setCursor(3, 0);  // Establecer cursor en la primera fila, primera columna
  lcd.print("Buenos dias!"); // Mostrar mensaje en la primera fila

  lcd.setCursor(5, 1);  // Establecer cursor en la segunda fila
  lcd.print(nombre);

  delay(3000);

  lcd.clear();

  lcd.setCursor(3, 0);  // Establecer cursor en la primera fila, primera columna
  lcd.print("Como estas?");
}

void loop() {
  // El loop se deja vacío porque solo necesitamos mostrar el mensaje una vez
}
