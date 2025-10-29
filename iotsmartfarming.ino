#include <WiFi.h>
#include "DHT.h"

// ===== Pin Configuration =====
#define DHTPIN 4
#define DHTTYPE DHT11
#define SOIL_PIN 34
#define MQ2_PIN 35
#define PIR_PIN 27
#define RELAY_PIN 26
#define BUZZER_PIN 25

// ===== Wi-Fi Configuration =====
const char* ssid = "Redmi 10A";        // 🔹 Replace with your Wi-Fi name
const char* password = "f4a7ddtdxfi6s2i";        // 🔹 Replace with your Wi-Fi password

WiFiServer server(80);
DHT dht(DHTPIN, DHTTYPE);

// ===== Timing Variables =====
unsigned long previousSensorMillis = 0;
const long sensorInterval = 3000; // Sensor read interval in milliseconds

// ===== Sensor Data =====
float temperature = 0, humidity = 0;
int soilPercent = 0, mq2Value = 0, motion = 0;

// ===== Setup =====
void setup() {
  Serial.begin(115200);
  dht.begin();

  pinMode(PIR_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  // Wait for Wi-Fi connection
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.print("ESP32 IP Address: ");
  Serial.println(WiFi.localIP());

  server.begin();
}

// ===== Safe DHT11 Read =====
void readDHT() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h)) humidity = h;
  if (!isnan(t)) temperature = t;
}

// ===== Loop =====
void loop() {
  unsigned long currentMillis = millis();

  // ===== Read Sensors every 3 sec =====
  if (currentMillis - previousSensorMillis >= sensorInterval) {
    previousSensorMillis = currentMillis;

    readDHT();
    int soilValue = analogRead(SOIL_PIN);
    mq2Value = analogRead(MQ2_PIN);
    motion = digitalRead(PIR_PIN);

    soilPercent = map(soilValue, 4095, 1500, 0, 100);
    soilPercent = constrain(soilPercent, 0, 100);

    // Control Pump
    digitalWrite(RELAY_PIN, soilPercent < 30 ? HIGH : LOW);
    // Control Buzzer
    digitalWrite(BUZZER_PIN, (mq2Value > 1800 || motion == HIGH) ? HIGH : LOW);
  }

  // ===== Serve Web Dashboard =====
  WiFiClient client = server.available();
  if (client) {
    String request = client.readStringUntil('\r');
    client.flush();

    // Serve JSON data for AJAX requests
    if (request.indexOf("/data") != -1) {
      String json = "{";
      json += "\"temperature\":" + String(temperature) + ",";
      json += "\"humidity\":" + String(humidity) + ",";
      json += "\"soil\":" + String(soilPercent) + ",";
      json += "\"smoke\":" + String(mq2Value) + ",";
      json += "\"motion\":" + String(motion) + ",";
      json += "\"pump\":" + String(digitalRead(RELAY_PIN)) + ",";
      json += "\"buzzer\":" + String(digitalRead(BUZZER_PIN));
      json += "}";
      
      client.println("HTTP/1.1 200 OK");
      client.println("Content-type: application/json");
      client.println("Connection: close");
      client.println();
      client.println(json);
    }
    // Serve main dashboard page
    else {
      String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>ESP32 Smart Farm Live</title>";
      html += "<style>";
      html += "body{font-family:Arial;text-align:center;background:#E9F7EF;}";
      html += ".container{display:flex;flex-wrap:wrap;justify-content:center;gap:15px;margin-top:20px;}";
      html += ".card{background:#fff;padding:20px;border-radius:15px;box-shadow:0 0 10px #999;width:180px;}";
      html += ".status{display:inline-block;width:20px;height:20px;margin-left:10px;border-radius:50%;}";
      html += ".green{background:#28a745;} .red{background:#dc3545;} .yellow{background:#ffc107;}";
      html += "h2{color:#1D8348;font-size:20px;} p{font-size:16px;margin:8px 0;}";
      html += "</style></head><body>";
      html += "<h1>🌾 Smart Farming Dashboard (Live)</h1>";
      html += "<div class='container'>";
      html += "<div class='card'><h2>Temperature</h2><p id='temp'>-- °C <span class='status' id='tempStatus'></span></p></div>";
      html += "<div class='card'><h2>Humidity</h2><p id='hum'>-- % <span class='status' id='humStatus'></span></p></div>";
      html += "<div class='card'><h2>Soil Moisture</h2><p id='soil'>-- % <span class='status' id='soilStatus'></span></p></div>";
      html += "<div class='card'><h2>Smoke</h2><p id='smoke'>-- <span class='status' id='smokeStatus'></span></p></div>";
      html += "<div class='card'><h2>Motion</h2><p id='motion'>-- <span class='status' id='motionStatus'></span></p></div>";
      html += "<div class='card'><h2>Pump</h2><p id='pump'>-- <span class='status' id='pumpStatus'></span></p></div>";
      html += "<div class='card'><h2>Buzzer</h2><p id='buzzer'>-- <span class='status' id='buzzerStatus'></span></p></div>";
      html += "</div>";

      // ===== AJAX Script =====
      html += "<script>";
      html += "function updateData(){";
      html += "fetch('/data').then(response => response.json()).then(data => {";
      html += "document.getElementById('temp').innerHTML = data.temperature.toFixed(2)+' °C <span class=\"status '+(data.temperature>35||data.temperature<10?'red':'green')+'\"></span>';";
      html += "document.getElementById('hum').innerHTML = data.humidity.toFixed(2)+' % <span class=\"status '+(data.humidity<30||data.humidity>80?'red':'green')+'\"></span>';";
      html += "document.getElementById('soil').innerHTML = data.soil+' % <span class=\"status '+(data.soil<30?'red':'green')+'\"></span>';";
      html += "document.getElementById('smoke').innerHTML = data.smoke+' <span class=\"status '+(data.smoke>1800?'red':'green')+'\"></span>';";
      html += "document.getElementById('motion').innerHTML = (data.motion?'Yes':'No')+' <span class=\"status '+(data.motion?'red':'green')+'\"></span>';";
      html += "document.getElementById('pump').innerHTML = (data.pump?'ON':'OFF')+' <span class=\"status '+(data.pump?'green':'red')+'\"></span>';";
      html += "document.getElementById('buzzer').innerHTML = (data.buzzer?'ON':'OFF')+' <span class=\"status '+(data.buzzer?'red':'green')+'\"></span>';";
      html += "}).catch(err=>console.log(err));}";
      html += "setInterval(updateData, 1000);"; // Update every 1 second
      html += "updateData();"; // Initial load
      html += "</script>";

      html += "</body></html>";

      client.println("HTTP/1.1 200 OK");
      client.println("Content-type:text/html");
      client.println("Connection: close");
      client.println();
      client.println(html);
    }
    client.stop();
  }
}
