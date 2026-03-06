void setup() {
  //  put your setup code here, to run once:
pinMode(42,OUTPUT);
serial.begin(9600);
}

void loop() {
  digitalWrite(42,HIGH);
  delay(1000);
  digitalWrite(42,low);
  delay(2000); 
  .// put your main code here, to run repeatedly:

}
