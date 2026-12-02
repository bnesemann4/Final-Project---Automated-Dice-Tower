#include <Arduino.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <time.h>

constexpr char wifiSsid[] = "NSA Security Van HQ";
constexpr char wifiPassword[] = "windowstothehallway";

const int servoPin = 7;
const int PIN1 = 8;

Servo servo;
  
constexpr char page[] PROGMEM = R"html(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Automated Dice Tower Control!</title>
</head>
<body>
  <h1>Automated Dice Tower Control!</h1>
  <p id="roll"> </p>
  <button id="rollButton" onclick="update('/roll', 'roll', this)">Roll!</button>
  <p id="conveyor"> </p>
  <button id="conveyorButton" onclick="update('/conveyor', 'conveyor', this)">Turn on Conveyor!</button>
  <script>
    async function update(url, id, button) {
      button.disabled = true;
      document.getElementById(id).textContent = 'Updating...';
      try {
        const response = await fetch(url, {cache: 'no-store'});
        const text = await response.text();
        document.getElementById(id).textContent = response.ok ? text : 'Error: ' + text;
      } catch (error) {
        document.getElementById(id).textContent = 'Could not reach the ESP32: ' + error;
      } finally {
        button.disabled = false;
      }
    }
  </script>
</body>
</html>
)html";

WebServer server(80);
bool wasConnected = false;
bool serverStarted = false;
uint32_t lastReconnectMs = 0;

bool getJson(const String& url, JsonDocument& document, String& error) {
    if (WiFi.status() != WL_CONNECTED) {
        error = "Wi-Fi is disconnected.";
        return false;
    }
    WiFiClient client;
    client.setTimeout(10);
    HTTPClient http;
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    if (!http.begin(client, url)) {
        error = "Could not initialize HTTP request.";
        return false;
    }

    const int status = http.GET();
    if (status != HTTP_CODE_OK) {
        error = "HTTP request failed: ";
        error += status > 0 ? String(status) : HTTPClient::errorToString(status);
        http.end();
        return false;
    }

    const DeserializationError result = deserializeJson(document, http.getString());
    http.end();
    if (result) {
        error = String("Invalid JSON response: ") + result.c_str();
        return false;
    }
    return true;
}

void releaseDice() {
    servo.write(180);
    delay(2000);
    servo.write(0);
}

void turnConveyor() {
    analogWrite(PIN1,255);
    delay(5000);
    analogWrite(PIN1,0);
}

void sendUpdate(bool (*update)(String&)) {
    String result;
    const bool success = update(result);
    Serial.println(result);
    server.sendHeader("Cache-Control", "no-store");
    server.send(success ? 200 : 502, "text/plain; charset=utf-8", result);
}

void setup() {
  delay(3000);
  Serial.begin(115200);
  servo.attach(servoPin, 500, 2400);
  pinMode(PIN1,OUTPUT);
  analogWrite(PIN1,0);
  servo.write(0);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiSsid, wifiPassword);
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(wifiSsid);

  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", page); });
  server.on("/roll", HTTP_GET, []() { 
        releaseDice();
        server.send(200,"text/plain"," ");
    });
  server.on("/conveyor", HTTP_GET, []() { 
        turnConveyor();
        server.send(200,"text/plain"," ");
    });
}

void loop() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    Serial.print("Connected. Open http://");
    Serial.println(WiFi.localIP());
  }
  if (!serverStarted) {
    server.begin();
    serverStarted = true;
  }
  wasConnected = connected;
  if (connected) {
    server.handleClient();
    } else if (millis() - lastReconnectMs >= 15000) {
        lastReconnectMs = millis();
        Serial.println("Still connecting to Wi-Fi...");
        WiFi.reconnect();
    }
  delay(5);
}
