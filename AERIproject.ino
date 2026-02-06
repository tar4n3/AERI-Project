#include <M5Unified.h> 
#include <ESP32Servo.h>     
#include <Wire.h>           
#include <DHT.h>            
#include <Adafruit_SGP30.h> 
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>    
#include <Preferences.h>    

// --- WIFI & API SETTINGS ---
const char* ssid = "iPhone Cate";
const char* password = "ciaociao";
const char* weatherApiUrl = "http://api.openweathermap.org/data/2.5/weather?q=Milan,IT&appid=9f714dae2344a02f283b5514e3e9044d&units=metric";

// --- PIN DEFINITIONS ---
#define SERVO_PIN 27     
#define DHT_PIN 26       
#define DHT_TYPE DHT22
#define LEFT_PADDING 60 

// --- OBJECTS ---
Servo myservo;
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_SGP30 sgp;
Preferences preferences;

// --- SENSOR DATA (LOCAL) ---
float temperature = 0;
float humidity = 0;
uint16_t eco2 = 400;
uint16_t tvoc = 0;
int airQualityScore = 0; 
int currentAngle = 85; // Starting at the new "Normal" center
int targetAngle = 85;
bool sgpAvailable = false;
bool servoOverride = false; 

// --- WEATHER DATA (API) ---
float weatherTemp = 0;
int weatherHumid = 0;
String weatherDesc = "N/A";

// --- SYNC VARIABLE ---
bool showApiMode = false; 

// --- MODES ---
enum { AUTO_MODE, DHT_MODE, SGP_MODE } controlMode = AUTO_MODE; 

// --- TIMING ---
unsigned long lastRead = 0;
unsigned long lastWeatherUpdate = 0;
unsigned long lastBaselineSave = 0;
const unsigned long sensorInterval = 2500; 
const unsigned long weatherInterval = 10000; // Updated to 10s for ProtoPie testing
const unsigned long baselineSaveInterval = 3600000; 

// --- FUNCTION PROTOTYPES ---
void readSensors();
void calculateAirQualityScore();
void updateServoPosition();
void updateDisplay();
void sendDataToSerial();
void handleSerialInput();
void fetchWeather();
void saveSGP30Baseline();
void loadSGP30Baseline();
uint32_t getAbsoluteHumidity(float temp, float hum);
void drawIcons(int x, int y, int type, uint16_t color);

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  
  M5.Display.setRotation(3); 
  M5.Display.fillScreen(BLACK);
  
  Serial.begin(115200);
  
  M5.Display.setTextColor(WHITE);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(10, 10);
  M5.Display.println("Connecting WiFi...");

  WiFi.begin(ssid, password);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 15) {
    delay(500);
    M5.Display.print(".");
    retry++;
  }
  
  myservo.attach(SERVO_PIN); 
  myservo.write(currentAngle); 

  dht.begin();
  Wire.begin(21, 22);
  if (sgp.begin()) {
    sgpAvailable = true;
    loadSGP30Baseline();
  }

  fetchWeather();
  delay(1000);
  M5.Display.fillScreen(BLACK);
}

void loop() {
  M5.update();
  handleSerialInput();
  
  if (millis() - lastWeatherUpdate >= weatherInterval) {
    lastWeatherUpdate = millis();
    fetchWeather();
  }

  if (millis() - lastRead >= sensorInterval) {
    lastRead = millis();
    readSensors();
    calculateAirQualityScore();
    updateServoPosition();
    updateDisplay();
    sendDataToSerial(); 
  }
  
  if (sgpAvailable && millis() - lastBaselineSave >= baselineSaveInterval) {
    lastBaselineSave = millis();
    saveSGP30Baseline();
  }

  if (currentAngle != targetAngle) {
    if (currentAngle < targetAngle) currentAngle++;
    else currentAngle--;
    myservo.write(currentAngle);
    delay(15); 
  }
}

