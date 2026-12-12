
/*
  ==========================================================
             SMART HOUSE - ARDUINO UNO
             AUTONOMOUS SAFETY & MOTOR CONTROL
  ==========================================================

  FUNCTIONS:
  1. MQ-2 Gas Detection + Buzzer
  2. YL-83 Rain Detection + Automatic Roof
  3. HC-SR04 Vehicle Detection
  4. Automatic Gate
  5. Automatic Garage Shutter

  Board: Arduino UNO
  Motor Driver: L298N
  No external libraries required.
*/

// ==========================================================
// 1. PIN CONFIGURATION - KEEP REFERENCE PIN MAPPING
// ==========================================================

// Rain sensor
const int RAIN_SENSOR = 2;

// Gas sensor
const int GAS_SENSOR = A3;

// Buzzer
const int BUZZER_PIN = 4;

// Ultrasonic sensor
const int TRIG_PIN = 6;
const int ECHO_PIN = 11;

// L298N DRIVER 1 - GATE
const int GATE_ENA = 5;
const int GATE_IN1 = 7;
const int GATE_IN2 = 8;

// L298N DRIVER 1 - GARAGE SHUTTER
const int SHUTTER_ENB = 9;
const int SHUTTER_IN3 = 10;
const int SHUTTER_IN4 = 12;

// L298N DRIVER 2 - RAIN ROOF
const int RAIN_ENA = 3;
const int RAIN_IN1 = A0;
const int RAIN_IN2 = A1;


// ==========================================================
// 2. SPEED SETTINGS
// ==========================================================

const int RAIN_SPEED = 50;
const int GATE_SPEED = 160;
const int SHUTTER_SPEED = 100;


// ==========================================================
// 3. MOTOR TIMINGS
// ==========================================================

const unsigned long RAIN_MOVE_TIME = 1500;

const unsigned long RAIN_CONFIRM_TIME = 2000;

const unsigned long GATE_MOVE_TIME = 1000;

const unsigned long SHUTTER_MOVE_TIME = 3500;

const unsigned long STAY_OPEN_TIME = 4000;

const unsigned long GATE_SEQUENCE_LOCKOUT = 3000;


// ==========================================================
// 4. SENSOR SETTINGS
// ==========================================================

const float DETECT_DISTANCE = 15.0;

const int REQUIRED_DETECTIONS = 3;

const unsigned long ULTRASONIC_INTERVAL = 100;


// ==========================================================
// 5. MOTOR DIRECTION SETTINGS
// ==========================================================

// Direction 1 = IN1 HIGH, IN2 LOW
// Direction -1 = IN1 LOW, IN2 HIGH
//
// These are initial direction assumptions.
// If a motor moves in the opposite direction during
// supervised testing, change its corresponding setting.

const int GATE_OPEN_DIRECTION = 1;
const int GATE_CLOSE_DIRECTION = -1;

const int SHUTTER_OPEN_DIRECTION = 1;
const int SHUTTER_CLOSE_DIRECTION = -1;

const int ROOF_CLOSE_DIRECTION = 1;
const int ROOF_OPEN_DIRECTION = -1;


// ==========================================================
// 6. SYSTEM VARIABLES
// ==========================================================

bool gasDetected = false;

// Assumes roof starts in the open position.
bool roofClosed = false;

// Rain sensor debounce
bool rainCandidateWet = false;
bool rainStableWet = false;

unsigned long rainCandidateSince = 0;

// Rain motor control
bool rainMotorRunning = false;
unsigned long rainMotorStart = 0;
bool roofMovingClosed = false;

// Ultrasonic detection
unsigned long lastUltrasonicRead = 0;
int vehicleDetectionCount = 0;

// Gate sequence
enum GateState {
  GATE_IDLE,
  GATE_OPENING,
  WAIT_BEFORE_SHUTTER,
  SHUTTER_OPENING,
  VEHICLE_STAYING,
  SHUTTER_CLOSING,
  WAIT_BEFORE_GATE_CLOSE,
  GATE_CLOSING,
  GATE_LOCKOUT
};

