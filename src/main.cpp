#include <Arduino.h>
#include <ESP32Servo.h>

constexpr int CLAW_PIN = 16;   // 夹爪开合
constexpr int ARM_PIN = 17;    // 机械臂升降

// 先用保守角度测试，再按机械结构逐步微调
constexpr int CLAW_OPEN_ANGLE = 145;
constexpr int CLAW_CLOSE_ANGLE = 75;
constexpr int ARM_DOWN_ANGLE = 80;
constexpr int ARM_UP_ANGLE = 100;

constexpr int CLAW_MIN_ANGLE =
    (CLAW_OPEN_ANGLE < CLAW_CLOSE_ANGLE) ? CLAW_OPEN_ANGLE : CLAW_CLOSE_ANGLE;
constexpr int CLAW_MAX_ANGLE =
    (CLAW_OPEN_ANGLE > CLAW_CLOSE_ANGLE) ? CLAW_OPEN_ANGLE : CLAW_CLOSE_ANGLE;
constexpr int ARM_MIN_ANGLE =
    (ARM_UP_ANGLE < ARM_DOWN_ANGLE) ? ARM_UP_ANGLE : ARM_DOWN_ANGLE;
constexpr int ARM_MAX_ANGLE =
    (ARM_UP_ANGLE > ARM_DOWN_ANGLE) ? ARM_UP_ANGLE : ARM_DOWN_ANGLE;
constexpr int STEP_DELAY_MS = 15;
constexpr int HOLD_MS = 600;
constexpr size_t SERIAL_LINE_MAX = 96;

Servo clawServo;
Servo armServo;
String serialLine;
String motionLine;

int clawCurrentAngle = CLAW_OPEN_ANGLE;
int armCurrentAngle = ARM_DOWN_ANGLE;
bool busy = false;

void printStatusOk() {
  Serial.printf("OK {\"claw\":%d,\"arm\":%d,\"busy\":%d}\n", clawCurrentAngle,
                armCurrentAngle, busy ? 1 : 0);
}

void printErr(const char *err) { Serial.printf("ERR %s\n", err); }

bool pollStopDuringMotion() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (motionLine.length() == 0) {
        continue;
      }

      motionLine.trim();
      motionLine.toUpperCase();
      if (motionLine == "STOP") {
        motionLine = "";
        return true;
      }

      Serial.println("ERR BUSY");
      motionLine = "";
      continue;
    }

    if (motionLine.length() < SERIAL_LINE_MAX) {
      motionLine += c;
    }
  }

  return false;
}

bool sweepServo(Servo &servo, int &currentAngle, int toAngle, const char *name) {
  Serial.printf("[%s] %d -> %d\n", name, currentAngle, toAngle);
  const int step = (toAngle >= currentAngle) ? 1 : -1;

  for (int angle = currentAngle; angle != toAngle + step; angle += step) {
    if (pollStopDuringMotion()) {
      currentAngle = angle;
      servo.write(currentAngle);
      return false;
    }

    currentAngle = angle;
    servo.write(currentAngle);
    for (int elapsed = 0; elapsed < STEP_DELAY_MS; elapsed += 2) {
      if (pollStopDuringMotion()) {
        return false;
      }
      delay(2);
    }
  }

  for (int elapsed = 0; elapsed < HOLD_MS; elapsed += 2) {
    if (pollStopDuringMotion()) {
      return false;
    }
    delay(2);
  }

  return true;
}

bool moveClawTo(int targetAngle) {
  return sweepServo(clawServo, clawCurrentAngle, targetAngle, "CLAW");
}

bool moveArmTo(int targetAngle) {
  return sweepServo(armServo, armCurrentAngle, targetAngle, "ARM");
}

