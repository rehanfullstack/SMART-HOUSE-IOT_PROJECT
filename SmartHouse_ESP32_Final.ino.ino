
/************************************************************
  PROJECT: SMART HOUSE - ESP32 IoT APPLIANCE CONTROLLER

  Board: ESP32 DevKit V1
  Framework: Arduino ESP32 Core 4.0.0
  Blynk Library: 1.4.0

  FEATURES:
  V1 - Room Light Control
  V2 - Fan 1 Speed Control
  V3 - Fan 2 Speed Control
  V4 - Master OFF
  V5 - WiFi Signal Strength

  HARDWARE:
  1-Channel Active LOW Relay
  L298N Motor Driver - Two DC Fans
************************************************************/


// ==========================================================
// 1. BLYNK CONFIGURATION
// ==========================================================

#define BLYNK_TEMPLATE_ID "TMPL3yxTQKkFG"
#define BLYNK_TEMPLATE_NAME "Smart House"
#define BLYNK_AUTH_TOKEN "SPqOlftSzQxptEKRkgQ4upnZnnZElyeF"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>


// ==========================================================
// 2. WIFI CONFIGURATION
// ==========================================================

char ssid[] = "IOT_PROJECT";
char pass[] = "Iot@1212";


// ==========================================================
// 3. ESP32 GPIO PIN ASSIGNMENTS
// ==========================================================

// Room Light Relay - Active LOW
#define RELAY_LIGHT_PIN 23

// L298N - Fan 1
#define FAN1_IN1 18
#define FAN1_IN2 5
#define FAN1_ENA 4

// L298N - Fan 2
#define FAN2_IN3 16
#define FAN2_IN4 17
#define FAN2_ENB 2


// ==========================================================
// 4. PWM CONFIGURATION
// ==========================================================

const uint32_t PWM_FREQ = 1000;
const uint8_t PWM_RESOLUTION = 8;

// PWM range: 0 to 255


// ==========================================================
// 5. GLOBAL VARIABLES
// ==========================================================

bool lightState = false;

int fan1Speed = 0;
int fan2Speed = 0;

BlynkTimer timer;


// ==========================================================
// 6. FUNCTION DECLARATIONS
// ==========================================================

void setFan1(int speed);
void setFan2(int speed);
void turnAllAppliancesOff();
void reportTelemetry();


// ==========================================================
// 7. FAN 1 MOTOR CONTROL
// ==========================================================

void setFan1(int speed)
{
  speed = constrain(speed, 0, 255);
  fan1Speed = speed;

  if (speed == 0)
  {
    digitalWrite(FAN1_IN1, LOW);
    digitalWrite(FAN1_IN2, LOW);

    ledcWrite(FAN1_ENA, 0);
  }
  else
  {
    digitalWrite(FAN1_IN1, HIGH);
    digitalWrite(FAN1_IN2, LOW);

    ledcWrite(FAN1_ENA, speed);
  }
}


// ==========================================================
// 8. FAN 2 MOTOR CONTROL
// ==========================================================

void setFan2(int speed)
{
  speed = constrain(speed, 0, 255);
  fan2Speed = speed;

  if (speed == 0)
  {
    digitalWrite(FAN2_IN3, LOW);
    digitalWrite(FAN2_IN4, LOW);

    ledcWrite(FAN2_ENB, 0);
  }
  else
  {
    digitalWrite(FAN2_IN3, HIGH);
    digitalWrite(FAN2_IN4, LOW);

    ledcWrite(FAN2_ENB, speed);
  }
}


// ==========================================================
// 9. MASTER OFF FUNCTION
// ==========================================================

void turnAllAppliancesOff()
{
  Serial.println();
  Serial.println("==================================");
  Serial.println("MASTER OFF ACTIVATED");
  Serial.println("Turning OFF all appliances...");
  Serial.println("==================================");

  // Turn OFF room light
  lightState = false;
  digitalWrite(RELAY_LIGHT_PIN, HIGH);

  // Stop both fans
  setFan1(0);
  setFan2(0);

  // Update Blynk dashboard
  if (Blynk.connected())
  {
    Blynk.virtualWrite(V1, 0);
    Blynk.virtualWrite(V2, 0);
    Blynk.virtualWrite(V3, 0);
    Blynk.virtualWrite(V4, 0);
  }

  Serial.println("Room Light: OFF");
  Serial.println("Fan 1: STOPPED");
  Serial.println("Fan 2: STOPPED");
  Serial.println("All appliances are OFF.");
  Serial.println();
}


// ==========================================================
// 10. BLYNK CONNECTION CALLBACK
// ==========================================================

