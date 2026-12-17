/*
  SlopeGuard - Low-cost Landslide Risk Monitoring & Early Warning System
  Board: ESP32 Dev Module (30-pin)
  Sensors: FC-28 soil moisture, rain sensor, MPU6050
  Alert: Active buzzer + ntfy push notification

  IMPORTANT:
  1. Enter your Wi-Fi name and password below before uploading.
  2. Change the ntfy topic if you want a private topic. Keep the same topic
     in the ntfy app/device that receives alerts.
  3. Calibrate SOIL_WET_THRESHOLD and RAIN_WET_THRESHOLD for your sensors.
  4. MPU6050 angle baseline is measured at startup. Keep the board still
     and in its normal position while it starts.
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <math.h>

// ---------- Wi-Fi and notification settings ----------
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* NTFY_TOPIC    = "landslide-team-7391";
const char* NTFY_URL      = "https://ntfy.sh/";

// ---------- ESP32 pin connections ----------
const int SOIL_PIN   = 34;  // FC-28 analog output
const int RAIN_PIN   = 35;  // Rain sensor analog output
const int BUZZER_PIN = 25;  // Active buzzer module signal pin
const int SDA_PIN    = 21;  // MPU6050 SDA
const int SCL_PIN    = 22;  // MPU6050 SCL

// ---------- Risk thresholds (calibrate for your modules) ----------
// FC-28 commonly gives a LOWER ADC value when soil is wetter.
const int SOIL_WET_THRESHOLD = 2000;
// Rain sensor commonly gives a LOWER ADC value when rain/water is detected.
const int RAIN_WET_THRESHOLD = 2500;
const float TILT_THRESHOLD_DEG = 8.0;

// ---------- Timing ----------
const unsigned long SENSOR_INTERVAL_MS = 1000;
const unsigned long NOTIFICATION_COOLDOWN_MS = 60000;
const unsigned long BUZZER_CYCLE_MS = 1000;
const unsigned long BUZZER_ON_MS = 250;

// ---------- MPU6050 ----------
const byte MPU_ADDR = 0x68;
float baseAngle = 0.0;
bool mpuWorking = false;

// ---------- Runtime state ----------
unsigned long lastSensorRead = 0;
unsigned long lastNotification = 0;
unsigned long buzzerCycleStart = 0;
bool previousRisk = false;

int soilValue = 0;
int rainValue = 0;
float tiltAngle = 0.0;
bool soilWet = false;
bool rainDetected = false;
bool tiltDetected = false;
bool riskDetected = false;

bool writeMpuRegister(byte reg, byte value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMpuAcceleration(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B); // ACCEL_XOUT_H
  if (Wire.endTransmission(false) != 0) return false;

  if (Wire.requestFrom((int)MPU_ADDR, 6, true) != 6) return false;

  int16_t rawX = (Wire.read() << 8) | Wire.read();
  int16_t rawY = (Wire.read() << 8) | Wire.read();
  int16_t rawZ = (Wire.read() << 8) | Wire.read();

  // MPU6050 default accelerometer range: +/-2g
  ax = rawX / 16384.0;
  ay = rawY / 16384.0;
  az = rawZ / 16384.0;
  return true;
}

float calculateAngle(float ax, float az) {
  return atan2(ax, az) * 180.0 / PI;
}

void calibrateMpu() {
  Serial.println("Keep the MPU6050 still: calibrating baseline...");
  float total = 0.0;
  int samples = 0;

  for (int i = 0; i < 100; i++) {
    float ax, ay, az;
    if (readMpuAcceleration(ax, ay, az)) {
      total += calculateAngle(ax, az);
      samples++;
    }
    delay(20);
  }

  if (samples > 0) {
    baseAngle = total / samples;
    mpuWorking = true;
    Serial.print("MPU6050 baseline angle: ");
    Serial.println(baseAngle);
  } else {
    mpuWorking = false;
    Serial.println("MPU6050 read failed. Tilt monitoring disabled.");
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Connecting to Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
    delay(300);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi connected.");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWi-Fi connection failed. Local monitoring will continue.");
  }
}

void sendNotification(const String &message) {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  String url = String(NTFY_URL) + NTFY_TOPIC;

  if (http.begin(url)) {
    http.addHeader("Content-Type", "text/plain; charset=utf-8");
    http.addHeader("Title", "SlopeGuard Landslide Alert");
    http.addHeader("Priority", "high");

    int responseCode = http.POST(message);
    Serial.print("ntfy response code: ");
    Serial.println(responseCode);
    http.end();
  }
}

void updateSensors() {
  soilValue = analogRead(SOIL_PIN);
  rainValue = analogRead(RAIN_PIN);

  soilWet = soilValue <= SOIL_WET_THRESHOLD;
  rainDetected = rainValue <= RAIN_WET_THRESHOLD;

  tiltDetected = false;
  if (mpuWorking) {
    float ax, ay, az;
    if (readMpuAcceleration(ax, ay, az)) {
      float currentAngle = calculateAngle(ax, az);
      tiltAngle = fabs(currentAngle - baseAngle);
      if (tiltAngle > 180.0) tiltAngle = 360.0 - tiltAngle;
      tiltDetected = tiltAngle >= TILT_THRESHOLD_DEG;
    }
  }

  riskDetected = soilWet || rainDetected || tiltDetected;
}

String makeStatusMessage() {
  String message = "SlopeGuard warning: possible landslide-risk conditions detected.\n";
  message += "Soil ADC: " + String(soilValue);
  message += soilWet ? " (wet threshold reached)\n" : " (below wet-risk condition)\n";
  message += "Rain ADC: " + String(rainValue);
  message += rainDetected ? " (rain detected)\n" : " (no rain detected)\n";
  message += "Tilt change: " + String(tiltAngle, 1) + " degrees";
  message += tiltDetected ? " (threshold reached)\n" : "\n";
  message += "This is an experimental prototype. Verify conditions before taking action.";
  return message;
}

void controlBuzzer() {
  if (!riskDetected) {
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }

  unsigned long now = millis();
  if (now - buzzerCycleStart >= BUZZER_CYCLE_MS) {
    buzzerCycleStart = now;
  }

  bool buzzerOn = (now - buzzerCycleStart) < BUZZER_ON_MS;
  digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  analogReadResolution(12); // ESP32 ADC: 0 to 4095
  Wire.begin(SDA_PIN, SCL_PIN);

  if (writeMpuRegister(0x6B, 0x00)) { // Wake up MPU6050
    delay(100);
    calibrateMpu();
  } else {
    Serial.println("MPU6050 not found at address 0x68.");
    mpuWorking = false;
  }

  connectWiFi();
  Serial.println("SlopeGuard started.");
}

void loop() {
  unsigned long now = millis();

  if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = now;
    updateSensors();

    Serial.println("--------------------------------");
    Serial.print("Soil ADC: "); Serial.println(soilValue);
    Serial.print("Rain ADC: "); Serial.println(rainValue);
    Serial.print("Tilt change: "); Serial.print(tiltAngle); Serial.println(" deg");
    Serial.println(riskDetected ? "STATUS: WARNING" : "STATUS: NORMAL");

    if (riskDetected && (!previousRisk ||
        now - lastNotification >= NOTIFICATION_COOLDOWN_MS)) {
      sendNotification(makeStatusMessage());
      lastNotification = millis();
    }

    previousRisk = riskDetected;
  }

  controlBuzzer();

  // Retry Wi-Fi periodically; monitoring and buzzer work without Wi-Fi.
  static unsigned long lastWiFiCheck = 0;
  if (WiFi.status() != WL_CONNECTED && now - lastWiFiCheck >= 15000) {
    lastWiFiCheck = now;
    connectWiFi();
  }
}