bool parseMoveCommand(const String &line, String &servoName, int &angle) {
  char parsedServo[16] = {0};
  int parsedAngle = 0;
  if (sscanf(line.c_str(), "MOVE %15s %d", parsedServo, &parsedAngle) != 2) {
    return false;
  }

  servoName = String(parsedServo);
  servoName.toUpperCase();
  angle = parsedAngle;
  return true;
}

bool isAngleValidForServo(const String &servoName, int angle) {
  if (servoName == "CLAW") {
    return angle >= CLAW_MIN_ANGLE && angle <= CLAW_MAX_ANGLE;
  }
  if (servoName == "ARM") {
    return angle >= ARM_MIN_ANGLE && angle <= ARM_MAX_ANGLE;
  }
  return false;
}

void handleCommand(String line) {
  line.trim();
  if (line.length() == 0) {
    return;
  }

  String upper = line;
  upper.toUpperCase();

  if (upper == "PING") {
    Serial.println("OK PONG");
    return;
  }

  if (upper == "STATUS") {
    printStatusOk();
    return;
  }

  if (upper == "STOP") {
    printStatusOk();
    return;
  }

  busy = true;
  bool ok = false;

  if (upper == "OPEN") {
    ok = moveClawTo(CLAW_OPEN_ANGLE);
  } else if (upper == "CLOSE") {
    ok = moveClawTo(CLAW_CLOSE_ANGLE);
  } else if (upper == "UP") {
    ok = moveArmTo(ARM_UP_ANGLE);
  } else if (upper == "DOWN") {
    ok = moveArmTo(ARM_DOWN_ANGLE);
  } else if (upper.startsWith("MOVE ")) {
    String servoName;
    int angle = 0;
    if (!parseMoveCommand(upper, servoName, angle)) {
      busy = false;
      printErr("INVALID_ARG");
      return;
    }

    if (servoName != "CLAW" && servoName != "ARM") {
      busy = false;
      printErr("INVALID_ARG");
      return;
    }
    if (!isAngleValidForServo(servoName, angle)) {
      busy = false;
      printErr("OUT_OF_RANGE");
      return;
    }

    if (servoName == "CLAW") {
      ok = moveClawTo(angle);
    } else {
      ok = moveArmTo(angle);
    }
  } else {
    busy = false;
    printErr("INVALID_CMD");
    return;
  }

  busy = false;
  if (ok) {
    printStatusOk();
  } else {
    Serial.printf("OK STOPPED {\"claw\":%d,\"arm\":%d,\"busy\":0}\n",
                  clawCurrentAngle, armCurrentAngle);
  }
}

void processSerialInput() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (serialLine.length() == 0) {
        continue;
      }
      handleCommand(serialLine);
      serialLine = "";
      continue;
    }

    if (serialLine.length() < SERIAL_LINE_MAX) {
      serialLine += c;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  clawServo.setPeriodHertz(50);
  armServo.setPeriodHertz(50);

  clawServo.attach(CLAW_PIN, 500, 2400);
  armServo.attach(ARM_PIN, 500, 2400);

  clawServo.write(CLAW_OPEN_ANGLE);
  armServo.write(ARM_DOWN_ANGLE);

  Serial.println();
  Serial.println("=== ESP32 机械爪串口控制模式 ===");
  Serial.printf("夹爪: OPEN=%d, CLOSE=%d\n", CLAW_OPEN_ANGLE, CLAW_CLOSE_ANGLE);
  Serial.printf("升降: DOWN=%d, UP=%d\n", ARM_DOWN_ANGLE, ARM_UP_ANGLE);
  Serial.printf("安全范围: CLAW=%d-%d, ARM=%d-%d\n", CLAW_MIN_ANGLE, CLAW_MAX_ANGLE,
                ARM_MIN_ANGLE, ARM_MAX_ANGLE);
  Serial.println("可用命令: PING | STATUS | OPEN | CLOSE | UP | DOWN | MOVE CLAW <angle> | MOVE ARM <angle> | STOP");
  printStatusOk();
}

void loop() {
  processSerialInput();
}
