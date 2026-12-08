#include <Keypad.h>
#include <Servo.h>
#include <DHT.h>


#define PIN_SERVO A1
#define PIN_DHT11 A5
#define PIN_LED_RED A3
#define PIN_LED_GREEN A4
#define PIN_BUZZER A2

// Keypad Pins (4x4)
#define PIN_KP_R1 13
#define PIN_KP_R2 12
#define PIN_KP_R3 11
#define PIN_KP_R4 10
#define PIN_KP_C1 9
#define PIN_KP_C2 8
#define PIN_KP_C3 7
#define PIN_KP_C4 6

// 7-Segment Display Pins
#define PIN_SEG_A 1
#define PIN_SEG_B 0
#define PIN_SEG_C 2
#define PIN_SEG_D 3
#define PIN_SEG_E 4
#define PIN_SEG_F 5
#define PIN_SEG_G A0



// ==========================================
// SYSTEM SETTINGS
// ==========================================
// Common Cathode 7-Segment (Change HIGH/LOW if using Common Anode)
#define SEG_ON HIGH
#define SEG_OFF LOW

#define DHTTYPE DHT11
#define BLINK_INTERVAL 500  // 500ms for blinking effects

#define LOCK 90
#define UNLOCK 0

#define CLEAR_SEG setSeg(0, 0, 0, 0, 0, 0, 0)

constexpr unsigned long HOUR = 3600000UL,
                        MINUTE = 60000UL,
                        SECOND = 1000UL;

#define TIMING MINUTE



// ==========================================
// OBJECTS & VARIABLES
// ==========================================
Servo lockServo;
DHT dht(PIN_DHT11, DHTTYPE);

constexpr byte ROWS = 4;
constexpr byte COLS = 4;
char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};
byte rowPins[ROWS] = { PIN_KP_R1, PIN_KP_R2, PIN_KP_R3, PIN_KP_R4 };
byte colPins[COLS] = { PIN_KP_C1, PIN_KP_C2, PIN_KP_C3, PIN_KP_C4 };

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

enum State {
  STATE_IDLE,
  SETUP_PERIOD,
  SETUP_GAP,
  SETUP_ALARM,
  WORKING,
  ALARM,
  RESET_CONFIRM,
  SHOW_INFO
};

State currentState = STATE_IDLE;

unsigned long currentMillis = 0,
              previousMillis = 0,
              lastTickMillis = 0,
              startOfDayMillis = 0,
              currentAlarmTriggeredMillis = 0,
              timeSinceAlarmed = 0,
              resetConfirmStartMillis = 0,
              infoDisplayStartMillis = 0,
              dayInterval = 24 * TIMING,  // change to HOUR for real result
  gapInterval;

bool blinkState = false;
bool isDHT_ON = true;

byte periodsPerDay = 0;
byte periodsLeft = 0;
unsigned int hoursGap = 0;
char currentInputChar = '\0';  // Holds the user's typed digit during setup
char infoCharToShow = '0';

float temp,
      hum;

// ==========================================
// SETUP
// ==========================================
void setup() {
  // Setup LEDs and Buzzer
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  // Setup 7-Segment
  pinMode(PIN_SEG_A, OUTPUT);
  pinMode(PIN_SEG_B, OUTPUT);
  pinMode(PIN_SEG_C, OUTPUT);
  pinMode(PIN_SEG_D, OUTPUT);
  pinMode(PIN_SEG_E, OUTPUT);
  pinMode(PIN_SEG_F, OUTPUT);
  pinMode(PIN_SEG_G, OUTPUT);

  // Setup Servo & DHT
  lockServo.attach(PIN_SERVO);
  lockServo.write(LOCK);  // Initial locked position
  dht.begin();

  digitalWrite(PIN_BUZZER, !LOW);
  CLEAR_SEG;
}

// ==========================================
// MAIN LOOP
// ==========================================
void loop() {
  currentMillis = millis();
  char key = keypad.getKey();

  // Handle Blinking Timer (Used across multiple states)
  if (currentMillis - previousMillis >= BLINK_INTERVAL) {
    previousMillis = currentMillis;
    blinkState = !blinkState;
  }

  // State Machine
  switch (currentState) {
    case STATE_IDLE:    handleStateIdle(key);     break;
    case SETUP_PERIOD:  handleSetupPeriod(key);   break;
    case SETUP_GAP:     handleSetupGap(key);      break;
    case SETUP_ALARM:   handleSetupAlarm(key);    break;
    case WORKING:       handleWorking(key);       break;
    case ALARM:         handleAlarm(key);         break;
    case RESET_CONFIRM: handleResetConfirm(key);  break;
    case SHOW_INFO:     handleShowInfo();         break;
  }
}



// ==========================================
// STATE HELPER FUNCTIONS
// ==========================================

inline void transitionToWorking() {
  digitalWrite(PIN_LED_GREEN, HIGH);
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_BUZZER, !LOW);
  CLEAR_SEG;
  currentState = WORKING;
}

