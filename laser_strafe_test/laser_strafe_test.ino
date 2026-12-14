// =====================================================================
//  Pico Tracking Turret - LASER STRAFE TEST (no camera)
//
//  Sweeps the head back and forth across a WINDOW you set (your backstop)
//  and fires the laser only while the head is inside that window AND
//  tilted down. Starts DISARMED. Auto-disarms after ARM_TIMEOUT_MS.
//
//  The GP20 feedback LED always shows where the laser WOULD fire, so you
//  can dry-run with the kill switch OFF first.
//
//  Serial Monitor: 115200 baud, line ending "New Line".
//    go       start sweeping (laser still disarmed)
//    stop     stop sweeping, return to centre, disarm
//    arm      arm the laser (only fires inside the window)
//    f        one 200 ms shot at the current position (armed + in window only)
//    pulse    toggle pulsed / continuous firing while sweeping
//    p 100    move pan to 100 (when stopped), to find your window edges
//    t 80     move tilt to 80 (when stopped)
//    anything else -> DISARM immediately
//
//  Pins: pan GP16, tilt GP17, laser GP7, LED GP20, buzzer GP3
// =====================================================================

#include <Servo.h>

// ---- Pins ----
const int PAN_PIN = 16, TILT_PIN = 17;
const int LASER_PIN = 7, LED_PIN = 20, BUZZER_PIN = 3;

// ---- Your measured mechanical limits ----
const float PAN_MIN = 15, PAN_MAX = 155;
const float TILT_MIN = 65, TILT_MAX = 89;     // 90 = level, never above

// ---- FIRING WINDOW: set these to your backstop (find them with p / t) ----
float WIN_PAN_MIN  = 75;     // left edge of backstop
float WIN_PAN_MAX  = 105;    // right edge of backstop
float WIN_TILT_MIN = 70;     // lowest point still on the backstop
float WIN_TILT_MAX = 85;     // highest point - must be <= LASER_TILT_LIMIT

// ---- Hard safety limits (do not raise) ----
const float LASER_TILT_LIMIT = 85;           // laser never fires above 5 deg below level
const unsigned long ARM_TIMEOUT_MS = 60000;  // auto-disarm after 60 s

// ---- Sweep settings ----
const float STEP_DEG = 0.5;        // degrees per step
const unsigned long STEP_MS = 25;  // ms per step  (0.5 deg / 25 ms = 20 deg/s)
const int TILT_ROWS = 3;           // number of horizontal passes, top to bottom
const unsigned long PULSE_ON_MS = 80, PULSE_OFF_MS = 120;

Servo pan, tilt;
float panA = 90, tiltA = 89;

bool sweeping = false;
bool armed = false;
bool pulsed = true;
unsigned long armedAt = 0, lastStep = 0;

int   row = 0;
int   panDir = 1;
float rowTilt[TILT_ROWS];

unsigned long shotUntil = 0;

// ---------------------------------------------------------------------

void writeServo(Servo &s, float a) {
  s.writeMicroseconds(500 + (int)(a * 2000.0f / 180.0f));
}

void laserOff() { digitalWrite(LASER_PIN, LOW); }

void beep(int ms) {
  digitalWrite(BUZZER_PIN, HIGH); delay(ms); digitalWrite(BUZZER_PIN, LOW);
}

void disarm(const char *why) {
  laserOff();
  if (armed) { Serial.print("DISARMED: "); Serial.println(why); }
  armed = false;
}

bool inWindow() {
  return panA  >= WIN_PAN_MIN  && panA  <= WIN_PAN_MAX &&
         tiltA >= WIN_TILT_MIN && tiltA <= WIN_TILT_MAX &&
         tiltA <= LASER_TILT_LIMIT;
}

void buildRows() {
  float top = min(WIN_TILT_MAX, LASER_TILT_LIMIT);
  for (int i = 0; i < TILT_ROWS; i++) {
    rowTilt[i] = (TILT_ROWS == 1) ? top
               : top - i * (top - WIN_TILT_MIN) / (TILT_ROWS - 1);
  }
}

void moveTo(float p, float t) {
  panA  = constrain(p, PAN_MIN, PAN_MAX);
  tiltA = constrain(t, TILT_MIN, TILT_MAX);
  writeServo(pan, panA);
  writeServo(tilt, tiltA);
}

