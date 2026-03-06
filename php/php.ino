#include <WiFi.h>
#include <HTTPClient.h>

const char* ssid = "Redmi 12 5G";
const char* password = "99999999";

// Replace with your PC IP
const char* serverName = "http://10.174.39.48/insert.php";

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }

  Serial.println("\nConnected!");
}

void loop() {

  if (WiFi.status() == WL_CONNECTED) {

    HTTPClient http;

    http.begin(serverName);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");

    // Generate Random Data
    float temperature = random(200, 400) / 10.0; // 20.0 to 40.0
    float humidity = random(300, 900) / 10.0;    // 30.0 to 90.0

    String httpRequestData =
        "temperature=" + String(temperature) +
        "&humidity=" + String(humidity);

    Serial.println("Sending Data:");
    Serial.println(httpRequestData);

    int httpResponseCode = http.POST(httpRequestData);

    Serial.print("Response Code: ");
    Serial.println(httpResponseCode);

    String response = http.getString();
    Serial.println(response);

    http.end();
  }

  delay(5000);  // Send every 5 seconds
}