GateState gateState = GATE_IDLE;

unsigned long gateStateStart = 0;
unsigned long lastGateSequenceEnd = 0;


// ==========================================================
// 7. MOTOR CONTROL FUNCTIONS
// ==========================================================

void controlMotor(
  int enablePin,
  int input1,
  int input2,
  int speedValue,
  int direction
) {

  if (direction == 1) {
    digitalWrite(input1, HIGH);
    digitalWrite(input2, LOW);
  }
  else if (direction == -1) {
    digitalWrite(input1, LOW);
    digitalWrite(input2, HIGH);
  }

  analogWrite(enablePin, constrain(speedValue, 0, 255));
}


void stopMotor(int enablePin, int input1, int input2) {

  analogWrite(enablePin, 0);

  digitalWrite(input1, LOW);
  digitalWrite(input2, LOW);
}


// Gate motor
void gateOpen() {
  Serial.println("[GATE] Opening");

  controlMotor(
    GATE_ENA, GATE_IN1, GATE_IN2,
    GATE_SPEED, GATE_OPEN_DIRECTION
  );
}

void gateClose() {
  Serial.println("[GATE] Closing");

  controlMotor(
    GATE_ENA, GATE_IN1, GATE_IN2,
    GATE_SPEED, GATE_CLOSE_DIRECTION
  );
}

void stopGate() {
  stopMotor(GATE_ENA, GATE_IN1, GATE_IN2);
}


// Shutter motor
void shutterOpen() {
  Serial.println("[SHUTTER] Opening");

  controlMotor(
    SHUTTER_ENB, SHUTTER_IN3, SHUTTER_IN4,
    SHUTTER_SPEED, SHUTTER_OPEN_DIRECTION
  );
}

void shutterClose() {
  Serial.println("[SHUTTER] Closing");

  controlMotor(
    SHUTTER_ENB, SHUTTER_IN3, SHUTTER_IN4,
    SHUTTER_SPEED, SHUTTER_CLOSE_DIRECTION
  );
}

void stopShutter() {
  stopMotor(SHUTTER_ENB, SHUTTER_IN3, SHUTTER_IN4);
}


// Rain roof motor
void roofClose() {
  Serial.println("[RAIN] Closing roof");

  controlMotor(
    RAIN_ENA, RAIN_IN1, RAIN_IN2,
    RAIN_SPEED, ROOF_CLOSE_DIRECTION
  );
}

void roofOpen() {
  Serial.println("[RAIN] Opening roof");

  controlMotor(
    RAIN_ENA, RAIN_IN1, RAIN_IN2,
    RAIN_SPEED, ROOF_OPEN_DIRECTION
  );
}

void stopRoof() {
  stopMotor(RAIN_ENA, RAIN_IN1, RAIN_IN2);
}


// ==========================================================
// 8. GAS DETECTION
// ==========================================================

void checkGas() {

  // MQ-2 digital output is active LOW
  bool currentGasState = (digitalRead(GAS_SENSOR) == LOW);

  if (currentGasState != gasDetected) {

    gasDetected = currentGasState;

    if (gasDetected) {
      Serial.println();
      Serial.println("================================");
      Serial.println("[WARNING] GAS DETECTED!");
      Serial.println("[ALARM] BUZZER ACTIVATED");
      Serial.println("================================");
    }
    else {
      Serial.println("[GAS] Gas warning cleared");
    }
  }

  // Active LOW buzzer
  digitalWrite(
    BUZZER_PIN,
    gasDetected ? LOW : HIGH
  );
}


// ==========================================================
// 9. RAIN DETECTION
// ==========================================================