void printHelp() {
  Serial.println();
  Serial.println("go | stop | arm | f | pulse | p <angle> | t <angle>   (anything else = disarm)");
  Serial.printf("Window: pan %.0f-%.0f, tilt %.0f-%.0f   (laser never above tilt %.0f)\n",
                WIN_PAN_MIN, WIN_PAN_MAX, WIN_TILT_MIN, WIN_TILT_MAX, LASER_TILT_LIMIT);
  Serial.printf("Armed: %s   Sweeping: %s   Mode: %s\n",
                armed ? "YES" : "no", sweeping ? "yes" : "no", pulsed ? "pulsed" : "continuous");
  Serial.println();
}

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  line.toLowerCase();
  if (line.length() == 0) return;

  Serial.print("> received: \"");
  Serial.print(line);
  Serial.println("\"");

  // Accept "p80" as well as "p 80" (same for t)
  if ((line.charAt(0) == 'p' || line.charAt(0) == 't') && line.length() > 1 &&
      isDigit(line.charAt(1))) {
    line = String(line.charAt(0)) + " " + line.substring(1);
  }

  if (line == "go") {
    buildRows();
    row = 0; panDir = 1;
    moveTo(WIN_PAN_MIN, rowTilt[0]);
    sweeping = true;
    Serial.println("Sweeping (laser only fires when armed)");
  }
  else if (line == "stop") {
    sweeping = false;
    disarm("stop");
    moveTo(90, 89);
    Serial.println("Stopped, centred");
  }
  else if (line == "arm") {
    armed = true;
    armedAt = millis();
    beep(60); delay(80); beep(60);
    Serial.println("ARMED for 60 s - laser fires only inside the window");
  }
  else if (line == "f") {
    if (armed && inWindow()) {
      shotUntil = millis() + 200;
      Serial.println("Shot");
    } else {
      Serial.println("No shot: not armed or outside window");
    }
  }
  else if (line == "pulse") {
    pulsed = !pulsed;
    Serial.printf("Mode: %s\n", pulsed ? "pulsed" : "continuous");
  }
  else if (line.startsWith("p ") && !sweeping) {
    moveTo(line.substring(2).toFloat(), tiltA);
    Serial.printf("pan=%.0f tilt=%.0f  %s\n", panA, tiltA, inWindow() ? "[in window]" : "");
  }
  else if (line.startsWith("t ") && !sweeping) {
    moveTo(panA, line.substring(2).toFloat());
    Serial.printf("pan=%.0f tilt=%.0f  %s\n", panA, tiltA, inWindow() ? "[in window]" : "");
  }
  else if ((line.startsWith("p ") || line.startsWith("t ")) && sweeping) {
    Serial.println("Type stop first - p and t only work when not sweeping");
  }
  else {
    disarm("command");
    Serial.println("Not recognised (laser disarmed).");
    printHelp();
  }
}

// ---------------------------------------------------------------------

void setup() {
  pinMode(LASER_PIN, OUTPUT);
  digitalWrite(LASER_PIN, LOW);          // laser off before anything else
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.begin(115200);
  pan.attach(PAN_PIN, 500, 2500);
  tilt.attach(TILT_PIN, 500, 2500);
  moveTo(90, 89);

  // Refuse to run with an unsafe window
  if (WIN_TILT_MAX > LASER_TILT_LIMIT) WIN_TILT_MAX = LASER_TILT_LIMIT;

  delay(1500);
  Serial.println("Laser strafe test - DISARMED");
  printHelp();
}

void loop() {
  handleSerial();

  // Auto-disarm
  if (armed && millis() - armedAt > ARM_TIMEOUT_MS) disarm("60 s timeout");

  // Sweep step
  if (sweeping && millis() - lastStep >= STEP_MS) {
    lastStep = millis();
    float next = panA + panDir * STEP_DEG;
    if (next > WIN_PAN_MAX || next < WIN_PAN_MIN) {
      panDir = -panDir;
      row = (row + 1) % TILT_ROWS;
      moveTo(panA, rowTilt[row]);
    } else {
      moveTo(next, tiltA);
    }
  }

  // Decide whether the laser would fire right now
  bool wouldFire;
  if (sweeping) {
    bool pulseOn = !pulsed || (millis() % (PULSE_ON_MS + PULSE_OFF_MS)) < PULSE_ON_MS;
    wouldFire = inWindow() && pulseOn;
  } else {
    wouldFire = inWindow() && millis() < shotUntil;
  }

  // LED always shows "would fire"; laser only if armed too
  digitalWrite(LED_PIN, wouldFire ? HIGH : LOW);
  digitalWrite(LASER_PIN, (armed && wouldFire) ? HIGH : LOW);
}