inline bool checkAlarm() {
  if (periodsLeft > 0) {
    if (currentMillis - lastTickMillis >= gapInterval) {
      currentAlarmTriggeredMillis = currentMillis;
      lockServo.write(UNLOCK);
      currentState = ALARM;
      return true;
    }
  } else {
    // Reset for new DAY
    if (currentMillis - startOfDayMillis >= dayInterval) {
      periodsLeft = periodsPerDay;
      currentAlarmTriggeredMillis = currentMillis;
      lockServo.write(UNLOCK);
      currentState = ALARM;
      return true;
    }
  }
  return false;
}



// ==========================================
// STATE HANDLE FUNCTIONS
// ==========================================

inline void handleStateIdle(char key) {
  digitalWrite(PIN_BUZZER, !LOW);

  if (blinkState) {
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_LED_GREEN, HIGH);
    show7Seg('-');
  } else {
    digitalWrite(PIN_LED_RED, HIGH);
    digitalWrite(PIN_LED_GREEN, LOW);
    CLEAR_SEG;
  }

  if (key == 'A') {
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_LED_GREEN, LOW);
    currentState = SETUP_PERIOD;
    currentInputChar = '\0';  // Reset input
  }
}

inline void handleSetupPeriod(char key) {
  if (key >= '2' && key <= '9') {
    currentInputChar = key;
  }

  if (currentInputChar == '\0') blinkChar('P');
  else blinkChar(currentInputChar);

  if (key == 'A') {
    CLEAR_SEG;
    currentInputChar = '\0';
    currentState = STATE_IDLE;
    return;
  }

  if (key == '#' && currentInputChar != '\0') {
    periodsPerDay = currentInputChar - '0';
    periodsLeft = periodsPerDay;
    currentState = SETUP_GAP;
    currentInputChar = '\0';
  }
}

inline void handleSetupGap(char key) {
  digitalWrite(PIN_LED_RED, HIGH);

  if (key >= '1' && key <= '9')
    currentInputChar = ((key - '0') * (periodsPerDay) < 24) ? key : '\0';

  // If no number typed yet, blink 'h'. Else, show the number solid.
  if (currentInputChar == '\0') blinkChar('h');
  else blinkChar(currentInputChar);


  if (key == 'A') {
    CLEAR_SEG;
    currentInputChar = '\0';
    currentState = STATE_IDLE;
    return;
  }

  if (key == '#' && currentInputChar != '\0') {
    hoursGap = currentInputChar - '0';
    gapInterval = hoursGap * TIMING;  // change to HOUR for real result

    CLEAR_SEG;
    digitalWrite(PIN_LED_RED, LOW);
    lockServo.write(UNLOCK);

    currentState = SETUP_ALARM;
  }
}

inline void handleSetupAlarm(char key) {
  show7Seg((periodsPerDay - periodsLeft + 1) + '0');

  if (blinkState) digitalWrite(PIN_LED_RED, HIGH);
  else digitalWrite(PIN_LED_RED, LOW);

  if (key == '#') {
    digitalWrite(PIN_LED_RED, LOW);
    CLEAR_SEG;
    lockServo.write(LOCK);

    startOfDayMillis = currentMillis;
    lastTickMillis = currentMillis;
    --periodsLeft;


    transitionToWorking();
  }
}

inline void handleWorking(char key) {
  if (checkAlarm()) return;

  if (key == 'A') {
    resetConfirmStartMillis = currentMillis;
    currentState = RESET_CONFIRM;
    return;  // Stop processing WORKING logic immediately
  }

  if (key == 'B' && periodsLeft > 0) {
    unsigned long targetMillis = (lastTickMillis + gapInterval);
    unsigned long timeLeftMillis = targetMillis - currentMillis;

    // Math: Divide by 3600000UL for Hours. (Change to 1000UL if testing in seconds!)
    int hoursRemaining = timeLeftMillis / TIMING;

    infoCharToShow = '0' + hoursRemaining;  // Convert number to character
    infoDisplayStartMillis = currentMillis;
    currentState = SHOW_INFO;
    return;
  }

  if (key == 'C') {
    infoCharToShow = '0' + periodsLeft;  // Convert number to character
    infoDisplayStartMillis = currentMillis;
    currentState = SHOW_INFO;
    return;
  }

  if (key == 'D') {
    isDHT_ON = !isDHT_ON;
    digitalWrite(PIN_BUZZER, !LOW);
    digitalWrite(PIN_LED_RED, LOW);
  }

  temp = dht.readTemperature();
  hum = dht.readHumidity();

  if (temp < 15. || temp > 25. || hum < 40. || hum > 50.) {
    blinkChar('E');
    if (isDHT_ON) {
      if (blinkState) digitalWrite(PIN_LED_RED, LOW);
      else digitalWrite(PIN_LED_RED, HIGH);

      if (blinkState && (currentMillis % 70 < 10)) digitalWrite(PIN_BUZZER, !HIGH);
      else digitalWrite(PIN_BUZZER, !LOW);
    }
  }
}

