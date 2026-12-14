// =====================================================================
//  Pico Tracking Turret - PRACTICE TRACKING (no camera needed)
//
//  You type where a "ball" is (as the pan/tilt angles that would point
//  straight at it). The sketch pretends to be the camera: it works out
//  where that ball would appear in a 240x240 frame from where the head
//  is pointing right now, and the tracking loop steers towards it -
//  exactly as it will with the real Grove Vision AI V2.
//
//  Serial Monitor: 115200 baud, line ending "New Line".
//    b 120 75   -> ball appears at pan 120, tilt 75
//    x          -> ball disappears
//    p          -> toggle "person in view" (freezes everything, blocks firing)
//    k 0.08     -> change the gain KP while running
//    h          -> help
//
//  Pins: pan GP16, tilt GP17, laser GP7, LED GP20, buzzer GP3
//  Laser pin only drives the stand-in LED for now (no laser fitted).
// =====================================================================

#include <Servo.h>

// ---- Pins ----
const int PAN_PIN    = 16;
const int TILT_PIN   = 17;
const int LASER_PIN  = 7;
const int LED_PIN    = 20;
const int BUZZER_PIN = 3;

// ---- Your measured limits ----
const float PAN_MIN  = 15;
const float PAN_MAX  = 155;
const float TILT_MIN = 65;   // lowest the head points
const float TILT_MAX = 89;   // 90 = level. Never above level.

// ---- Simulated camera ----
const float PX_PER_DEG = 3.9;   // about 62 degree field of view over 240 px

// ---- Tracking settings ----
float KP = 0.08;                   // degrees moved per pixel of error, per step
const float TOL_PX = 8;            // "centred" if within this many pixels
const int   LOCK_STEPS = 5;        // must stay centred this many steps in a row
const unsigned long STEP_MS = 50;  // 20 steps per second
const unsigned long FIRE_MS = 200;       // length of one "shot"
const unsigned long COOLDOWN_MS = 2000;  // minimum gap between shots
const unsigned long PERSON_HOLD_MS = 2000; // stay frozen this long after a person leaves

Servo pan, tilt;
float panA = 90, tiltA = 89;

bool  haveTarget = false;
bool  personSeen = false;
float targetPan = 90, targetTilt = 80;

int lockCount = 0;
bool firing = false;
unsigned long fireStart = 0, lastFire = 0, personClearedAt = 0, lastStep = 0;

// ---------------------------------------------------------------------

void writeServo(Servo &s, float angle) {
  // finer steps than write(int): 0-180 deg -> 500-2500 us
  s.writeMicroseconds(500 + (int)(angle * 2000.0f / 180.0f));
}

void outputsOff() {
  digitalWrite(LASER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  firing = false;
}

void fire() {
  digitalWrite(LASER_PIN, HIGH);
  digitalWrite(LED_PIN, HIGH);
  digitalWrite(BUZZER_PIN, HIGH);
  firing = true;
  fireStart = millis();
  lastFire = fireStart;
  Serial.println(">>> HIT: locked on, fired");
}

void printHelp() {
  Serial.println();
  Serial.println("Commands:");
  Serial.println("  b 120 75  ball at pan 120, tilt 75");
  Serial.println("  x         ball gone");
  Serial.println("  p         toggle person in view");
  Serial.println("  k 0.08    set gain KP");
  Serial.printf("Limits: pan %.0f-%.0f, tilt %.0f-%.0f   KP=%.3f\n",
                PAN_MIN, PAN_MAX, TILT_MIN, TILT_MAX, KP);
  Serial.println();
}

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  char cmd = line.charAt(0);

  if (cmd == 'b') {
    int sp = line.indexOf(' ', 2);
    if (sp < 0) { Serial.println("Use: b <pan> <tilt>   e.g. b 120 75"); return; }
    targetPan  = line.substring(2, sp).toFloat();
    targetTilt = line.substring(sp + 1).toFloat();
    haveTarget = true;
    lockCount = 0;
    Serial.printf("Ball placed at pan %.0f, tilt %.0f\n", targetPan, targetTilt);
    if (targetPan < PAN_MIN || targetPan > PAN_MAX ||
        targetTilt < TILT_MIN || targetTilt > TILT_MAX)
      Serial.println("(outside your limits - the turret will stop at the edge and never lock on)");
  }
  else if (cmd == 'x') {
    haveTarget = false;
    lockCount = 0;
    Serial.println("Ball gone - holding position");
  }
  else if (cmd == 'p') {
    personSeen = !personSeen;
    if (personSeen) {
      outputsOff();
      Serial.println("PERSON IN VIEW - frozen, firing blocked");
    } else {
      personClearedAt = millis();
      Serial.println("Person gone - waiting 2 s before tracking again");
    }
  }
  else if (cmd == 'k') {
    KP = line.substring(2).toFloat();
    Serial.printf("KP = %.3f  (loop gain KP x PX_PER_DEG = %.2f)\n", KP, KP * PX_PER_DEG);
  }
  else {
    printHelp();
  }
}

// ---------------------------------------------------------------------

void setup() {
  // Laser output OFF before anything else happens
  pinMode(LASER_PIN, OUTPUT);
  digitalWrite(LASER_PIN, LOW);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  outputsOff();

  Serial.begin(115200);

  pan.attach(PAN_PIN, 500, 2500);
  tilt.attach(TILT_PIN, 500, 2500);
  writeServo(pan, panA);
  writeServo(tilt, tiltA);

  delay(1500);
  Serial.println("Practice tracking ready.");
  printHelp();
}

void loop() {
  handleSerial();

  // End a shot after FIRE_MS, without blocking the loop
  if (firing && millis() - fireStart >= FIRE_MS) outputsOff();

  if (millis() - lastStep < STEP_MS) return;
  lastStep = millis();

  // ---- Safety first: person in view, or only just gone ----
  if (personSeen) { outputsOff(); lockCount = 0; return; }
  if (millis() - personClearedAt < PERSON_HOLD_MS) { lockCount = 0; return; }

  if (!haveTarget) { lockCount = 0; return; }

  // ---- Simulated camera: where would the ball appear in the frame? ----
  // errX > 0: ball right of centre.  errY > 0: ball below centre
  // (image y grows downwards). On your turret, lower tilt numbers = down.
  float errX = (targetPan - panA) * PX_PER_DEG;
  float errY = (tiltA - targetTilt) * PX_PER_DEG;

  // ---- Steer (proportional control) ----
  // With the real camera: if pan runs AWAY from the ball, change += to -=
  panA  += KP * errX;
  tiltA -= KP * errY;     // ball below centre -> lower tilt number -> head down

  panA  = constrain(panA,  PAN_MIN,  PAN_MAX);
  tiltA = constrain(tiltA, TILT_MIN, TILT_MAX);
  writeServo(pan, panA);
  writeServo(tilt, tiltA);

  // ---- Lock-on: centred for LOCK_STEPS steps in a row ----
  if (fabs(errX) < TOL_PX && fabs(errY) < TOL_PX) lockCount++;
  else lockCount = 0;

  if (lockCount >= LOCK_STEPS && !firing && millis() - lastFire > COOLDOWN_MS) {
    fire();
    lockCount = 0;
  }

  // ---- Status, about 4 times a second ----
  static int n = 0;
  if (++n % 5 == 0) {
    Serial.printf("pan=%6.1f tilt=%5.1f  errX=%6.1f errY=%6.1f px  lock=%d\n",
                  panA, tiltA, errX, errY, lockCount);
  }
}