void updateDisplay() {
  M5.Display.startWrite();
  M5.Display.fillScreen(BLACK);
  M5.Display.setTextSize(2.0); 

  int y_offset = 30; 
  int line_space = 35; 

  if (showApiMode) {
    M5.Display.setTextColor(CYAN);
    M5.Display.setCursor(LEFT_PADDING, y_offset);
    M5.Display.print("Outside: MILAN ");
    
    y_offset += line_space + 10;
    uint16_t tColor = (weatherTemp < 12.0 || weatherTemp > 30.0) ? RED : YELLOW;
    M5.Display.setTextColor(tColor);
    M5.Display.setCursor(LEFT_PADDING, y_offset);
    M5.Display.printf("Out Temp: %.1f C", weatherTemp);
    
    y_offset += line_space;
    M5.Display.setTextColor(BLUE);
    M5.Display.setCursor(LEFT_PADDING, y_offset);
    M5.Display.printf("Out Hum: %d %%", weatherHumid);
    
    y_offset += line_space;
    M5.Display.setTextColor(WHITE);
    M5.Display.setCursor(LEFT_PADDING, y_offset);
    M5.Display.printf("Desc: %s", weatherDesc.c_str());

  } else {
    uint16_t tColor = (temperature < 12.0 || temperature > 30.0) ? RED : YELLOW;
    drawIcons(LEFT_PADDING, y_offset, 0, tColor);
    M5.Display.setTextColor(tColor);
    M5.Display.setCursor(LEFT_PADDING + 30, y_offset); 
    M5.Display.printf("Temp: %.1f C", temperature);

    y_offset += line_space;
    drawIcons(LEFT_PADDING, y_offset, 1, CYAN);
    M5.Display.setTextColor(CYAN);
    M5.Display.setCursor(LEFT_PADDING + 30, y_offset);
    M5.Display.printf("Humid: %.1f %%", humidity);

    y_offset += line_space;
    drawIcons(LEFT_PADDING, y_offset, 2, GREEN);
    M5.Display.setTextColor(GREEN);
    M5.Display.setCursor(LEFT_PADDING + 30, y_offset);
    M5.Display.printf("eCO2: %u ppm", eco2);

    y_offset += line_space;
    drawIcons(LEFT_PADDING, y_offset, 3, WHITE);
    M5.Display.setTextColor(WHITE);
    M5.Display.setCursor(LEFT_PADDING + 30, y_offset);
    M5.Display.printf("TVOC: %u ppb", tvoc);

    y_offset += 30;
    M5.Display.drawLine(LEFT_PADDING, y_offset, 280, y_offset, WHITE);

    y_offset += 15;
    M5.Display.setTextSize(3.2); 
    M5.Display.setCursor(LEFT_PADDING + 10, y_offset);
    
    if (temperature < 12.0 || temperature > 30.0 || airQualityScore >= 60) {
       M5.Display.setTextColor(RED);
       M5.Display.print("POOR");
    } else if (airQualityScore < 30) {
       M5.Display.setTextColor(GREEN);
       M5.Display.print("PERFECT");
    } else {
       M5.Display.setTextColor(YELLOW);
       M5.Display.print("NORMAL");
    }
  }
  M5.Display.endWrite();
}

void handleSerialInput() {
  while (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim(); 
    
    if (command == "X" || command == "x") {
      M5.Display.fillScreen(BLACK);
      M5.Display.setCursor(40, 100);
      M5.Display.setTextColor(RED);
      M5.Display.println("SHUTTING DOWN...");
      delay(2000);
      M5.Power.powerOff();
    }
    else if (command == "SHOW_SENSORS") {
      showApiMode = false;
      servoOverride = false;
      updateDisplay(); 
    } else if (command == "SHOW_API") {
      showApiMode = true;
      servoOverride = false;
      updateDisplay(); 
    } 
    else if (command.startsWith("SERVO|")) {
      int angle = command.substring(6).toInt();
      if (angle >= 0 && angle <= 180) {
        targetAngle = angle;
        servoOverride = true; 
      }
    }
  }
}