void checkRain() {

  unsigned long now = millis();

  // YL-83 digital output is active LOW
  bool currentRainWet = (digitalRead(RAIN_SENSOR) == LOW);

  // Start or restart confirmation timer
  if (currentRainWet != rainCandidateWet) {

    rainCandidateWet = currentRainWet;
    rainCandidateSince = now;
  }

  // Accept a sensor change only after confirmation time
  if (
    rainCandidateWet != rainStableWet &&
    now - rainCandidateSince >= RAIN_CONFIRM_TIME
  ) {

    rainStableWet = rainCandidateWet;

    if (rainStableWet) {
      Serial.println("[RAIN] Rain confirmed");
    }
    else {
      Serial.println("[RAIN] Dry weather confirmed");
    }
  }

  // Do not interrupt a roof movement
  if (rainMotorRunning) {
    return;
  }

  // Rain detected and roof currently assumed open
  if (rainStableWet && !roofClosed) {

    roofClose();

    rainMotorRunning = true;
    roofMovingClosed = true;
    rainMotorStart = now;
  }

  // Rain stopped and roof currently assumed closed
  else if (!rainStableWet && roofClosed) {

    roofOpen();

    rainMotorRunning = true;
    roofMovingClosed = false;
    rainMotorStart = now;
  }
}


void updateRainMotor() {

  if (!rainMotorRunning) {
    return;
  }

  if (millis() - rainMotorStart >= RAIN_MOVE_TIME) {

    stopRoof();

    rainMotorRunning = false;

    roofClosed = roofMovingClosed;

    if (roofClosed) {
      Serial.println("[RAIN] Roof closing movement completed");
    }
    else {
      Serial.println("[RAIN] Roof opening movement completed");
    }
  }
}


// ==========================================================
// 10. ULTRASONIC DISTANCE MEASUREMENT
// ==========================================================

float getDistance() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 25000UL);

  if (duration == 0) {
    return -1.0;
  }

  // Speed of sound approximately 0.0343 cm/us.
  // Divide by 2 because sound travels to the object
  // and returns to the ultrasonic sensor.

  float distance = duration * 0.0343 / 2.0;

  return distance;
}


// ==========================================================
// 11. START AUTOMATIC GATE SEQUENCE
// ==========================================================

void startGateSequence() {

  Serial.println();
  Serial.println("================================");
  Serial.println("[VEHICLE] Vehicle detected!");
  Serial.println("[SYSTEM] Starting automatic entry");
  Serial.println("================================");

  gateOpen();

  gateState = GATE_OPENING;
  gateStateStart = millis();
}


// ==========================================================
// 12. VEHICLE DETECTION
// ==========================================================

void checkVehicle() {

  unsigned long now = millis();

  if (now - lastUltrasonicRead < ULTRASONIC_INTERVAL) {
    return;
  }

  lastUltrasonicRead = now;

  float distance = getDistance();

  if (distance > 0 && distance < DETECT_DISTANCE) {

    vehicleDetectionCount++;

    Serial.print("[VEHICLE] Distance: ");
    Serial.print(distance);
    Serial.println(" cm");

  }
  else {
    vehicleDetectionCount = 0;
  }

  // Require repeated detections to reduce false triggers
  if (
    vehicleDetectionCount >= REQUIRED_DETECTIONS &&
    gateState == GATE_IDLE &&
    now - lastGateSequenceEnd >= GATE_SEQUENCE_LOCKOUT
  ) {

    vehicleDetectionCount = 0;

    startGateSequence();
  }
}


// ==========================================================
// 13. AUTOMATIC GATE AND SHUTTER SEQUENCE
// ==========================================================

