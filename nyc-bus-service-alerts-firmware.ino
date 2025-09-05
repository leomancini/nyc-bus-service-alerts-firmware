#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <hd44780.h>                      
#include <hd44780ioClass/hd44780_I2Cexp.h>

// ==== LCD WIRING to ESP8266 via I2C ====
// LCD VCC → 3V3
// LCD GND → GND
// LCD SDA → D2
// LCD SCL → D1

const char* ssid = "";
const char* password = "";
const char* baseURL = "http://nyc-bus-service-alerts-api.noshado.ws/summaries";
const char* apiKey = "";
const int maxCharacters = 20;
const int maxStrings = 100;
const int maxDuration = 30;

hd44780_I2Cexp lcd;

const int LCD_COLS = 20;
const int LCD_ROWS = 4;

#define MAX_PAGES 100
String pages[MAX_PAGES][4]; 
int totalPages = 0;
int currentPage = 0;

unsigned long lastPageSwitch   = 0;
const unsigned long pageInterval = 10000; // 10 seconds

unsigned long lastFetch       = 0;
const unsigned long fetchInterval = 15UL * 60UL * 1000UL; // 15 minutes

String apiURL;

void setup() {
  Serial.begin(115200);

  apiURL = String(baseURL) + "?apiKey=" + apiKey +
           "&maxCharacters=" + String(maxCharacters) +
           "&maxStrings="    + String(maxStrings) +
           "&maxDuration="   + String(maxDuration);

  int status = lcd.begin(LCD_COLS, LCD_ROWS);
  if (status) {
    Serial.print("LCD init failed, status: ");
    Serial.println(status);
    while(1);
  }
  lcd.clear();
  lcd.print("Connecting...");

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  lcd.clear();
  lcd.print("Connected!");
  delay(1000);

  fetchData();
  lastFetch = millis();
}

void loop() {
  unsigned long now = millis();

  if (now - lastPageSwitch > pageInterval) {
    lastPageSwitch = now;
    showNextPage();
  }

  if (now - lastFetch > fetchInterval) {
    lastFetch = now;
    fetchData();
  }
}

void fetchData() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Reconnecting...");
    WiFi.begin(ssid, password);
    return;
  }

  WiFiClient client;
  HTTPClient http;
  http.begin(client, apiURL);
  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    Serial.println("API response received.");

    DynamicJsonDocument doc(16 * 1024);
    DeserializationError error = deserializeJson(doc, payload);

    if (!error) {
      JsonArray summaries = doc["summaries"].as<JsonArray>();
      totalPages = min((int)summaries.size(), MAX_PAGES);

      for (int i = 0; i < totalPages; i++) {
        JsonArray page = summaries[i];
        for (int row = 0; row < LCD_ROWS; row++) {
          pages[i][row] = page[row].as<String>();
          pages[i][row].replace("\n", " ");
        }
      }
      currentPage = 0;
      Serial.printf("Loaded %d pages\n", totalPages);
    } else {
      Serial.print("JSON parse error: ");
      Serial.println(error.c_str());
    }
  } else {
    Serial.printf("HTTP error: %d\n", httpCode);
  }
  http.end();
}

void showNextPage() {
  if (totalPages == 0) {
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("No data available");
    return;
  }

  lcd.clear();
  for (int row = 0; row < LCD_ROWS; row++) {
    lcd.setCursor(0, row);
    String line = pages[currentPage][row];
    
    lcd.print(line);

    if (line.length() < LCD_COLS) {
      for (int i = line.length(); i < LCD_COLS; i++) {
        lcd.print(' ');
      }
    }
  }

  Serial.printf("Displayed page %d\n", currentPage);

  currentPage++;
  if (currentPage >= totalPages) {
    currentPage = 0;
  }
}
