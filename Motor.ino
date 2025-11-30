#include <IRremote.h>

// ---------- MOTOR PINS ----------
#define LEFT_FWD    5
#define LEFT_REV    6
#define RIGHT_FWD   9
#define RIGHT_REV   10

// ---------- IR & SENSOR ----------
#define RECV_PIN 2
const int trigPin = 7;
const int echoPin = 8;

long duration;
int distance;

IRrecv irrecv(RECV_PIN);
decode_results results;

bool sensorMode = false;

// ---------- IR CODES (Adjust if necessary) ----------
unsigned long IR_REVERSE = 0xFF629D;
unsigned long IR_FORWARD = 0xFFA857;
unsigned long IR_STOP    = 0xFF02FD;
unsigned long IR_LEFT    = 0xFF22DD;
unsigned long IR_RIGHT   = 0xFFC23D;
unsigned long IR_SENSOR  = 0xFF6897;

unsigned long lastCode = 0;
unsigned long lastSignalTime = 0; 

// ---------- NEW VARIABLES FOR NON-BLOCKING RAMP ----------
unsigned long spinStartTime = 0;
const int rampDuration = 1000; // 1 second (1000ms) for ramp up

// ---------- STATE MANAGEMENT ----------
int motorState = 0;    
int currentPower = 0; 

// ============================================================
//   MOTOR LOW LEVEL CONTROL
// ============================================================
void setMotor(int lf, int lr, int rf, int rr) {
  analogWrite(LEFT_FWD,  lf);
  analogWrite(LEFT_REV,  lr);
  analogWrite(RIGHT_FWD, rf);
  analogWrite(RIGHT_REV, rr);
}

// ============================================================
//   SMOOTH STOP 
// ============================================================
void gradualStop() {
  Serial.println("STOP (smooth)");
   
  for(int p = currentPower; p >= 0; p -= 10) {
    if(motorState == 1)       setMotor(p, 0, p, 0);        
    else if(motorState == -1) setMotor(0, p, 0, p);       
    else if(motorState == 2)  setMotor(0, p, p, 0);       
    else if(motorState == 3)  setMotor(p, 0, 0, p);       
    else break;
    delay(10);
  }
   
  setMotor(0,0,0,0);
  currentPower = 0;
  motorState = 0;
}

// ============================================================
//   SMOOTH FORWARD (Latched)
// ============================================================
void smoothForward() {
  Serial.println("FORWARD (Latched)");
  motorState = 1; 

  for(int p = currentPower; p <= 255; p += 5) {
    setMotor(p,0,p,0);
    delay(5); 
  }
  currentPower = 255;
}

// ============================================================
//   SMOOTH REVERSE (Latched)
// ============================================================
void smoothReverse() {
  Serial.println("REVERSE (Latched)");
  motorState = -1;

  for(int p = currentPower; p <= 255; p += 5) {
    setMotor(0,p,0,p);
    delay(5);
  }
  currentPower = 255;
}

// ============================================================
//   SPIN LEFT (Momentary - Non-Blocking Start)
// ============================================================
void spinLeft() {
  // Only start the ramp if we are NOT already in this spin state
  if(motorState != 2) { 
    if(motorState == 1 || motorState == -1) gradualStop();
    Serial.println("SPIN LEFT (Ramping)");
    motorState = 2; 
    currentPower = 0; 
    spinStartTime = millis(); 
  }
}

// ============================================================
//   SPIN RIGHT (Momentary - Non-Blocking Start)
// ============================================================
void spinRight() {
  // Only start the ramp if we are NOT already in this spin state
  if(motorState != 3) { 
    if(motorState == 1 || motorState == -1) gradualStop();
    Serial.println("SPIN RIGHT (Ramping)");
    motorState = 3; 
    currentPower = 0; 
    spinStartTime = millis(); 
  }
}

