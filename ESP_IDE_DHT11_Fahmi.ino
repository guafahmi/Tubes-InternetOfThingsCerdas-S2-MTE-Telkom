#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ESP32Time.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- KONFIGURASI WIFI & API ---
const String ssid = "Persada03";
const String pass = "Persada003";
const String device_name = "IoT_Cerdas";
const String api_post = "https://fahmitubesiot.pythonanywhere.com/api/post/data";
const String api_time = "https://fahmitubesiot.pythonanywhere.com/api/time";

// --- KONFIGURASI PIN ---
#define DHTPIN 14 
#define DHTTYPE DHT11
#define SDA_PIN 32
#define SCL_PIN 33

DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);
ESP32Time rtc(0);

float suhu, predSuhu;
int kelembapan, predHum;
int currentSlide = 1;
unsigned long lastSlideSwitch = 0;
bool isBlinkVisible = true;

void syncTime() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  if (https.begin(client, api_time)) {
    if (https.GET() == 200) {
      String p = https.getString();
      int idx = p.indexOf("\"datetime\":") + 12;
      String dt = p.substring(idx, idx + 19);
      rtc.setTime(dt.substring(17,19).toInt(), dt.substring(14,16).toInt(), dt.substring(11,13).toInt(), dt.substring(8,10).toInt(), dt.substring(5,7).toInt(), dt.substring(0,4).toInt());
    }
    https.end();
  }
}

void sendData() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  String json = "{\"device\":\"" + device_name + "\",\"suhu\":\"" + String(suhu) + "\",\"kelembapan\":\"" + String(kelembapan) + "\",\"created_at\":\"" + rtc.getTime("%Y-%m-%d %H:%M:%S") + "\"}";
  if (https.begin(client, api_post)) {
    https.addHeader("Content-Type", "application/json");
    https.POST(json);
    https.end();
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  dht.begin();
  lcd.begin();
  lcd.backlight();
  WiFi.begin(ssid.c_str(), pass.c_str());
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. Logika Perpindahan Slide (3 Slide)
  if (currentSlide == 1 && currentMillis - lastSlideSwitch >= 5000) {
    currentSlide = 2;
    lastSlideSwitch = currentMillis;
    lcd.clear();
  } 
  else if (currentSlide == 2 && currentMillis - lastSlideSwitch >= 5000) {
    currentSlide = 3;
    lastSlideSwitch = currentMillis;
    lcd.clear();
  }
  else if (currentSlide == 3 && currentMillis - lastSlideSwitch >= 5000) {
    currentSlide = 1;
    lastSlideSwitch = currentMillis;
    lcd.clear();
  }

  // 2. Sinkronisasi Waktu
  if (WiFi.status() == WL_CONNECTED && rtc.getYear() < 2025) syncTime();

  // 3. Baca Sensor & Hitung Prediksi (Persamaan Matematis)
  static unsigned long lastSensorRead = 0;
  if (currentMillis - lastSensorRead >= 2000) {
    suhu = dht.readTemperature();
    kelembapan = (int)dht.readHumidity();
    
    // --- IMPLEMENTASI PERSAMAAN PREDIKSI 1 JAM ---
    if(!isnan(suhu) && !isnan(kelembapan)){
      predSuhu = (0.5190 * suhu) - (0.0015 * (float)kelembapan) + 12.9419;
      predHum  = (1.8411 * suhu) + (0.8197 * (float)kelembapan) - 35.8662;
    }
    
    lastSensorRead = currentMillis;
  }

  // 4. Tampilan LCD
  if (currentSlide == 1) {
    // SLIDE 1: Data Real-time
    lcd.setCursor(0, 0);
    lcd.print("Suhu: "); lcd.print(suhu, 1); lcd.print(" C  ");
    lcd.setCursor(0, 1);
    lcd.print("Hum : "); lcd.print(kelembapan); lcd.print(" %   ");
  } 
  else if (currentSlide == 2) {
    // SLIDE 2: Prediksi 1 Jam Depan
    lcd.setCursor(0, 0);
    lcd.print("LSTM 1 Jam >:");
    lcd.setCursor(0, 1);
    lcd.print("T:"); lcd.print(predSuhu, 1); lcd.print("C H:"); lcd.print(predHum); lcd.print("%  ");
  }
  else {
    // SLIDE 3: Status WiFi
    lcd.setCursor(0, 0);
    lcd.print("Status Jaringan:");
    lcd.setCursor(0, 1);
    if (WiFi.status() == WL_CONNECTED) {
      lcd.print("   CONNECTED    ");
    } else {
      lcd.print("    OFFLINE     ");
    }
  }

  // 5. Kirim Data Cloud tiap 2 menit
  if (WiFi.status() == WL_CONNECTED && rtc.getSecond() == 0 && rtc.getMinute() % 2 == 0 && rtc.getMillis() < 500) {
    sendData();
    delay(1000);
  }
}