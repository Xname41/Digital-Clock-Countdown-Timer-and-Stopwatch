
#include <Wire.h>
#include <RTClib.h>

RTC_DS3231 rtc;

// ==================================================
// LED MATRIX 8x8
// ==================================================

const uint8_t columnPins[8] = {
  36, 39, 37, 30, 33, 32, 40, 42
};

const uint8_t rowPins[8] = {
  28, 38, 29, 34, 43, 31, 41, 35
};

// Директни регистри на портовете за бързо сканиране на матрицата.
// Съответствието е за Arduino Mega 2560 / ATmega2560.
volatile uint8_t* const columnPorts[8] = {
  &PORTC, &PORTG, &PORTC, &PORTC,
  &PORTC, &PORTC, &PORTG, &PORTL
};
const uint8_t columnMasks[8] = {
  _BV(1), _BV(2), _BV(0), _BV(7),
  _BV(4), _BV(5), _BV(1), _BV(7)
};
volatile uint8_t* const rowPorts[8] = {
  &PORTA, &PORTD, &PORTA, &PORTC,
  &PORTL, &PORTC, &PORTG, &PORTC
};
const uint8_t rowMasks[8] = {
  _BV(6), _BV(7), _BV(7), _BV(3),
  _BV(6), _BV(6), _BV(0), _BV(2)
};

// Честота на опресняване на матрицата
// Честотата се пази в десети от Hz: 500 = 50.0 Hz.
// Диапазон: 0.0–200.0 Hz, начална стойност: 50.0 Hz.
uint16_t matrixRefreshRateTenths = 500;

const uint16_t MIN_MATRIX_RATE_TENTHS = 0;
const uint16_t MAX_MATRIX_RATE_TENTHS = 2000;

// Под 50.0 Hz импулсът се ограничава до 312.5 us (625 timer ticks).
const uint16_t MATRIX_REFERENCE_RATE_TENTHS = 500;
const uint16_t MATRIX_ON_TICKS =
  F_CPU / (8UL * 64UL * 50UL);

// Timer1 е 16-битов. При честоти под приблизително 0.48 Hz
// периодът се разделя на последователни интервали до 65536 тика.
volatile uint32_t matrixTicksRemaining = 0;
volatile uint32_t matrixSlotTicks = 0;

volatile uint8_t currentLED = 0;
volatile bool matrixPulseMode = false;
volatile bool ledOnPhase = false;
volatile uint32_t matrixOnCompare = 0;
volatile uint32_t matrixOffCompare = 0;


// ==================================================
// 7-SEGMENT DISPLAY
// ==================================================

const byte NUM_DIGITS = 6;
const float refreshRateHz = 50.0;

const unsigned long DISPLAY_TIME_MS =
  1000.0 / (refreshRateHz * NUM_DIGITS);

const byte segmentPins[7] = {
  10, 8, 7, 9, 2, 6, 3
};

const byte digitPins[6] = {
  27, 26, 25, 24, 23, 22
};

const byte digitToSegment[10][7] = {
  {LOW, LOW, LOW, LOW, LOW, LOW, HIGH},
  {HIGH, LOW, LOW, HIGH, HIGH, HIGH, HIGH},
  {LOW, LOW, HIGH, LOW, LOW, HIGH, LOW},
  {LOW, LOW, LOW, LOW, HIGH, HIGH, LOW},
  {HIGH, LOW, LOW, HIGH, HIGH, LOW, LOW},
  {LOW, HIGH, LOW, LOW, HIGH, LOW, LOW},
  {LOW, HIGH, LOW, LOW, LOW, LOW, LOW},
  {LOW, LOW, LOW, HIGH, HIGH, HIGH, HIGH},
  {LOW, LOW, LOW, LOW, LOW, LOW, LOW},
  {LOW, LOW, LOW, LOW, HIGH, LOW, LOW}
};


// ==================================================
// BUTTONS
// ==================================================

const byte setButtonPin = 12;
const byte plusButtonPin = 13;
const byte minusButtonPin = 14;


// ==================================================
// TIME DATA
// ==================================================

byte hours = 12;
byte minutes = 0;
byte seconds = 0;

enum State {
  NORMAL,
  SET_HOURS,
  SET_MINUTES,
  SET_SECONDS,
  COUNTDOWN,
  SET_COUNTDOWN_HOURS,
  SET_COUNTDOWN_MINUTES,
  SET_COUNTDOWN_SECONDS,
  STOPWATCH
};

