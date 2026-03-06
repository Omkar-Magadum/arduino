int realy=5;
void setup() {
  pinMode(5,output);


}

void loop() {
  digitalWrite(relay,HIGH);
  delay(2500);
  digitalWrite(relay,LOW);
  delay(3400);

}
+