inline void handleAlarm(char key) {
  // Completely miss
  if (currentMillis - currentAlarmTriggeredMillis >= gapInterval) {
    digitalWrite(PIN_BUZZER, !LOW);
    lockServo.write(LOCK);  // Secure the medicine
    isDHT_ON = true;
    currentState = STATE_IDLE;  // Reset entirely
    return;
  }

  digitalWrite(PIN_LED_GREEN, LOW);
  if (blinkState) {
    digitalWrite(PIN_LED_RED, HIGH);
    CLEAR_SEG;
  } else {
    digitalWrite(PIN_LED_RED, LOW);
    show7Seg((periodsPerDay - periodsLeft + 1) + '0');
  }

  timeSinceAlarmed = currentMillis - currentAlarmTriggeredMillis;

  // Alarm Loop (alarm 10s & silent for 60s)
  if ((timeSinceAlarmed % (70 * SECOND)) < 10 * SECOND) {
    // Active Phase: First 10 seconds of the 70s loop
    if (blinkState) digitalWrite(PIN_BUZZER, !HIGH);
    else digitalWrite(PIN_BUZZER, !LOW);
  } else {
    // Silent Phase: The remaining 60 seconds
    digitalWrite(PIN_BUZZER, !LOW);
  }

  // Waiting for user to press '#' to take medicine
  if (key == '#') {
    digitalWrite(PIN_BUZZER, !LOW);
    digitalWrite(PIN_LED_RED, LOW);
    lockServo.write(LOCK);  // Lock box again
    CLEAR_SEG;

    --periodsLeft;
    lastTickMillis = currentMillis;  // Reset timer for next pill

    transitionToWorking();
  }
}

inline void handleResetConfirm(char key) {
  if (blinkState) {
    digitalWrite(PIN_LED_GREEN, HIGH);
    show7Seg('A');
  } else {
    digitalWrite(PIN_LED_GREEN, LOW);
    CLEAR_SEG;
  }

  // Alarm override
  if (checkAlarm()) return;

  // Reset Confirmed
  if (key == '#') {
    lockServo.write(LOCK);
    digitalWrite(PIN_BUZZER, !LOW);
    isDHT_ON = true;
    currentState = STATE_IDLE;
  }

  // No confirm for 5s
  else if ((currentMillis - resetConfirmStartMillis) >= (5 * SECOND))
    transitionToWorking();
}

inline void handleShowInfo() {
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_BUZZER, !LOW);
  show7Seg(infoCharToShow);

  if (checkAlarm()) return;

  if ((currentMillis - infoDisplayStartMillis) >= (2 * SECOND)) {
    transitionToWorking();
  }
}



// ==========================================
// 7-SEGMENT HELPER FUNCTIONS
// ==========================================

void setSeg(byte a, byte b, byte c, byte d, byte e, byte f, byte g) {
  digitalWrite(PIN_SEG_A, SEG_OFF | a);
  digitalWrite(PIN_SEG_B, SEG_OFF | b);
  digitalWrite(PIN_SEG_C, SEG_OFF | c);
  digitalWrite(PIN_SEG_D, SEG_OFF | d);
  digitalWrite(PIN_SEG_E, SEG_OFF | e);
  digitalWrite(PIN_SEG_F, SEG_OFF | f);
  digitalWrite(PIN_SEG_G, SEG_OFF | g);
}

void show7Seg(char c) {
  switch (c) {
    case '0': setSeg(1, 1, 1, 1, 1, 1, 0); break;
    case '1': setSeg(0, 1, 1, 0, 0, 0, 0); break;
    case '2': setSeg(1, 1, 0, 1, 1, 0, 1); break;
    case '3': setSeg(1, 1, 1, 1, 0, 0, 1); break;
    case '4': setSeg(0, 1, 1, 0, 0, 1, 1); break;
    case '5': setSeg(1, 0, 1, 1, 0, 1, 1); break;
    case '6': setSeg(1, 0, 1, 1, 1, 1, 1); break;
    case '7': setSeg(1, 1, 1, 0, 0, 0, 0); break;
    case '8': setSeg(1, 1, 1, 1, 1, 1, 1); break;
    case '9': setSeg(1, 1, 1, 1, 0, 1, 1); break;
    case '-': setSeg(0, 0, 0, 0, 0, 0, 1); break;
    case 'P': setSeg(1, 1, 0, 0, 1, 1, 1); break;
    case 'h': setSeg(0, 0, 1, 0, 1, 1, 1); break;
    case 'A': setSeg(1, 1, 1, 0, 1, 1, 1); break;
    case 'E': setSeg(1, 0, 0, 1, 1, 1, 1); break;
    default: CLEAR_SEG; break;  // Failsafe
  }
}

void blinkChar(char c) {
  if (blinkState) {
    show7Seg(c);
  } else {
    CLEAR_SEG;
  }
}