State mode = NORMAL;

unsigned long blinkTimer = 0;

byte currentDigit = 0;
bool blinkOn = true;

bool lastSetState = HIGH;
bool lastPlusState = HIGH;
bool lastMinusState = HIGH;

unsigned long setPressTime = 0;
bool setHeld = false;

unsigned long plusPressTime = 0;
bool plusHeld = false;

unsigned long minusPressTime = 0;
bool minusHeld = false;


// Таймери за повторение при задържане
unsigned long plusRepeatTimer = 0;
unsigned long minusRepeatTimer = 0;


// ==================================================
// COUNTDOWN
// ==================================================

byte countdownHours = 0;
byte countdownMinutes = 0;
byte countdownSeconds = 0;

uint32_t countdownRemainingMs = 0;
unsigned long countdownLastUpdate = 0;
bool countdownRunning = false;

// Изход за реле/аларма при достигане на нула.
const byte countdownRelayPin = 44;
bool countdownAlarmActive = false;

// Кратко съобщение при влизане в COUNTDOWN или STOPWATCH.
bool modeIntroActive = false;
byte modeIntroType = 0; // 1 = Countd, 2 = Chrono
unsigned long modeIntroUntil = 0;

void showModeIntro(byte introType) {
  modeIntroType = introType;
  modeIntroActive = true;
  modeIntroUntil = millis() + 1800UL;
}


// ==================================================
// STOPWATCH
// ==================================================

bool stopwatchRunning = false;

unsigned long stopwatchStartTime = 0;
unsigned long stopwatchElapsed = 0;


// ==================================================
// ESP32
// ==================================================

bool useESP32 = false;


// ==================================================
// MATRIX FREQUENCY CONTROL
// ==================================================

void scheduleMatrixInterval(uint32_t ticks) {
  if (ticks < 1UL) ticks = 1UL;
  uint32_t chunk = (ticks > 65536UL) ? 65536UL : ticks;
  matrixTicksRemaining = ticks - chunk;
  OCR1A = (uint16_t)(chunk - 1UL);
}

void setMatrixRefreshRate(uint16_t rateTenths) {

  if (rateTenths > MAX_MATRIX_RATE_TENTHS) {
    rateTenths = MAX_MATRIX_RATE_TENTHS;
  }

  matrixRefreshRateTenths = rateTenths;

  noInterrupts();

  TIMSK1 &= ~(1 << OCIE1A);
  TCCR1B = 0;

  // Изключване на всички LED-и.
  PORTA |= (_BV(6) | _BV(7));
  PORTD |= _BV(7);

  PORTC = (PORTC & ~(_BV(1) | _BV(0) | _BV(7) | _BV(4) | _BV(5)))
        | (_BV(3) | _BV(6) | _BV(2));

  PORTG = (PORTG & ~(_BV(2) | _BV(1))) | _BV(0);
  PORTL = (PORTL & ~_BV(7)) | _BV(6);

  currentLED = 0;
  ledOnPhase = false;
  matrixPulseMode = false;

  matrixTicksRemaining = 0;

  if (rateTenths == 0) {
    interrupts();
    return;
  }

  // Timer1 = 2 MHz (prescaler 8), 64 слота за един кадър.
  uint32_t slotPeriodTicks =
    (F_CPU * 10UL) / (8UL * 64UL * rateTenths);
  matrixSlotTicks = slotPeriodTicks;

  // От 50 до 200 Hz остава оригиналното еднофазно сканиране.
  // Под 50 Hz импулсът е фиксиран на 312.5 us.
  uint32_t offTicks = 0;

  if (rateTenths < MATRIX_REFERENCE_RATE_TENTHS && slotPeriodTicks > MATRIX_ON_TICKS) {
    offTicks = slotPeriodTicks - MATRIX_ON_TICKS;
  }

  // При пауза под 40 us се използва еднофазно сканиране.
  // 80 тика = 40 us при Timer1 = 2 MHz.
  const uint32_t MIN_OFF_TICKS = 80UL;

  if (rateTenths < MATRIX_REFERENCE_RATE_TENTHS && offTicks >= MIN_OFF_TICKS) {
    matrixPulseMode = true;
    matrixOnCompare = MATRIX_ON_TICKS - 1UL;
    matrixOffCompare = offTicks - 1UL;
  }

  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;

  if (matrixPulseMode) {
    // Първо изчакваме тъмната част на слота.
    scheduleMatrixInterval(offTicks);
  } else {
    // Оригинално еднофазно сканиране.
    scheduleMatrixInterval(slotPeriodTicks);
  }

  TIFR1 = (1 << OCF1A);

  TCCR1B |= (1 << WGM12);
  TCCR1B |= (1 << CS11);

  TIMSK1 |= (1 << OCIE1A);

  interrupts();
}

