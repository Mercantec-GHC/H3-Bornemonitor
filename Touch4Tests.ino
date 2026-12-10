#include <Arduino.h>
#include "D:/H3/Bornemonitor/Parent/DismissButton.h"

constexpr uint8_t TOUCH4_MASK = 1 << 4;

unsigned int passed = 0;
unsigned int failed = 0;

void check(const char* name, bool result) {
  Serial.print(result ? "PASS: " : "FAIL: ");
  Serial.println(name);

  if (result) {
    ++passed;
  } else {
    ++failed;
  }
}

void startHold(DismissButton& button) {
  
  button.update(true, 0, 100);

 
  button.update(true, TOUCH4_MASK, 200);

  
  button.update(true, TOUCH4_MASK, 235);
}

void testHoldTime() {
  DismissButton button;
  startHold(button);

  check(
    "999 ms does not dismiss",
    !button.update(true, TOUCH4_MASK, 1234)
  );

  check(
    "1000 ms dismisses",
    button.update(true, TOUCH4_MASK, 1235)
  );

  check(
    "Keeping TOUCH4 held does not dismiss again",
    !button.update(true, TOUCH4_MASK, 3000)
  );
}

void testRelease() {
  DismissButton button;
  startHold(button);

  button.update(true, TOUCH4_MASK, 700);

 
  button.update(true, 0, 800);
  button.update(true, 0, 835);

  button.update(true, TOUCH4_MASK, 900);
  button.update(true, TOUCH4_MASK, 935);

  check(
    "Release resets the hold timer",
    !button.update(true, TOUCH4_MASK, 1500)
  );

  check(
    "New hold works after release",
    button.update(true, TOUCH4_MASK, 1935)
  );
}

void testAlreadyPressed() {
  DismissButton button;

  button.update(true, TOUCH4_MASK, 100);
  button.update(true, TOUCH4_MASK, 135);

  check(
    "TOUCH4 held before the message is ignored",
    !button.update(true, TOUCH4_MASK, 2000)
  );

  button.update(true, 0, 2100);
  button.update(true, 0, 2135);
  button.update(true, TOUCH4_MASK, 2200);
  button.update(true, TOUCH4_MASK, 2235);

  check(
    "Release and press enables dismissal",
    button.update(true, TOUCH4_MASK, 3235)
  );
}

void testWrongButtons() {
  DismissButton button;

  button.update(true, 0, 100);
  button.update(true, 1 << 3, 200);
  button.update(true, 1 << 3, 235);

  check(
    "TOUCH3 does not dismiss",
    !button.update(true, 1 << 3, 2000)
  );

  button.update(true, 0, 2100);
  button.update(true, 0, 2135);


  const uint8_t twoButtons = TOUCH4_MASK | (1 << 0);

  button.update(true, twoButtons, 2200);
  button.update(true, twoButtons, 2235);

  check(
    "TOUCH4 plus another button does not dismiss",
    !button.update(true, twoButtons, 4000)
  );
}

void testInactiveMessage() {
  DismissButton button;
  startHold(button);

  
  button.update(false, TOUCH4_MASK, 500);

  check(
    "No active message means no dismissal",
    !button.update(false, TOUCH4_MASK, 2000)
  );

  
  button.update(true, TOUCH4_MASK, 2100);
  button.update(true, TOUCH4_MASK, 2135);

  check(
    "A new message requires button release",
    !button.update(true, TOUCH4_MASK, 4000)
  );
}

void testTimerOverflow() {
  DismissButton button;


  uint32_t now = 0xFFFFFF00UL;

  button.update(true, 0, now);

  now += 10;
  button.update(true, TOUCH4_MASK, now);

  now += 35;
  button.update(true, TOUCH4_MASK, now);

  now += 999;

  check(
    "Timer overflow: 999 ms does not dismiss",
    !button.update(true, TOUCH4_MASK, now)
  );

  ++now;

  check(
    "Timer overflow: 1000 ms dismisses",
    button.update(true, TOUCH4_MASK, now)
  );
}

void runAllTests() {
  passed = 0;
  failed = 0;

  Serial.println();
  Serial.println("=== TOUCH4 unit tests ===");

  testHoldTime();
  testRelease();
  testAlreadyPressed();
  testWrongButtons();
  testInactiveMessage();
  testTimerOverflow();

  Serial.print("Tests: ");
  Serial.print(passed + failed);

  Serial.print(" | Passed: ");
  Serial.print(passed);

  Serial.print(" | Failed: ");
  Serial.println(failed);

  Serial.println("Send r to run again.");
}

void setup() {
  Serial.begin(9600);

  const unsigned long started = millis();

  while (!Serial && millis() - started < 10000UL) {
  
  }

  runAllTests();
}

void loop() {
  if (Serial.available()) {
    const char command = Serial.read();

    if (command == 'r' || command == 'R') {
      runAllTests();
    }
  }
}