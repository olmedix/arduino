#include "DHT.h"
#define DHTPIN 12 
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(9600);
  dht.begin();
}

void loop() {
  delay(2000);  
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if(isnan(h) && isnan(t)) {
    Serial.println("FALLO LEYENDO EL DATO DEL SENSOR DHT!"); 
    return;
  }

  Serial.println();
  Serial.println("=============");

  Serial.print("Humedad: " );
  Serial.println(h);
  Serial.print("Temperatura: " );
  Serial.println(t);


}