// ============================================================
//   SETUP
// ============================================================
void setup() {
  pinMode(LEFT_FWD, OUTPUT);
  pinMode(LEFT_REV, OUTPUT);
  pinMode(RIGHT_FWD, OUTPUT);
  pinMode(RIGHT_REV, OUTPUT);

  pinMode(RECV_PIN, INPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  Serial.begin(38400);
  irrecv.enableIRIn();
}

// ============================================================
//   LOOP
// ============================================================
void loop() {
   
  // ---------- NON-BLOCKING RAMP EXECUTION ----------
  if (motorState == 2 || motorState == 3) {
    unsigned long timePassed = millis() - spinStartTime;
     
    // Calculate power based on time elapsed, cap at 255
    if (timePassed < rampDuration) {
      currentPower = map(timePassed, 0, rampDuration, 0, 255);
    } else {
      currentPower = 255; 
    }
     
    // Apply the power based on the current spin direction
    if (motorState == 2) setMotor(0, currentPower, currentPower, 0); 
    else if (motorState == 3) setMotor(currentPower, 0, 0, currentPower); 
  }
   
  // ---------- IR INPUT (REMEDY 1: Robust Logic) ----------
  if(irrecv.decode(&results)) {
    unsigned long code = results.value;
    lastSignalTime = millis(); 

    if(code == 0xFFFFFFFF) code = lastCode;
    else lastCode = code;

    if(code == IR_SENSOR) {
       sensorMode = true; // Explicit ON
       Serial.println("Mode: SENSOR ON");
    }
    else if (code == IR_STOP) {
       sensorMode = false; // Explicit OFF
       Serial.println("Mode: SENSOR OFF");
       gradualStop();
    }
    // Only process manual move commands if Sensor Mode is OFF
    else if (!sensorMode) {
      if(code == IR_LEFT)       spinLeft(); 
      else if(code == IR_RIGHT) spinRight();
      else if(code == IR_FORWARD) {
        if(motorState != 1) {
          gradualStop();
          smoothForward();
        }
      }
      else if(code == IR_REVERSE) {
        if(motorState != -1) {
          gradualStop();
          smoothReverse();
        }
      }
    }
    irrecv.resume();
  }

  // ---------- CONDITIONAL AUTO STOP (Dual Timer) ----------
  if(!sensorMode) {
    unsigned long timeElapsed = millis() - lastSignalTime;
     
    // 1. Momentary Stop (150ms timeout) for Left/Right Spins
    if (timeElapsed > 150 && (motorState == 2 || motorState == 3)) { 
          gradualStop(); 
          Serial.println("Turn Released -> Gradual Stop (Latency: 150ms)");
    } 
     
    // 2. Failsafe Stop (120,000ms / 2 minutes) for all actions
    else if (timeElapsed > 120000 && motorState != 0) {
          gradualStop(); 
          Serial.println("Safety Timer Expired (2 min)");
    }
  }

  // ---------- SENSOR MODE (Modified for Sequence) ----------
  if(sensorMode) {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(5);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    // Ping sensor and calculate distance
    duration = pulseIn(echoPin, HIGH, 30000);
    distance = duration * 0.034 / 2;

    Serial.print("Distance: ");
    Serial.print(distance);
    Serial.println(" cm");
    
    // Check if a valid reading was found and is close to an obstacle
    if(distance > 0 && distance < 20) {
       Serial.println("Obstacle! Avoiding...");
       
       // 1. Stop
       gradualStop();
       
       // 2. Reverse
       smoothForward(); 
       delay(1000); 
       
       // 3. Turn Left (REMEDY 2: Increased power for better spin)
       gradualStop();
       
       // Manually set variables for the turn to allow gradualStop to work later
       motorState = 2; // Treat as Spin Left
       currentPower = 255; // Full power for a strong, quick turn
       
       setMotor(0, currentPower, currentPower, 0); // Left Reverse, Right Forward
       delay(750); 
       
       // 4. Return to Forward
       gradualStop();
       smoothReverse();
    }
    // REMEDY 1: Only call smoothForward if the robot is completely stopped.
    // If distance is 0, it likely means a failed reading, so we keep the current state (motorState)
    else if (motorState == 0 && distance > 0) {
       smoothReverse();
    }
    
    delay(50);
  }
}