void readSensors() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    humidity = h;
    temperature = t;
  }
  if (sgpAvailable) {
    sgp.setHumidity(getAbsoluteHumidity(temperature, humidity));
    if (sgp.IAQmeasure()) {
      eco2 = sgp.eCO2;
      tvoc = sgp.TVOC;
    }
  }
}

void calculateAirQualityScore() {
  int co2Part = map(constrain(eco2, 400, 2000), 400, 2000, 0, 50);
  int humPart = map(constrain(humidity, 30, 90), 30, 90, 0, 50);
  airQualityScore = co2Part + humPart;
}

// --- SERVO LOGIC FOR SMALLER ROTATION ---
void updateServoPosition() {
  if (servoOverride) return; 
  float currentTemp = showApiMode ? weatherTemp : temperature; 
  
  if (currentTemp < 12.0 || currentTemp > 30.0 || airQualityScore >= 60) {
    targetAngle = 110; // Reduced from 133
  } 
  else if (airQualityScore < 30) {
    targetAngle = 60; // Increased from 35
  } 
  else {
    targetAngle = 85; // Center point
  }
}

void sendDataToSerial() {
  Serial.print("Room_tem||");
  Serial.println(temperature);
  delay(100);
  Serial.print("Room_Hum||");
  Serial.println(humidity);
  delay(100);
}

// --- UPDATED: SENDS WEATHER DATA TO SERIAL AUTOMATICALLY ---
void fetchWeather() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClient client;
    HTTPClient http;
    http.begin(client, weatherApiUrl);
    int httpCode = http.GET();
    if (httpCode == 200) {
      String payload = http.getString();
      StaticJsonDocument<1024> doc;
      deserializeJson(doc, payload);
      weatherTemp = doc["main"]["temp"];
      weatherHumid = doc["main"]["humidity"];
      weatherDesc = doc["weather"][0]["description"].as<String>();

      // Send to ProtoPie immediately via Serial
      Serial.print("Out_Temp||");
      Serial.println(weatherTemp);
      delay(100);
      Serial.print("Out_Hum||");
      Serial.println(weatherHumid);
      delay(100);
      Serial.print("Out_Desc||");
      Serial.println(weatherDesc);
      delay(100);
      
    }
    http.end();
  }
}

void saveSGP30Baseline() {
  uint16_t eco2_base, tvoc_base;
  if (sgp.getIAQBaseline(&eco2_base, &tvoc_base)) {
    preferences.begin("sgp30", false);
    preferences.putUInt("eco2", eco2_base);
    preferences.putUInt("tvoc", tvoc_base);
    preferences.end();
  }
}

void loadSGP30Baseline() {
  preferences.begin("sgp30", true);
  uint16_t eco2_base = preferences.getUInt("eco2", 0);
  uint16_t tvoc_base = preferences.getUInt("tvoc", 0);
  preferences.end();
  if (eco2_base != 0) sgp.setIAQBaseline(eco2_base, tvoc_base);
}

uint32_t getAbsoluteHumidity(float temp, float hum) {
  double waterVaporDensity = 216.7 * ((hum / 100.0) * 6.112 * exp((17.62 * temp) / (243.12 + temp)) / (273.15 + temp));
  return (uint32_t)(1000.0 * waterVaporDensity);
}

void drawIcons(int x, int y, int type, uint16_t color) {
  switch(type) {
    case 0: M5.Display.drawCircle(x+8, y+8, 5, color); break; 
    case 1: M5.Display.drawTriangle(x+8, y, x, y+10, x+16, y+10, color); break; 
    case 2: M5.Display.drawRect(x+4, y+4, 10, 10, color); break; 
    case 3: M5.Display.drawCircle(x+8, y+8, 4, color); M5.Display.drawCircle(x+8, y+8, 7, color); break; 
  }
}