void updateGateSequence() {

  unsigned long now = millis();

  switch (gateState) {

    case GATE_IDLE:
      // Waiting for a vehicle
      break;


    case GATE_OPENING:

      if (now - gateStateStart >= GATE_MOVE_TIME) {

        stopGate();

        Serial.println("[GATE] Open movement completed");

        gateState = WAIT_BEFORE_SHUTTER;
        gateStateStart = now;
      }

      break;


    case WAIT_BEFORE_SHUTTER:

      if (now - gateStateStart >= 2000) {

        shutterOpen();

        gateState = SHUTTER_OPENING;
        gateStateStart = now;
      }

      break;


    case SHUTTER_OPENING:

      if (now - gateStateStart >= SHUTTER_MOVE_TIME) {

        stopShutter();

        Serial.println("[SHUTTER] Open movement completed");

        gateState = VEHICLE_STAYING;
        gateStateStart = now;
      }

      break;


    case VEHICLE_STAYING:

      if (now - gateStateStart >= STAY_OPEN_TIME) {

        shutterClose();

        gateState = SHUTTER_CLOSING;
        gateStateStart = now;
      }

      break;


    case SHUTTER_CLOSING:

      if (now - gateStateStart >= SHUTTER_MOVE_TIME) {

        stopShutter();

        Serial.println("[SHUTTER] Close movement completed");

        gateState = WAIT_BEFORE_GATE_CLOSE;
        gateStateStart = now;
      }

      break;


    case WAIT_BEFORE_GATE_CLOSE:

      if (now - gateStateStart >= 1000) {

        gateClose();

        gateState = GATE_CLOSING;
        gateStateStart = now;
      }

      break;


    case GATE_CLOSING:

      if (now - gateStateStart >= GATE_MOVE_TIME) {

        stopGate();

        Serial.println("[GATE] Close movement completed");

        gateState = GATE_LOCKOUT;
        gateStateStart = now;
      }

      break;


    case GATE_LOCKOUT:

      if (now - gateStateStart >= GATE_SEQUENCE_LOCKOUT) {

        Serial.println("[SYSTEM] Vehicle entry sequence complete");

        lastGateSequenceEnd = now;

        gateState = GATE_IDLE;
      }

      break;
  }
}


// ==========================================================
// 14. SETUP
// ==========================================================

void setup() {

  Serial.begin(9600);

  // Sensors
  pinMode(RAIN_SENSOR, INPUT);
  pinMode(GAS_SENSOR, INPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Buzzer
  pinMode(BUZZER_PIN, OUTPUT);

  // Gate motor
  pinMode(GATE_ENA, OUTPUT);
  pinMode(GATE_IN1, OUTPUT);
  pinMode(GATE_IN2, OUTPUT);

  // Shutter motor
  pinMode(SHUTTER_ENB, OUTPUT);
  pinMode(SHUTTER_IN3, OUTPUT);
  pinMode(SHUTTER_IN4, OUTPUT);

  // Roof motor
  pinMode(RAIN_ENA, OUTPUT);
  pinMode(RAIN_IN1, OUTPUT);
  pinMode(RAIN_IN2, OUTPUT);

  // Set all motors OFF at startup
  stopGate();
  stopShutter();
  stopRoof();

  // Active LOW buzzer: HIGH means OFF
  digitalWrite(BUZZER_PIN, HIGH);

  // Initialize rain sensor confirmation
  rainCandidateWet = (digitalRead(RAIN_SENSOR) == LOW);
  rainStableWet = rainCandidateWet;
  rainCandidateSince = millis();

  Serial.println();
  Serial.println("==========================================");
  Serial.println("       SMART HOUSE ARDUINO UNO");
  Serial.println("       AUTONOMOUS CONTROL SYSTEM");
  Serial.println("==========================================");

  Serial.println("[SYSTEM] GPIO initialized");
  Serial.println("[SYSTEM] All motors stopped");
  Serial.println("[SYSTEM] Buzzer OFF");
  Serial.println("[SYSTEM] Gas monitoring active");
  Serial.println("[SYSTEM] Rain monitoring active");
  Serial.println("[SYSTEM] Vehicle monitoring active");

  Serial.println("------------------------------------------");
  Serial.println("[SYSTEM] SMART HOUSE READY");
  Serial.println("------------------------------------------");
}


// ==========================================================
// 15. MAIN LOOP
// ==========================================================

void loop() {

  // Keep checking gas alarm continuously
  checkGas();

  // Rain detection and roof motor control
  checkRain();
  updateRainMotor();

  // Automatic vehicle entry
  checkVehicle();
  updateGateSequence();

}
