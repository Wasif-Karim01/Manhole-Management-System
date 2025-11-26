/**************** Blynk IDs ****************/
#define BLYNK_TEMPLATE_ID "TMPL6Csk1pIwC"
#define BLYNK_TEMPLATE_NAME "Smart Manhole Management System"
#define BLYNK_AUTH_TOKEN "NC5uKJ_ZBET2hJ3LGabcUCkGL4ueJKGJ"
/**************** Includes *****************/
#include <Arduino.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
/*************** Wi-Fi *********************/
const char* ssid = "Wasif";
const char* pass = "wk201834";
/*************** Pins **********************/
const int GAS_PIN = 27;
const int TRIG_PIN = 4;
const int ECHO_PIN = 25; // If HC-SR04 echo is 5V, use a divider to 3.3V
const int IR_PIN = 19; // IR (cover) sensor
const int DHT_PIN = 18;
const int BUZZER_PIN = 23;
// LED pins that are OUTPUT-capable on ESP32 (avoid 34–39!)
const int ULTRASONIC_GREEN_PIN = 32;
const int ULTRASONIC_YELLOW_PIN = 33;
const int ULTRASONIC_RED_PIN = 13;
const int IR_GREEN_PIN = 26;
const int IR_RED_PIN = 12;
/*************** DHT ***********************/
#define DHTTYPE DHT11
DHT dht(DHT_PIN, DHTTYPE);
/*************** LCD (I2C) *****************/
LiquidCrystal_I2C lcd(0x27, 16, 2); // Change 0x27 to 0x3F if needed
/*************** Thresholds ****************/
const int WATER_LEVEL_THRESHOLD_CM = 5;
const float TEMP_ALERT_C = 40.0;
/*************** State *********************/
bool gasDetected = false;
bool coverPresent = true;
float waterCm = NAN, tempC = NAN, hum = NAN;
bool lcdPage = false;
/*************** Intervals (ms) ************/
const unsigned long READ_INTERVAL = 500;
const unsigned long PUSH_INTERVAL = 2000;
const unsigned long LCD_INTERVAL = 900;
unsigned long tRead = 0, tPush = 0, tLCD = 0;
/*************** Helpers *******************/
long readUltrasonicUS() {
digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
digitalWrite(TRIG_PIN, LOW);
long us = pulseIn(ECHO_PIN, HIGH, 30000UL);
if (us == 0) us = 30000UL; // timeout safety
return us;
}
float usToCm(long us) { return (us * 0.0343f) / 2.0f; }
/*************** Setup *********************/
void setup() {
Serial.begin(115200);
pinMode(GAS_PIN, INPUT);
pinMode(TRIG_PIN, OUTPUT);
pinMode(ECHO_PIN, INPUT);
pinMode(IR_PIN, INPUT);
pinMode(BUZZER_PIN, OUTPUT);
digitalWrite(BUZZER_PIN, LOW);
// LEDs
pinMode(ULTRASONIC_GREEN_PIN, OUTPUT);
pinMode(ULTRASONIC_YELLOW_PIN, OUTPUT);
pinMode(ULTRASONIC_RED_PIN, OUTPUT);
pinMode(IR_GREEN_PIN, OUTPUT);
pinMode(IR_RED_PIN, OUTPUT);
// I2C + LCD
Wire.begin(21, 22); // SDA=21, SCL=22 on ESP32
dht.begin();
lcd.init(); // use init() for most LiquidCrystal_I2C libs on ESP32
lcd.backlight();
lcd.clear();
lcd.setCursor(0, 0); lcd.print("Manhole System");
lcd.setCursor(0, 1); lcd.print("Starting...");
// Blynk
Serial.println("Connecting to Blynk...");
Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
Serial.println("Blynk init done.");
}
/*************** Loop **********************/
void loop() {
Blynk.run();
const unsigned long now = millis();
// 1) Read sensors
if (now - tRead >= READ_INTERVAL) {
tRead = now;
gasDetected = !digitalRead(GAS_PIN); // many MQ modules: LOW = gas
waterCm = usToCm(readUltrasonicUS());
tempC = dht.readTemperature();
hum = dht.readHumidity();
coverPresent = (digitalRead(IR_PIN) == LOW); // adjust if opposite
// Buzzer only for water alert
bool waterAlert = (waterCm <= WATER_LEVEL_THRESHOLD_CM);
digitalWrite(BUZZER_PIN, waterAlert ? HIGH : LOW);
// Ultrasonic LEDs: <5 red, 5–10 yellow, >10 green
if (waterCm <= 5) {
digitalWrite(ULTRASONIC_RED_PIN, HIGH);
digitalWrite(ULTRASONIC_YELLOW_PIN, LOW);
digitalWrite(ULTRASONIC_GREEN_PIN, LOW);
} else if (waterCm <= 7.5) {
digitalWrite(ULTRASONIC_RED_PIN, LOW);
digitalWrite(ULTRASONIC_YELLOW_PIN, HIGH);
digitalWrite(ULTRASONIC_GREEN_PIN, LOW);
} else {
digitalWrite(ULTRASONIC_RED_PIN, LOW);
digitalWrite(ULTRASONIC_YELLOW_PIN, LOW);
digitalWrite(ULTRASONIC_GREEN_PIN, HIGH);
}
// IR LEDs: cover open = red, else green
if (coverPresent) {
digitalWrite(IR_GREEN_PIN, HIGH);
digitalWrite(IR_RED_PIN, LOW);
} else {
digitalWrite(IR_GREEN_PIN, LOW);
digitalWrite(IR_RED_PIN, HIGH);
}
// Debug
Serial.print("[WATER] "); Serial.print(waterCm); Serial.print(" cm ");
Serial.print((waterAlert ? "(ALERT)" : "(Safe)"));
Serial.print(" | [TEMP] "); Serial.print(isnan(tempC) ? -1 : tempC);
Serial.print(" | [HUM] "); Serial.print(isnan(hum) ? -1 : hum);
Serial.print(" | [GAS] "); Serial.print(gasDetected ? "Detected" : "No");
Serial.print(" | [COVER] ");Serial.println(coverPresent ? "Closed" : "Open!!");
}
// 2) Push to Blynk
if (Blynk.connected() && (now - tPush >= PUSH_INTERVAL)) {
tPush = now;
bool waterAlert = (waterCm <= WATER_LEVEL_THRESHOLD_CM);
bool tempAlert = (!isnan(tempC) && tempC >= TEMP_ALERT_C);
String thStr = (isnan(tempC) || isnan(hum)) ? "DHT Error" : (tempAlert ? "Alert!" : "Safe");
String gasStr = gasDetected ? "Detected!!" : "Not detected";
String coverStr= coverPresent ? "Closed" : "Open!!";
String wlStr = waterAlert ? "ALERT (<5cm)" : "Safe";
if (!isnan(tempC)) Blynk.virtualWrite(V0, tempC);
if (!isnan(hum)) Blynk.virtualWrite(V1, hum);
Blynk.virtualWrite(V2, gasStr);
Blynk.virtualWrite(V3, coverStr);
Blynk.virtualWrite(V4, waterCm);
Blynk.virtualWrite(V5, wlStr);
Blynk.virtualWrite(V7, thStr);
Blynk.virtualWrite(V8, "Wasif (4878) Mehbub (5457) Jerin (4882) Tasfia (5392) Sathi (4930)");
}
// 3) LCD pages
if (now - tLCD >= LCD_INTERVAL) {
tLCD = now;
lcd.clear();
bool waterAlert = (waterCm <= WATER_LEVEL_THRESHOLD_CM);
if (!lcdPage) {
lcd.setCursor(0, 0);
lcd.print("Gas:"); lcd.print(gasDetected ? "YES" : "NO ");
lcd.print(" W:"); lcd.print((int)waterCm);
lcd.setCursor(0, 1);
lcd.print("WL:"); lcd.print(waterAlert ? "ALERT" : "Safe ");
lcd.print(" IR:"); lcd.print(coverPresent ? "OK" : "Open");
} else {
lcd.setCursor(0, 0);
if (isnan(tempC) || isnan(hum)) lcd.print("DHT read fail");
else {
lcd.print("T:"); lcd.print((int)tempC); lcd.print("C ");
lcd.print("H:"); lcd.print((int)hum); lcd.print("%");
}
lcd.setCursor(0, 1);
lcd.print("Temp:"); lcd.print((!isnan(tempC) && tempC >= TEMP_ALERT_C) ? "Alert!" : "Safe ");
}
lcdPage = !lcdPage;
}
delay(2); // keep loop responsive
}