// ==================================================
// INCREASE / DECREASE MATRIX FREQUENCY
// ==================================================

void increaseMatrixRate() {

  if (matrixRefreshRateTenths < MAX_MATRIX_RATE_TENTHS) {

    setMatrixRefreshRate(matrixRefreshRateTenths + 1);
  }
}

void decreaseMatrixRate() {

  if (matrixRefreshRateTenths > MIN_MATRIX_RATE_TENTHS) {

    setMatrixRefreshRate(matrixRefreshRateTenths - 1);
  }
}


// ==================================================
// LED MATRIX INITIALIZATION
// ==================================================

void setupMatrixTimer() {

  for (uint8_t i = 0; i < 8; i++) {

    pinMode(columnPins[i], OUTPUT);
    pinMode(rowPins[i], OUTPUT);

    digitalWrite(columnPins[i], LOW);
    digitalWrite(rowPins[i], HIGH);
  }

  setMatrixRefreshRate(matrixRefreshRateTenths);
}


// ==================================================
// LED MATRIX INTERRUPT
// ==================================================

ISR(TIMER1_COMPA_vect) {

  // Ако интервалът е по-дълъг от обхвата на 16-битовия Timer1,
  // изчакваме оставащите части, преди да сменим състоянието на матрицата.
  if (matrixTicksRemaining > 0) {
    uint32_t chunk = (matrixTicksRemaining > 65536UL) ? 65536UL : matrixTicksRemaining;
    matrixTicksRemaining -= chunk;
    OCR1A = (uint16_t)(chunk - 1UL);
    return;
  }

  // 50.0–200.0 Hz: оригиналното еднофазно сканиране.
  // Под 50.0 Hz: двуфазно сканиране с импулс 312.5 us,
  // освен когато тъмната пауза е под безопасния праг.
  if (!matrixPulseMode) {

    PORTA |= (_BV(6) | _BV(7));
    PORTD |= _BV(7);

    PORTC = (PORTC & ~(_BV(1) | _BV(0) | _BV(7) | _BV(4) | _BV(5)))
          | (_BV(3) | _BV(6) | _BV(2));

    PORTG = (PORTG & ~(_BV(2) | _BV(1))) | _BV(0);
    PORTL = (PORTL & ~_BV(7)) | _BV(6);

    uint8_t row = currentLED >> 3;
    uint8_t col = currentLED & 0x07;

    *rowPorts[row] &= (uint8_t)~rowMasks[row];
    *columnPorts[col] |= columnMasks[col];

    currentLED++;
    if (currentLED >= 64) {
      currentLED = 0;
    }

    scheduleMatrixInterval(matrixSlotTicks);
    return;
  }

  if (ledOnPhase) {

    // Край на импулса: изключване на всички LED-и.
    PORTA |= (_BV(6) | _BV(7));
    PORTD |= _BV(7);

    PORTC = (PORTC & ~(_BV(1) | _BV(0) | _BV(7) | _BV(4) | _BV(5)))
          | (_BV(3) | _BV(6) | _BV(2));

    PORTG = (PORTG & ~(_BV(2) | _BV(1))) | _BV(0);
    PORTL = (PORTL & ~_BV(7)) | _BV(6);

    ledOnPhase = false;
    scheduleMatrixInterval(matrixOffCompare + 1UL);
  }
  else {

    // Край на тъмната пауза: включване на следващия LED.
    uint8_t row = currentLED >> 3;
    uint8_t col = currentLED & 0x07;

    *rowPorts[row] &= (uint8_t)~rowMasks[row];
    *columnPorts[col] |= columnMasks[col];

    currentLED++;
    if (currentLED >= 64) {
      currentLED = 0;
    }

    ledOnPhase = true;
    scheduleMatrixInterval(matrixOnCompare + 1UL);
  }
}

// ==================================================
// 7-SEGMENT DISPLAY FUNCTIONS
// ==================================================

void clearSegments() {

  for (byte i = 0; i < 7; i++) {
    digitalWrite(segmentPins[i], HIGH);
  }
}