BLYNK_CONNECTED()
{
  Serial.println();
  Serial.println("[Blynk] Cloud Connected Successfully!");

  // Keep appliances OFF after a fresh connection
  lightState = false;
  digitalWrite(RELAY_LIGHT_PIN, HIGH);

  setFan1(0);
  setFan2(0);

  // Reset dashboard controls
  Blynk.virtualWrite(V1, 0);
  Blynk.virtualWrite(V2, 0);
  Blynk.virtualWrite(V3, 0);
  Blynk.virtualWrite(V4, 0);
}


// ==========================================================
// 11. V1 - ROOM LIGHT CONTROL
// ==========================================================

BLYNK_WRITE(V1)
{
  int value = param.asInt();

  lightState = (value == 1);

  // Active LOW relay
  digitalWrite(RELAY_LIGHT_PIN,
               lightState ? LOW : HIGH);

  Serial.print("[Blynk] Room Light: ");

  Serial.println(lightState ? "ON" : "OFF");
}


// ==========================================================
// 12. V2 - FAN 1 SPEED CONTROL
// ==========================================================

BLYNK_WRITE(V2)
{
  int value = param.asInt();

  setFan1(value);

  Serial.print("[Blynk] Fan 1 Speed: ");
  Serial.println(fan1Speed);
}


// ==========================================================
// 13. V3 - FAN 2 SPEED CONTROL
// ==========================================================

BLYNK_WRITE(V3)
{
  int value = param.asInt();

  setFan2(value);

  Serial.print("[Blynk] Fan 2 Speed: ");
  Serial.println(fan2Speed);
}


// ==========================================================
// 14. V4 - MASTER OFF CONTROL
// ==========================================================

BLYNK_WRITE(V4)
{
  int value = param.asInt();

  if (value == 1)
  {
    turnAllAppliancesOff();
  }
}


// ==========================================================
// 15. V5 - WIFI SIGNAL TELEMETRY
// ==========================================================

void reportTelemetry()
{
  if (Blynk.connected() && WiFi.status() == WL_CONNECTED)
  {
    int rssi = WiFi.RSSI();

    Blynk.virtualWrite(V5, rssi);

    Serial.print("[Telemetry] WiFi Signal: ");
    Serial.print(rssi);
    Serial.println(" dBm");
  }
}


// ==========================================================
// 16. SETUP
// ==========================================================

void setup()
{
  Serial.begin(115200);

  delay(200);

  Serial.println();
  Serial.println("==========================================");
  Serial.println("       SMART HOUSE ESP32 IOT HUB          ");
  Serial.println("==========================================");

  // Initialize relay
  pinMode(RELAY_LIGHT_PIN, OUTPUT);
  digitalWrite(RELAY_LIGHT_PIN, HIGH);

  // Initialize fan direction pins
  pinMode(FAN1_IN1, OUTPUT);
  pinMode(FAN1_IN2, OUTPUT);

  pinMode(FAN2_IN3, OUTPUT);
  pinMode(FAN2_IN4, OUTPUT);

  // Set safe initial direction states
  digitalWrite(FAN1_IN1, LOW);
  digitalWrite(FAN1_IN2, LOW);

  digitalWrite(FAN2_IN3, LOW);
  digitalWrite(FAN2_IN4, LOW);

  // Configure PWM using ESP32 Core 3.x / 4.x API
  bool fan1PWMReady =
      ledcAttach(FAN1_ENA, PWM_FREQ, PWM_RESOLUTION);

  bool fan2PWMReady =
      ledcAttach(FAN2_ENB, PWM_FREQ, PWM_RESOLUTION);

  if (!fan1PWMReady || !fan2PWMReady)
  {
    Serial.println("ERROR: PWM initialization failed!");
    Serial.println("Check ESP32 PWM pin configuration.");

    while (true)
    {
      delay(1000);
    }
  }

  // Ensure both fans start stopped
  setFan1(0);
  setFan2(0);

  Serial.println("[SYSTEM] GPIO initialized.");
  Serial.println("[SYSTEM] Both fans stopped.");
  Serial.println("[SYSTEM] Room light OFF.");

  // Connect to Blynk Cloud
  Serial.println("[SYSTEM] Connecting to Blynk Cloud...");

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // Send WiFi signal strength every 10 seconds
  timer.setInterval(10000L, reportTelemetry);

  Serial.println("[SYSTEM] Smart House ESP32 Ready!");
}


// ==========================================================
// 17. MAIN LOOP
// ==========================================================

void loop()
{
  Blynk.run();

  timer.run();
}
