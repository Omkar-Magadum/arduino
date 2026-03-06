#include <SoftwareSerial.h>

SoftwareSerial gsm(9, 10);  // RX, TX pins for the GSM module

const String phoneNumber = "+917026477011";  // Replace with the target phone number
const String messageText = "hiii";  // Replace with your message text

void setup() {
  Serial.begin(9600);     // Initialize serial monitor
  gsm.begin(9600);        // Initialize GSM module
  Serial.println("GSM Module ready. Type 'C' for Call and 'S' for SMS.");
}

void loop() {
  if (Serial.available() > 0) {
    char command = Serial.read();
    
    if (command == 'C' || command == 'c') {
      makeCall();
    } else if (command == 'S' || command == 's') {
      sendSMS();
    }
  }
}

void makeCall() {
  Serial.println("Making a call...");
  gsm.println("ATD" + phoneNumber + ";");  // Send AT command to dial the number
  delay(100);
}

void sendSMS() {
  Serial.println("Sending SMS...");
  gsm.println("AT+CMGF=1");               // Set SMS text mode
  delay(1000);
  gsm.println("AT+CMGS=\"" + phoneNumber + "\"");  // Send command to set the recipient
  delay(1000);
  gsm.print(messageText);                  // Send message text
  delay(100);
  gsm.write(26);                           // Send Ctrl+Z to indicate the end of the message
  delay(1000);
  Serial.println("Message Sent!");
}
