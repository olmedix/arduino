
const int pinVerde = 5;
const int pinRojo = 4;
const int pinLdr= A0;
int valorLuz;



void setup() {
 pinMode(pinLdr, INPUT);
 pinMode(pinVerde,OUTPUT);
 pinMode(pinRojo,OUTPUT);
 Serial.begin(9600);
}

void loop() {
  
  valorLuz = analogRead(pinLdr);
  Serial.println(valorLuz);

  if(valorLuz >50){
    digitalWrite(pinVerde,1);
    digitalWrite(pinRojo,0);
  }else{
    digitalWrite(pinVerde,0);
    digitalWrite(pinRojo,1);
  }

}
