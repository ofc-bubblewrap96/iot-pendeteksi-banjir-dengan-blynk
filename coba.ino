#define BLYNK_TEMPLATE_ID "TMPL6lP5zW92Y"
#define BLYNK_TEMPLATE_NAME "deteksiBanjir"
#define BLYNK_AUTH_TOKEN "xGbtyhRE8twXFBlJBNDEhOU2iF46JmM_"

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>

#define TRIG_PIN D5
#define ECHO_PIN D6

LiquidCrystal_I2C lcd(0x3F, 16, 2);

// ===== WiFi credentials =====
char ssid[] = "coba";
char pass[] = "iot123coba";

// ===== Pengaturan smoothing =====
const int N_SAMPLES = 7;
const int MA_WINDOW = 5;
float maBuffer[MA_WINDOW];
int maIndex = 0;
bool maFilled = false;
float emaPrev = 0.0;
const float EMA_ALPHA = 0.25;

BlynkTimer timer;

// ==== Parameter tinggi maksimum wadah ====
const float MAX_TINGGI_CM = 15.0;  // tinggi wadah atau jarak sensor ke dasar air

void setup() {
  Serial.begin(9600);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");

  WiFi.begin(ssid, pass);
  Serial.print("Connecting to ");
  Serial.println(ssid);
  int retryCount = 0;

  while (WiFi.status() != WL_CONNECTED && retryCount < 20) {
    delay(500);
    Serial.print(".");
    retryCount++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Connected!");
    delay(1000);
  } else {
    Serial.println("\nWiFi Failed!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Failed!");
    delay(2000);
  }

  Blynk.config(BLYNK_AUTH_TOKEN, "sgp1.blynk.cloud", 8080);
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.connect();
  }

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready");

  timer.setInterval(1000L, sendDistanceToBlynk);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost! Reconnecting...");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Lost!");
    WiFi.begin(ssid, pass);
    delay(2000);
    return;
  }

  Blynk.run();
  timer.run();
}

// ==== Fungsi utama untuk ambil dan kirim jarak ====
void sendDistanceToBlynk() {
  float medianVal = getMedianDistance();
  if (medianVal <= 0 || medianVal > 400) {
    Serial.println("Invalid reading, skip");
    return;
  }

  // Moving Average
  maBuffer[maIndex] = medianVal;
  maIndex = (maIndex + 1) % MA_WINDOW;
  if (!maFilled && maIndex == 0) maFilled = true;

  float maSum = 0;
  int count = maFilled ? MA_WINDOW : maIndex;
  for (int i = 0; i < count; i++) maSum += maBuffer[i];
  float maVal = maSum / (count == 0 ? 1 : count);

  // Exponential Moving Average (EMA)
  float emaVal;
  if (emaPrev == 0.0) emaVal = maVal;
  else emaVal = EMA_ALPHA * maVal + (1 - EMA_ALPHA) * emaPrev;
  emaPrev = emaVal;

  // === Konversi ke tinggi air ===
  float tinggiAir = MAX_TINGGI_CM - emaVal;
  if (tinggiAir < 0) tinggiAir = 0;

  // === Tentukan status banjir ===
  String statusBanjir;
  if (tinggiAir < 2) statusBanjir = "Aman...";
  else if (tinggiAir < 5) statusBanjir = "Waspada!";
  else statusBanjir = "Banjir!!!";

  // === Debug serial ===
  Serial.print("Jarak: "); Serial.print(emaVal, 1);
  Serial.print(" cm | Tinggi Air: "); Serial.print(tinggiAir, 1);
  Serial.print(" cm | Status: "); Serial.println(statusBanjir);

  // === LCD display ===
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T.Air:");
  lcd.setCursor(7, 0);
  lcd.print(tinggiAir, 1);
  lcd.print("cm");
  lcd.setCursor(0, 1);
  lcd.print(statusBanjir);

  // === Kirim ke Blynk ===
  Blynk.virtualWrite(V0, tinggiAir);    // Grafik tinggi air
  Blynk.virtualWrite(V1, statusBanjir); // Label status banjir
}

// ==== Fungsi ambil median ====
float getMedianDistance() {
  float distances[N_SAMPLES];
  for (int i = 0; i < N_SAMPLES; i++) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    long duration = pulseIn(ECHO_PIN, HIGH, 30000UL);
    if (duration == 0) distances[i] = -1.0;
    else distances[i] = (duration * 0.0343) / 2.0;
    delay(60);
  }

  for (int i = 0; i < N_SAMPLES; i++) {
    if (distances[i] <= 0 || distances[i] > 400) distances[i] = 10000.0;
  }

  // Sort
  for (int i = 0; i < N_SAMPLES - 1; i++) {
    for (int j = i + 1; j < N_SAMPLES; j++) {
      if (distances[j] < distances[i]) {
        float temp = distances[i];
        distances[i] = distances[j];
        distances[j] = temp;
      }
    }
  }

  float median = distances[N_SAMPLES / 2];
  if (median > 1000.0) return -1.0;
  return median;
}