void clearDigits() {

  for (byte i = 0; i < 6; i++) {
    digitalWrite(digitPins[i], LOW);
  }
}


// ==================================================
// SETUP
// ==================================================

void setup() {

  Wire.begin();

  rtc.begin();

  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  // 7-сегментен дисплей

  for (byte i = 0; i < 7; i++) {
    pinMode(segmentPins[i], OUTPUT);
  }

  for (byte i = 0; i < 6; i++) {
    pinMode(digitPins[i], OUTPUT);
  }

  // Бутони

  pinMode(setButtonPin, INPUT_PULLUP);
  pinMode(plusButtonPin, INPUT_PULLUP);
  pinMode(minusButtonPin, INPUT_PULLUP);

  // Релето/алармата е изключено при стартиране.
  pinMode(countdownRelayPin, OUTPUT);
  digitalWrite(countdownRelayPin, LOW);
  countdownAlarmActive = false;

  clearSegments();
  clearDigits();

  // ESP32 комуникация

  Serial1.begin(115200);

  // Стартиране на LED матрицата

  setupMatrixTimer();

  blinkTimer = millis();
}


// ==================================================
// MAIN LOOP
// ==================================================

void loop() {

  unsigned long now = millis();

  if (modeIntroActive &&
      (long)(now - modeIntroUntil) >= 0) {
    modeIntroActive = false;
  }


  // ----------------------------------------------
  // COUNTDOWN CALCULATION
  // ----------------------------------------------

  if (countdownRunning) {
    unsigned long delta = now - countdownLastUpdate;

    if (delta >= countdownRemainingMs) {
      countdownRemainingMs = 0;
      countdownRunning = false;

      // Активиране на релето/алармата при достигане на нула.
      countdownAlarmActive = true;
      digitalWrite(countdownRelayPin, HIGH);
    }
    else {
      countdownRemainingMs -= delta;
    }

    countdownLastUpdate = now;
  }


  // ----------------------------------------------
  // ESP32 TIME READING
  // ----------------------------------------------

  if (Serial1.available()) {

    String line = Serial1.readStringUntil('\n');

    line.trim();

    if (line.length() == 6) {

      // HHMMSS

      hours = (line[0] - '0') * 10 +
              (line[1] - '0');

      minutes = (line[2] - '0') * 10 +
                (line[3] - '0');

      seconds = (line[4] - '0') * 10 +
                (line[5] - '0');

      useESP32 = true;
    }

    else if (line.startsWith("RTC:") &&
             line.length() >= 10) {

      // RTC:HHMMSS

      String timeStr = line.substring(4, 10);

      byte h = (timeStr[0] - '0') * 10 +
               (timeStr[1] - '0');

      byte m = (timeStr[2] - '0') * 10 +
               (timeStr[3] - '0');

      byte s = (timeStr[4] - '0') * 10 +
               (timeStr[5] - '0');

      DateTime current = rtc.now();

      DateTime newTime(
        current.year(),
        current.month(),
        current.day(),
        h, m, s
      );

      rtc.adjust(newTime);
    }
  }


  // ----------------------------------------------
  // RTC TIME
  // ----------------------------------------------

  if (!useESP32 &&
      mode != SET_HOURS &&
      mode != SET_MINUTES &&
      mode != SET_SECONDS) {

    DateTime nowRTC = rtc.now();

    hours = nowRTC.hour();
    minutes = nowRTC.minute();
    seconds = nowRTC.second();
  }


  // ----------------------------------------------
  // BLINK TIMER
  // ----------------------------------------------

  if (now - blinkTimer > 500) {

    blinkOn = !blinkOn;

    blinkTimer = now;
  }


  // ----------------------------------------------
  // SET BUTTON
  // ----------------------------------------------

  bool setState = digitalRead(setButtonPin);

  if (setState != lastSetState) {

    lastSetState = setState;

    if (setState == LOW) {

      setPressTime = now;
    }

    else {

      if (!setHeld && now - setPressTime < 1000) {

        if (mode == NORMAL) {
          // Часовник -> COUNTDOWN
          mode = COUNTDOWN;
          showModeIntro(1);
        }

        else if (mode == COUNTDOWN) {
          // COUNTDOWN -> хронометър.
          // И двата брояча запазват състоянието си и работят във фонов режим.
          mode = STOPWATCH;
          showModeIntro(2);
        }

        else if (mode == STOPWATCH) {
          // Хронометър -> часовник. Хронометърът продължава във фонов режим.
          mode = NORMAL;
        }

        else if (mode == SET_HOURS) {

          mode = SET_MINUTES;
        }

        else if (mode == SET_MINUTES) {

          mode = SET_SECONDS;
        }

        else if (mode == SET_SECONDS) {
          mode = NORMAL;

          // Записване на времето в RTC
          DateTime current = rtc.now();

          DateTime newTime(
            current.year(),
            current.month(),
            current.day(),
            hours,
            minutes,
            seconds
          );

          rtc.adjust(newTime);
        }

        else if (mode == SET_COUNTDOWN_HOURS) {
          mode = SET_COUNTDOWN_MINUTES;
        }

        else if (mode == SET_COUNTDOWN_MINUTES) {
          mode = SET_COUNTDOWN_SECONDS;
        }

        else if (mode == SET_COUNTDOWN_SECONDS) {
          countdownRemainingMs =
            ((uint32_t)countdownHours * 3600UL +
             (uint32_t)countdownMinutes * 60UL +
             countdownSeconds) * 1000UL;

          countdownRunning = false;
          plusHeld = false;
          minusHeld = false;
          mode = COUNTDOWN;
        }
      }

      setHeld = false;
    }
  }


  if (setState == LOW &&
      now - setPressTime > 1000 &&
      (mode == NORMAL || mode == COUNTDOWN)) {

    if (mode == NORMAL) {
      mode = SET_HOURS;
    }
    else {
      countdownRunning = false;
      plusHeld = false;
      minusHeld = false;

      // Ако броячът е спрян по средата, настройката започва
      // от оставащото време.
      if (countdownRemainingMs > 0) {
        uint32_t remainingSeconds = countdownRemainingMs / 1000UL;
        countdownHours = remainingSeconds / 3600UL;
        countdownMinutes = (remainingSeconds / 60UL) % 60UL;
        countdownSeconds = remainingSeconds % 60UL;
      }

      mode = SET_COUNTDOWN_HOURS;
    }

    setHeld = true;
  }


  // ----------------------------------------------
  // PLUS BUTTON
  // ----------------------------------------------

  bool plusState = digitalRead(plusButtonPin);

  if (plusState != lastPlusState) {

    lastPlusState = plusState;

    if (plusState == LOW) {

      plusPressTime = now;
      plusHeld = false;

      // В COUNTDOWN PLUS стартира броенето веднага.
      // След достигане на нула се зарежда отново зададеното време.
      if (mode == COUNTDOWN) {
        if (!countdownRunning) {
          if (countdownRemainingMs == 0) {
            countdownRemainingMs =
              ((uint32_t)countdownHours * 3600UL +
               (uint32_t)countdownMinutes * 60UL +
               countdownSeconds) * 1000UL;
          }

          if (countdownRemainingMs > 0) {
            countdownRunning = true;
            countdownLastUpdate = now;
          }
        }

        plusHeld = true; // няма автоповторение в COUNTDOWN
      }

      plusRepeatTimer = now + 700;
    }

    else {

      // Кратко натискане: действие при отпускане
      if (!plusHeld && now - plusPressTime < 700) {

        if (mode == SET_HOURS) {
          hours = (hours + 1) % 24;
        }
        else if (mode == SET_MINUTES) {
          minutes = (minutes + 1) % 60;
        }
        else if (mode == SET_SECONDS) {
          seconds = (seconds + 1) % 60;
        }
        else if (mode == SET_COUNTDOWN_HOURS) {
          countdownHours = (countdownHours + 1) % 100;
        }
        else if (mode == SET_COUNTDOWN_MINUTES) {
          countdownMinutes = (countdownMinutes + 1) % 60;
        }
        else if (mode == SET_COUNTDOWN_SECONDS) {
          countdownSeconds = (countdownSeconds + 1) % 60;
        }
        else if (mode == STOPWATCH) {

          if (!stopwatchRunning) {
            stopwatchRunning = true;
            stopwatchStartTime = now - stopwatchElapsed;
          }
          else {
            stopwatchRunning = false;
            stopwatchElapsed = now - stopwatchStartTime;
          }
        }
        else if (mode == NORMAL) {
          increaseMatrixRate();
        }
      }
    }
  }

  // Автоматично повторение при задържане:
  // първо след 700 ms, след това през 150 ms
  if (plusState == LOW &&
      !plusHeld &&
      (long)(now - plusRepeatTimer) >= 0) {

    plusHeld = true;

    if (mode == NORMAL) {
      increaseMatrixRate();
    }
    else if (mode == SET_HOURS) {
      hours = (hours + 1) % 24;
    }
    else if (mode == SET_MINUTES) {
      minutes = (minutes + 1) % 60;
    }
    else if (mode == SET_SECONDS) {
      seconds = (seconds + 1) % 60;
    }
    else if (mode == SET_COUNTDOWN_HOURS) {
      countdownHours = (countdownHours + 1) % 100;
    }
    else if (mode == SET_COUNTDOWN_MINUTES) {
      countdownMinutes = (countdownMinutes + 1) % 60;
    }
    else if (mode == SET_COUNTDOWN_SECONDS) {
      countdownSeconds = (countdownSeconds + 1) % 60;
    }

    plusRepeatTimer += 150;
  }
  else if (plusState == LOW &&
           plusHeld &&
           (long)(now - plusRepeatTimer) >= 0) {

    if (mode == NORMAL) {
      increaseMatrixRate();
    }
    else if (mode == SET_HOURS) {
      hours = (hours + 1) % 24;
    }
    else if (mode == SET_MINUTES) {
      minutes = (minutes + 1) % 60;
    }
    else if (mode == SET_SECONDS) {
      seconds = (seconds + 1) % 60;
    }
    else if (mode == SET_COUNTDOWN_HOURS) {
      countdownHours = (countdownHours + 1) % 100;
    }
    else if (mode == SET_COUNTDOWN_MINUTES) {
      countdownMinutes = (countdownMinutes + 1) % 60;
    }
    else if (mode == SET_COUNTDOWN_SECONDS) {
      countdownSeconds = (countdownSeconds + 1) % 60;
    }

    plusRepeatTimer += 150;
  }


  // ----------------------------------------------
  // MINUS BUTTON
  // ----------------------------------------------

  bool minusState = digitalRead(minusButtonPin);

  if (minusState != lastMinusState) {

    lastMinusState = minusState;

    if (minusState == LOW) {

      minusPressTime = now;
      minusHeld = false;

      // В COUNTDOWN:
      // - ако броенето работи, MINUS го спира;
      // - ако броенето е спряло и алармата е активна,
      //   следващото натискане изключва релето.
      if (mode == COUNTDOWN) {
        if (countdownRunning) {
          countdownRunning = false;
        }
        else if (countdownAlarmActive) {
          countdownAlarmActive = false;
          digitalWrite(countdownRelayPin, LOW);
        }

        minusHeld = true; // няма автоповторение в COUNTDOWN
      }

      minusRepeatTimer = now + 700;
    }

    else {

      // Кратко натискане: действие при отпускане
      if (!minusHeld && now - minusPressTime < 700) {

        if (mode == SET_HOURS) {
          hours = (hours + 23) % 24;
        }
        else if (mode == SET_MINUTES) {
          minutes = (minutes + 59) % 60;
        }
        else if (mode == SET_SECONDS) {
          seconds = (seconds + 59) % 60;
        }
        else if (mode == SET_COUNTDOWN_HOURS) {
          countdownHours = (countdownHours + 99) % 100;
        }
        else if (mode == SET_COUNTDOWN_MINUTES) {
          countdownMinutes = (countdownMinutes + 59) % 60;
        }
        else if (mode == SET_COUNTDOWN_SECONDS) {
          countdownSeconds = (countdownSeconds + 59) % 60;
        }
        else if (mode == STOPWATCH) {
          stopwatchRunning = false;
          stopwatchElapsed = 0;
        }
        else if (mode == NORMAL) {
          decreaseMatrixRate();
        }
      }
    }
  }

  // Автоматично повторение при задържане:
  // първо след 700 ms, след това през 150 ms
  if (minusState == LOW &&
      !minusHeld &&
      (long)(now - minusRepeatTimer) >= 0) {

    minusHeld = true;

    if (mode == NORMAL) {
      decreaseMatrixRate();
    }
    else if (mode == SET_HOURS) {
      hours = (hours + 23) % 24;
    }
    else if (mode == SET_MINUTES) {
      minutes = (minutes + 59) % 60;
    }
    else if (mode == SET_SECONDS) {
      seconds = (seconds + 59) % 60;
    }
    else if (mode == SET_COUNTDOWN_HOURS) {
      countdownHours = (countdownHours + 99) % 100;
    }
    else if (mode == SET_COUNTDOWN_MINUTES) {
      countdownMinutes = (countdownMinutes + 59) % 60;
    }
    else if (mode == SET_COUNTDOWN_SECONDS) {
      countdownSeconds = (countdownSeconds + 59) % 60;
    }

    minusRepeatTimer += 150;
  }
  else if (minusState == LOW &&
           minusHeld &&
           (long)(now - minusRepeatTimer) >= 0) {

    if (mode == NORMAL) {
      decreaseMatrixRate();
    }
    else if (mode == SET_HOURS) {
      hours = (hours + 23) % 24;
    }
    else if (mode == SET_MINUTES) {
      minutes = (minutes + 59) % 60;
    }
    else if (mode == SET_SECONDS) {
      seconds = (seconds + 59) % 60;
    }
    else if (mode == SET_COUNTDOWN_HOURS) {
      countdownHours = (countdownHours + 99) % 100;
    }
    else if (mode == SET_COUNTDOWN_MINUTES) {
      countdownMinutes = (countdownMinutes + 59) % 60;
    }
    else if (mode == SET_COUNTDOWN_SECONDS) {
      countdownSeconds = (countdownSeconds + 59) % 60;
    }

    minusRepeatTimer += 150;
  }


  // ----------------------------------------------
  // STOPWATCH CALCULATION
  // ----------------------------------------------

  // Хронометърът се актуализира независимо от избрания режим на дисплея.
  // При връщане към STOPWATCH се показва актуалното изминало време.
  unsigned long elapsed = stopwatchElapsed;

  if (stopwatchRunning) {
    elapsed = now - stopwatchStartTime;
  }


  // ----------------------------------------------
  // DISPLAY MODE SELECTION
  // ----------------------------------------------

  // При натиснат PLUS или MINUS в NORMAL
  // се показва честотата вместо часа.

  bool showFrequency =
    (mode == NORMAL &&
     (plusState == LOW || minusState == LOW));


  // ----------------------------------------------
  // 7-SEGMENT DISPLAY REFRESH
  // ----------------------------------------------

  clearSegments();

  clearDigits();

  byte digitValue = 0;

  bool shouldDisplay = true;

  bool blankDigit = false;
  bool showModeText = modeIntroActive &&
                      ((modeIntroType == 1 && mode == COUNTDOWN) ||
                       (modeIntroType == 2 && mode == STOPWATCH));

  // Сегменти a,b,c,d,e,f,g; LOW = включен сегмент.
  // Буквите са приблизителни, тъй като дисплеят е 7-сегментен.
  byte introSegments[7] = {
    HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH
  };

  if (showModeText) {
    byte letter = 0;

    // Countd = C o u n t d; Chrono = C h r o n o
    if (modeIntroType == 1) {
      const byte countd[6] = {0, 1, 2, 3, 4, 5};
      letter = countd[currentDigit];
    } else {
      const byte chrono[6] = {0, 6, 7, 1, 3, 1};
      letter = chrono[currentDigit];
    }

    const byte glyphs[8][7] = {
      // C
      {LOW, HIGH, HIGH, LOW, LOW, LOW, HIGH},
      // o
      {HIGH, HIGH, LOW, LOW, LOW, HIGH, LOW},
      // u
      {HIGH, HIGH, LOW, LOW, LOW, HIGH, HIGH},
      // n
      {HIGH, HIGH, LOW, HIGH, LOW, HIGH, LOW},
      // t
      {HIGH, HIGH, HIGH, LOW, LOW, LOW, LOW},
      // d
      {HIGH, LOW, LOW, LOW, LOW, HIGH, LOW},
      // h
      {HIGH, HIGH, LOW, HIGH, LOW, LOW, LOW},
      // r
      {HIGH, HIGH, HIGH, HIGH, LOW, HIGH, LOW}
    };

    for (byte i = 0; i < 7; i++) {
      introSegments[i] = glyphs[letter][i];
    }
  }


  if (showModeText) {
    // По време на надписа не се показват числата.
  }
  else if (showFrequency) {

    // Изчисляване на позицията на цифрата

    uint32_t divisor = 1;

    for (byte i = currentDigit + 1; i < 6; i++) {
      divisor *= 10;
    }

    digitValue =
      (matrixRefreshRateTenths / divisor) % 10;

    // Показва се стойността в десети от Hz без десетична точка:
    // 50.0 Hz се изобразява като 500, 12.3 Hz като 123.
    // Премахване на водещите нули.
    blankDigit =
      (matrixRefreshRateTenths < divisor);

    // При 0.0 Hz показваме една нула вместо празен дисплей.
    if (matrixRefreshRateTenths == 0 && currentDigit == 5) {
      blankDigit = false;
    }
  }


  else if (mode == COUNTDOWN ||
           mode == SET_COUNTDOWN_HOURS ||
           mode == SET_COUNTDOWN_MINUTES ||
           mode == SET_COUNTDOWN_SECONDS) {

    byte displayHours = countdownHours;
    byte displayMinutes = countdownMinutes;
    byte displaySeconds = countdownSeconds;

    if (mode == COUNTDOWN) {
      uint32_t remainingSeconds = countdownRemainingMs / 1000UL;
      displayHours = remainingSeconds / 3600UL;
      displayMinutes = (remainingSeconds / 60UL) % 60UL;
      displaySeconds = remainingSeconds % 60UL;
    }

    switch (currentDigit) {
      case 0:
        digitValue = displayHours / 10;
        break;
      case 1:
        digitValue = displayHours % 10;
        break;
      case 2:
        digitValue = displayMinutes / 10;
        break;
      case 3:
        digitValue = displayMinutes % 10;
        break;
      case 4:
        digitValue = displaySeconds / 10;
        break;
      case 5:
        digitValue = displaySeconds % 10;
        break;
    }
  }


  else if (mode == STOPWATCH) {

    byte m = (elapsed / 60000UL) % 100;
    byte s = (elapsed / 1000UL) % 60;
    byte ms = (elapsed / 10UL) % 100;

    switch (currentDigit) {
      case 0:
        digitValue = m / 10;
        break;
      case 1:
        digitValue = m % 10;
        break;
      case 2:
        digitValue = s / 10;
        break;
      case 3:
        digitValue = s % 10;
        break;
      case 4:
        digitValue = ms / 10;
        break;
      case 5:
        digitValue = ms % 10;
        break;
    }
  }


  else {

    switch (currentDigit) {

      case 0:
        digitValue = hours / 10;
        break;

      case 1:
        digitValue = hours % 10;
        break;

      case 2:
        digitValue = minutes / 10;
        break;

      case 3:
        digitValue = minutes % 10;
        break;

      case 4:
        digitValue = seconds / 10;
        break;

      case 5:
        digitValue = seconds % 10;
        break;
    }
  }


  // ----------------------------------------------
  // DISPLAY BLINK CONTROL
  // ----------------------------------------------

  if (!showFrequency) {

    if (mode == SET_HOURS &&
        (currentDigit == 0 || currentDigit == 1)) {

      shouldDisplay = blinkOn || plusHeld || minusHeld;
    }

    else if (mode == SET_MINUTES &&
             (currentDigit == 2 || currentDigit == 3)) {

      shouldDisplay = blinkOn || plusHeld || minusHeld;
    }

    else if (mode == SET_COUNTDOWN_HOURS &&
             (currentDigit == 0 || currentDigit == 1)) {

      shouldDisplay = blinkOn || plusHeld || minusHeld;
    }

    else if (mode == SET_COUNTDOWN_MINUTES &&
             (currentDigit == 2 || currentDigit == 3)) {

      shouldDisplay = blinkOn || plusHeld || minusHeld;
    }

    else if ((mode == SET_SECONDS ||
              mode == SET_COUNTDOWN_SECONDS) &&
             (currentDigit == 4 || currentDigit == 5)) {

      shouldDisplay = blinkOn || plusHeld || minusHeld;
    }

    else if (mode != NORMAL &&
             mode != COUNTDOWN &&
             mode != STOPWATCH) {

      shouldDisplay = false;
    }

    // Водещата нула на часовете остава скрита
    // както в режим CLOCK (NORMAL), така и в режим COUNTDOWN.

    if (!showModeText &&
        (mode == NORMAL || mode == COUNTDOWN) &&
        currentDigit == 0 &&
        digitValue == 0) {

      blankDigit = true;
    }
  }


  // ----------------------------------------------
  // DISPLAY OUTPUT
  // ----------------------------------------------

  if (shouldDisplay && !blankDigit) {

    for (byte i = 0; i < 7; i++) {

      digitalWrite(
        segmentPins[i],
        showModeText
          ? introSegments[i]
          : digitToSegment[digitValue][i]
      );
    }

    digitalWrite(digitPins[currentDigit], HIGH);
  }


  // Следващ разряд

  currentDigit = (currentDigit + 1) % 6;

  delay(DISPLAY_TIME_MS);
}
