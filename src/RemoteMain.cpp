#include "RemoteMain.h"
#include <Arduino.h>
#include <EEPROM.h>
#include <EasyButton.h>
#include <RF24.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <avr/io.h>

static TFT_eSPI tft = TFT_eSPI();

// Button instances with 50ms debounce time
EasyButton buttonT(ButtonTPin, 50, false, false);
EasyButton buttonH(ButtonHPin, 50, false, false);
EasyButton buttonM(ButtonMPin, 50, true, true);

// Radio configuration
RF24 radio(9, 10);
byte addresses[][6]{"Trans", "Recvr"};

// Display layout configuration
uint8_t leftBoxWidth = 120;
// Position arrays
int16_t lineVPosition[] = {posV1, posV2, posV3, posV4,  posV5, posV6,
                           posV7, posV8, posV9, posV10, posV11};
int16_t lineSmallLettersPosition[] = {posV1,  posVl2, posVl3, posVl4, posVl5,
                                      posVl6, posVl7, posVl8, posVl9, posVl10};
int16_t lineHPosition[] = {posH1, posH2};
// Timeout configuration for crash detection
const int crashTimeout = 60;
// Reset function definition
void (*resetFunc)(void) = 0;
// Menu configuration arrays
int startValues[7] = {3, 3, 3, 0, 0, 79, 91};
const int valueSpace[7] = {20, 20, 20, 1, 100, 86, 96};
const byte valueIncrement[7] = {1, 1, 1, 1, 5, 1, 1};
// PROGMEM strings
const char MAN_STR[] PROGMEM = "man";
const char AUTO_STR[] PROGMEM = "aut";
const char ON_STR[] PROGMEM = "on ";
const char OFF_STR[] PROGMEM = "off";
const char MAX_STR[] PROGMEM = "max";
const char WAITING_MSG[] PROGMEM = "Waiting for destila...";
const char CONNECTED_MSG[] PROGMEM = "Connected to Destila!";
const char LABEL_TP[] PROGMEM = "Tp";
const char LABEL_TO[] PROGMEM = "To";
const char LABEL_VYKON[] PROGMEM = "Vykon";
const char LABEL_DELTA[] PROGMEM = "Delta";
const char LABEL_TIME[] PROGMEM = "Time";
const char LABEL_TARGET[] PROGMEM = "Target Dt";
const char LABEL_BOILING[] PROGMEM = "Boiling";
const char LABEL_DOKAP[] PROGMEM = "Dokap";
const char LABEL_RIADENIE[] PROGMEM = "Riadenie";
const char LABEL_HEATER[] PROGMEM = "heater";
const char LABEL_PUMP[] PROGMEM = "pump";
const char MENU_DT1[] PROGMEM = "Dt1";
const char MENU_DT2[] PROGMEM = "Dt2";
const char MENU_DT3[] PROGMEM = "Dt3";
const char MENU_MA[] PROGMEM = "m/a";
const char MENU_VYK[] PROGMEM = "vyk";
const char MENU_SOB[] PROGMEM = "SoB";
const char MENU_SOD[] PROGMEM = "SoD";
const char LABEL_TEMP[] PROGMEM = "Temp";
const char LABEL_HUM[] PROGMEM = "Hum";
const char LABEL_CO2[] PROGMEM = "CO2";
const char LABEL_VENTTIME[] PROGMEM = "VTime";
const char LABEL_HUMTIME[] PROGMEM = "HTime";
const char LABEL_PROCESTIME[] PROGMEM = "ProcesTime";
const char LABEL_RELAY[] PROGMEM = "Relay";
const char LABEL_HUMIDITY[] PROGMEM = "Hum";
const char LABEL_STATUS[] PROGMEM = "Status";

// const uint16_t SAVE_INTERVAL = 900; // 15 minutes in seconds
// const uint8_t TEMP_LOG_SIZE = 96;   // 24h of data
// const uint16_t TEMP_LOG_START = 0;  // EEPROM start address

// Display layout configuration
const uint8_t margin = 5;
const uint8_t posH1 = 10;  // margin + 5
const uint8_t posH2 = 132; // margin + leftBoxWidth + margin + 2
// Vertical positions for main elements
const int posV1 = 13;   // margin + 8
const int posV2 = 48;   // posV1 + 35
const int posV3 = 83;   // posV2 + 35
const int posV4 = 118;  // posV3 + 35
const int posV5 = 153;  // posV4 + 35
const int posV6 = 175;  // posV5 + 22
const int posV7 = 197;  // posV6 + 22
const int posV8 = 219;  // posV7 + 22
const int posV9 = 241;  // posV8 + 22
const int posV10 = 263; // posV9 + 22
const int posV11 = 285; // posV10 + 22
// Vertical positions for small letters
const int posVl2 = 55;   // margin + 10 + 45
const int posVl3 = 100;  // posVl2 + 45
const int posVl4 = 145;  // posVl3 + 45
const int posVl5 = 190;  // posVl4 + 45
const int posVl6 = 235;  // posVl5 + 45
const int posVl7 = 280;  // posVl6 + 45
const int posVl8 = 325;  // posVl7 + 45
const int posVl9 = 370;  // posVl8 + 45
const int posVl10 = 415; // posVl9 + 45
// Status change flags
const byte TEMP_CHANGE = B00000001;
const byte TARGET_CHANGE = B00000010;
const byte POWER_CHANGE = B00000100;
const byte DELTA_CHANGE = B00001000;
const byte STATUS_CHANGE = B00010000;
const byte BOILING_CHANGE = B01000000;
const byte TIME_CHANGE = B10000000;
const uint32_t SAVE_INTERVAL = 60000 * 15; // 15 minutes in seconds
const uint8_t TEMP_LOG_SIZE = 96;

const PROGMEM uint8_t ALARM_TEMPS[] = {
    30,  // WARNING_TEMP_VAPOR
    98,  // CRITICAL_TEMP_VAPOR
    140, // WARNING_TEMP_OIL
    150  // CRITICAL_TEMP_OIL
};

const PROGMEM uint16_t ALARM_PARAMS[] = {
    4,  1000, 1000, // Warning alarm: beeps, period, frequency
    40, 200,  1000  // Critical alarm: beeps, period, frequency
};

const char *const menuItems[7] PROGMEM = {MENU_DT1, MENU_DT2, MENU_DT3, MENU_MA,
                                          MENU_VYK, MENU_SOB, MENU_SOD};
char buffer[5];

enum BrowsePage : byte {
  BROWSE_PAGE_LIVE = 0,
  BROWSE_PAGE_ERRORS = 1,
  BROWSE_PAGE_COUNT = 2,
};

struct ErrorEvent {
  unsigned long timestamp;
  byte eventId;
};

// State variables
byte idx;
byte previdx;
bool changeFlag = 0;
byte changeNumber;
byte level;
byte prevlevel;
bool levelChange;
// Test variables
byte testState = 0;
unsigned long testTimer = 0;
bool runTests = true;
bool radioConnectionActive = false;
const unsigned long BUTTON_M_SHORT_MS = 500;
const unsigned long BUTTON_M_LONG_MS = 1000;
const int BUTTON_M_PRESSED_LEVEL = HIGH;
const byte RAPID_DELTA_THRESHOLD = 10;
const byte HIGH_OIL_THRESHOLD = 118;
const byte ERROR_LOG_SIZE = 5;
ErrorEvent errorLog[ERROR_LOG_SIZE];
byte errorLogWriteIndex = 0;
byte errorLogCount = 0;
byte browsePage = BROWSE_PAGE_LIVE;
byte prevBrowsePage = 255;
bool browsePageDirty = true;
// Data instances
union deviceData dataFromDevice;
union deviceData previousData;
recStruct dataToSwitchingUnit;

void logErrorEvent(byte eventId);
void renderBrowsePage();
void displayErrorLog();
const char *errorEventLabel(byte eventId);
void setBrowsePage(byte newPage);

// Rest of your implementation code follows...

void setup() {
  Serial.begin(115200);

  // Initialize button pins and interrupts
  pinMode(ButtonTPin, INPUT);
  pinMode(ButtonHPin, INPUT);
  pinMode(ButtonMPin, INPUT_PULLUP);

  buttonT.begin();
  buttonH.begin();
  buttonM.begin();

  buttonT.onPressed(buttonTPressed);
  buttonT.onPressedFor(2000, buttonTPressedTwoSeconds);
  buttonT.enableInterrupt(buttonTISR);

  buttonH.onPressed(buttonHPressed);
  buttonH.onPressedFor(2000, buttonHPressedTwoSeconds);
  buttonH.enableInterrupt(buttonHISR);

  // Initialize TFT display - TFT_eSPI handles its own transactions
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  txtBox(0, 120, 20, "WAITING FOR DEVICE");

  // Initialize radio - RF24 library manages its own SPI transactions
  delay(100);
  radioSetup();

  // Connection loop - wait for first packet
  uint8_t radioStatus = 0;
  do {
    radioStatus = receiver();
    delay(100);
  } while (radioStatus == 0);

  // Display connection message - TFT_eSPI handles its own transactions
  switch (dataFromDevice.destila.deviceType) {
  case DEVICE_DESTILA:
    txtBox(0, 120, 20, "CONNECTED_TO_DESTILA");
    break;
  case DEVICE_MUSHROOM:
    txtBox(0, 120, 20, "CONNECTED_MUSHROOM");
    break;
  case DEVICE_GREENHOUSE:
    txtBox(0, 120, 20, "CONNECTED_GREENHOUSE");
    break;
  case DEVICE_DRYROOM:
  case DEVICE_STORAGE:
  case DEVICE_LABORATORY:
  case DEVICE_GROWROOM:
  case DEVICE_CHAMBER:
    txtBox(0, 120, 20, "CONNECTED_DEVICE");
    break;
  }

  delay(1000);

  previousData = dataFromDevice;
  initDeviceParameters();
}

void loop(void) {

  buttonT.update();
  buttonH.update();
  buttonM.update();

  static bool buttonMRawInit = false;
  static int prevButtonMRaw = HIGH;
  static bool buttonMPressActive = false;
  static unsigned long buttonMPressStartMs = 0;
  int buttonMRaw = digitalRead(ButtonMPin);

  if (!buttonMRawInit) {
    prevButtonMRaw = buttonMRaw;
    buttonMRawInit = true;
  } else if (buttonMRaw != prevButtonMRaw) {
    if (buttonMRaw == BUTTON_M_PRESSED_LEVEL) {
      buttonMPressStartMs = millis();
      buttonMPressActive = true;
      Serial.print("M PRESS start=");
      Serial.println(buttonMPressStartMs);
    } else if (buttonMPressActive) {
      const unsigned long releaseMs = millis();
      const unsigned long durationMs = releaseMs - buttonMPressStartMs;

      Serial.print("M RELEASE duration=");
      Serial.print(durationMs);

      if (durationMs <= BUTTON_M_SHORT_MS) {
        Serial.println(" class=SHORT");
        buttonMPressed();
      } else if (durationMs >= BUTTON_M_LONG_MS) {
        Serial.println(" class=LONG");
        buttonMPressedTwoSeconds();
      } else {
        Serial.println(" class=NONE");
      }

      buttonMPressActive = false;
    }

    prevButtonMRaw = buttonMRaw;
  }

  uint8_t radioStatus = 0;
  static bool oneShotSwitch = 0;
  static unsigned long signal_time = 0;
  radioStatus = receiver();
  unsigned long currentTime = round(millis() / 1000);

  if (radioStatus) {
    changeNumber = compareValuesToDisplay();
    signal_time = currentTime;
  } else if ((currentTime - signal_time) > crashTimeout && debug == 0) {
    beeper(1000, 300, 2000);
    resetFunc();
  }

  if (oneShotSwitch == 0) initScreens();
  if (oneShotSwitch == 1) deviceCode();

  oneShotSwitch = 1;
}

void buttonHPressedTwoSeconds() {
  // Level transitions are handled by Button M short/long press.
  while (buttonH.isPressed())
    delay(200);
}

void buttonTPressedTwoSeconds() {
  // Level transitions are handled by Button M short/long press.
  while (buttonT.isPressed())
    delay(200);
}

void buttonTPressed() {
  if (level == 0) {
    setBrowsePage((browsePage + 1) % BROWSE_PAGE_COUNT);
    beep();
    return;
  }

  if (level == 1 && idx >= 1) idx = idx - 1;

  if (level == 2) {
    if (startValues[idx] >= valueIncrement[idx])
      startValues[idx] = startValues[idx] - valueIncrement[idx];
    else
      startValues[idx] = 0;
  }

  beep();
  changeFlag = HIGH;
}

void buttonHPressed() {
  if (level == 0) {
    setBrowsePage((browsePage + BROWSE_PAGE_COUNT - 1) % BROWSE_PAGE_COUNT);
    beep();
    return;
  }

  if (level == 1 && idx <= 5) idx = idx + 1;

  if (level == 2) {
    if (startValues[idx] <= valueSpace[idx] - valueIncrement[idx])
      startValues[idx] = startValues[idx] + valueIncrement[idx];
    else
      startValues[idx] = valueSpace[idx];
  }

  beep();
  changeFlag = HIGH;
}

void buttonMPressedTwoSeconds() {
  if (level > 0) {
    prevlevel = level;
    level = level - 1;
    levelChange = HIGH;
    beep();

    Serial.print("M ACTION long BACK level=");
    Serial.println(level);
  }
}

void buttonMPressed() {
  if (level < 2) {
    prevlevel = level;
    level = level + 1;
    levelChange = HIGH;
    beep();

    Serial.print("M ACTION short NEXT level=");
    Serial.println(level);
  } else {
    // In edit mode, short press confirms and returns to browse level.
    prevlevel = level;
    level = 1;
    levelChange = HIGH;
    beep();

    Serial.println("M ACTION short CONFIRM level=1");
  }
}

// Monitor inactivity time and return to lower level after timeout

void buttonTISR() { buttonT.read(); }

void buttonHISR() { buttonH.read(); }

int menuEnd(unsigned long endtime, int CurrentLevel, byte _idx) {
  static unsigned long startime;
  static boolean swtc;
  static byte _previdx;
  static unsigned long prevtimer;

  if (_previdx != _idx) {
    startime = millis();
    _previdx = _idx;
    swtc = LOW;
  }

  if (swtc == LOW) {
    if (buttonT.isReleased() && buttonH.isReleased()) {
      startime = millis();
      swtc = HIGH;
    }
  }

  if (swtc == HIGH) {
    if (millis() - startime >= endtime) {
      swtc = LOW;
      prevlevel = CurrentLevel;
      CurrentLevel = CurrentLevel - 1;
      startime = millis();
    }
  }

  if ((millis() - prevtimer) >= 3000) {
    prevtimer = millis();
    debugPrint(" remote line 272 idx = ");
    debugPrint(_idx);
    debugPrint("previdx = ");
    debugPrintln(_previdx);
  }

  return CurrentLevel;
}
// Handle level 0 operations - display received data
void levelZero() {
  if (levelChange == 1 || prevBrowsePage != browsePage ||
      (browsePage == BROWSE_PAGE_ERRORS && browsePageDirty)) {
    renderBrowsePage();
  }

  if (browsePage == BROWSE_PAGE_LIVE && changeNumber != 0) {
    levelZeroDisplay(changeNumber);
    // Serial.print("line 241 vykon for unit =");
    // Serial.println(dataFromDevice.destila.vykon, DEC);
  }
}

// Handle level 1 operations - parameter selection
void levelOne() {
  SPI.end();

  if (levelChange == HIGH) {
    if (prevlevel == 0) {

      SPI.end();
      startValues[3] = (dataFromDevice.destila.indik & B100) ? 1 : 0;
      tft.fillRect(margin, margin, leftBoxWidth - 1, 310, TFT_GREEN);
      tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310,
                   TFT_GREEN);
      SettingBox();
    }

    if (prevlevel == 2) {
      char textBox[8];
      char menuBuffer[8];

      // Refresh all values
      for (byte i = 0; i <= 6; i++) {
        if (i == 3) {
          strcpy_P(textBox, startValues[3] == 0 ? AUTO_STR : MAN_STR);
        } else {
          itoa(startValues[i], textBox, 10);
        }
        txtBox(0, lineSmallLettersPosition[i], lineHPosition[1], textBox);
      }

      // Highlight current menu item using PROGMEM string
      strcpy_P(menuBuffer, (char *)pgm_read_word(&(menuItems[idx])));
      txtBox(1, lineSmallLettersPosition[idx], lineHPosition[1] - 80,
             menuBuffer);
    }
  }

  if (idx != previdx) {
    displayMenuLevel(idx, previdx, 1);
    previdx = idx;
  }
}

// Handle level 2 operations - value modification
void levelTwo() {
  static byte _prevValuesIdx[7] = {
      0}; // Array to track previous value for each menu item
  char textBox[8];
  char menuBuffer[8];

  if (levelChange == HIGH) {
    _prevValuesIdx[idx] = startValues[idx]; // Initialize when entering level 2
    // Get menu item from PROGMEM
    strcpy_P(menuBuffer, (char *)pgm_read_word(&(menuItems[idx])));
    txtBox(0, lineSmallLettersPosition[idx], lineHPosition[1] - 80, menuBuffer);

    // Display all values
    for (byte i = 0; i <= 6; i++) {
      if (i == 3) {
        strcpy_P(textBox, startValues[i] == 0 ? AUTO_STR : MAN_STR);
      } else {
        itoa(startValues[i], textBox, 10);
      }
      txtBox(i == idx ? 1 : 0, lineSmallLettersPosition[i], lineHPosition[1],
             textBox);
    }
  }

  if (startValues[idx] != _prevValuesIdx[idx]) {
    // Update display immediately
    txtBox(2, lineSmallLettersPosition[idx], lineHPosition[1], "    ");
    if (idx == 3) {
      strcpy_P(textBox, startValues[idx] == 0 ? AUTO_STR : MAN_STR);
    } else {
      itoa(startValues[idx], textBox, 10);
    }
    txtBox(1, lineSmallLettersPosition[idx], lineHPosition[1], textBox);

    _prevValuesIdx[idx] = startValues[idx];

    switch (idx) {
    case 0:
      dataToSwitchingUnit.redt1 = startValues[idx];
      break;
    case 1:
      dataToSwitchingUnit.redt2 = startValues[idx];
      break;
    case 2:
      dataToSwitchingUnit.redt3 = startValues[idx];
      break;
    case 3:
      dataToSwitchingUnit.manaut = startValues[idx];
      break;
    case 4:
      dataToSwitchingUnit.revykon = startValues[idx];
      break;
    case 5:
      dataToSwitchingUnit.startOfBoiling = startValues[idx];
      break;
    case 6:
      dataToSwitchingUnit.startOfDokap = startValues[idx];
      break;
    }
  }
}

// Handle sound signals based on temperature conditions
void signals() {
  static bool oneshotswitch;
  uint8_t alarmtype = 0;

  // Check vapor temperature thresholds
  // In signals():
  if ((byte)dataFromDevice.destila.tebyte == pgm_read_byte(&ALARM_TEMPS[0]) ||
      (byte)dataFromDevice.destila.tebyte ==
          dataToSwitchingUnit.startOfBoiling ||
      (byte)dataFromDevice.destila.tebyte == dataToSwitchingUnit.startOfDokap) {
    alarmtype = 1;
  } else if ((byte)dataFromDevice.destila.tebyte ==
             pgm_read_byte(&ALARM_TEMPS[1])) {
    alarmtype = 2;
  }

  // Check oil temperature thresholds
  if ((byte)dataFromDevice.destila.t2byte == pgm_read_byte(&ALARM_TEMPS[2])) {
    alarmtype = 1;
  } else if ((byte)dataFromDevice.destila.t2byte ==
             pgm_read_byte(&ALARM_TEMPS[3])) {
    alarmtype = 2;
  }

  if (!alarmtype) {
    oneshotswitch = LOW;
    return;
  }

  if (!oneshotswitch) {
    uint8_t offset = (alarmtype - 1) * 3;
    oneshotswitch = beeper(pgm_read_word(&ALARM_PARAMS[offset]),
                           pgm_read_word(&ALARM_PARAMS[offset + 1]),
                           pgm_read_word(&ALARM_PARAMS[offset + 2]));
  }
}

bool beeper(int beeps, unsigned int periodaPipania, int frequency) {
  static int counter = 0;
  static unsigned long PrevMillis = 0;

  if (counter <= beeps) {
    unsigned long timeCounter = millis() - PrevMillis;
    if (timeCounter < periodaPipania) {
      tone(beeperPin, frequency, periodaPipania / 2);
      return LOW;
    }
    if (timeCounter >= 2 * periodaPipania) {
      ++counter;
      PrevMillis = millis();
      return LOW;
    } else
      return LOW;
  } else {
    counter = 0;
    return HIGH;
  }
}

void beep() { tone(beeperPin, 1500, 50); }

byte compareValuesToDisplay() {

  byte _dataChange = 0;
  static unsigned long prevTimeStamp;

  if (dataFromDevice.destila.deviceType == DEVICE_DESTILA) {
    static byte prevbyte;
    static byte prevb2te;
    static byte prevDutyCycle;
    static int prevdelta;
    static byte previndik;
    static int prevrevykon;
    static int previous_target_delta;
    static byte previous_Boiling_Point;
    static byte previous_Dokap_Point;
    static bool firstCompare = true;
    static bool prevVaporError;
    static bool prevOilError;
    static bool prevRapidDeltaHigh;
    static bool prevHighOil;
    const bool vaporError = (dataFromDevice.destila.indik & B00001000) != 0;
    const bool oilError = (dataFromDevice.destila.indik & B00010000) != 0;
    const bool rapidDeltaHigh =
        (byte)dataFromDevice.destila.delta >= RAPID_DELTA_THRESHOLD;
    const bool highOil =
        (byte)dataFromDevice.destila.t2byte > HIGH_OIL_THRESHOLD;

    if (firstCompare) {
      prevVaporError = vaporError;
      prevOilError = oilError;
      prevRapidDeltaHigh = rapidDeltaHigh;
      prevHighOil = highOil;
      firstCompare = false;
    }

    if ((prevbyte != (byte)dataFromDevice.destila.tebyte) |
        (prevb2te != (byte)dataFromDevice.destila.t2byte)) {
      prevbyte = (byte)dataFromDevice.destila.tebyte;
      prevb2te = (byte)dataFromDevice.destila.t2byte;
      _dataChange |= B00000001;
    }
    if ((previndik & B00001000) != (dataFromDevice.destila.indik & B00001000) &&
        vaporError && !prevVaporError) {
      logErrorEvent(1);
    }

    if ((previndik & B00010000) != (dataFromDevice.destila.indik & B00010000) &&
        oilError && !prevOilError) {
      logErrorEvent(2);
    }

    if (!prevRapidDeltaHigh && rapidDeltaHigh) { logErrorEvent(4); }

    if (!prevHighOil && highOil) { logErrorEvent(5); }

    prevVaporError = vaporError;
    prevOilError = oilError;
    prevRapidDeltaHigh = rapidDeltaHigh;
    prevHighOil = highOil;

    if (previous_target_delta !=
        (int)dataFromDevice.destila.targetDeltaToRemote) {
      previous_target_delta = (int)dataFromDevice.destila.targetDeltaToRemote;
      _dataChange = B00000010 | _dataChange;
    }

    if (prevDutyCycle != (byte)dataFromDevice.destila.dutyCykle) {
      prevDutyCycle = (byte)dataFromDevice.destila.dutyCykle;
      _dataChange = B00000100 | _dataChange;
    }

    if (prevdelta != (int)dataFromDevice.destila.delta) {
      prevdelta = (int)dataFromDevice.destila.delta;
      _dataChange = B00001000 | _dataChange;
    }

    if (previndik != dataFromDevice.destila.indik) {
      previndik = dataFromDevice.destila.indik;
      _dataChange = B00010000 | _dataChange;
    }

    if (prevrevykon != dataToSwitchingUnit.revykon) {
      prevrevykon = dataToSwitchingUnit.revykon;
      _dataChange = B00100000 | _dataChange;
    }

    if (previous_Boiling_Point != dataToSwitchingUnit.startOfBoiling ||
        previous_Dokap_Point != dataToSwitchingUnit.startOfDokap) {
      previous_Boiling_Point = dataToSwitchingUnit.startOfBoiling;
      previous_Dokap_Point = dataToSwitchingUnit.startOfDokap;
      _dataChange = B01000000 | _dataChange;
    }

    if (prevTimeStamp != dataFromDevice.destila.timeStamp) {
      prevTimeStamp = dataFromDevice.destila.timeStamp;
      _dataChange = B10000000 | _dataChange;
    }
  } else if (dataFromDevice.mushroom.deviceType == DEVICE_MUSHROOM) {
    static unsigned long prevTemperature;
    static unsigned long prevHumidity;
    static unsigned long prevCO2Level;
    static unsigned long prevTimeParam1;
    static unsigned long prevTimeParam2;
    static byte prevStatus;

    if ((prevTemperature != dataFromDevice.mushroom.temperature) ||
        (prevHumidity != dataFromDevice.mushroom.humidity)) {
      prevTemperature = dataFromDevice.mushroom.temperature;
      prevHumidity = dataFromDevice.mushroom.humidity;
      _dataChange |= B00000001;
    }

    if (prevCO2Level != dataFromDevice.mushroom.co2Level) {
      prevCO2Level = dataFromDevice.mushroom.co2Level;
      _dataChange |= B00000100;
    }

    if (prevTimeParam1 != dataFromDevice.mushroom.timeParam1) {
      prevTimeParam1 = dataFromDevice.mushroom.timeParam1;
      _dataChange |= B00001000;
    }

    if (prevTimeParam2 != dataFromDevice.mushroom.timeParam2) {
      prevTimeParam2 = dataFromDevice.mushroom.timeParam2;
      _dataChange |= B00010000;
    }

    if (prevStatus != dataFromDevice.mushroom.status) {
      prevStatus = dataFromDevice.mushroom.status;
      _dataChange |= B01000000;
    }

    if (prevTimeStamp != dataFromDevice.mushroom.timeStamp) {
      prevTimeStamp = dataFromDevice.mushroom.timeStamp;
      _dataChange |= B10000000;
    }
  }

  return _dataChange;
}

void txtBox(byte _zvyraznenie, int posV, int posH, const char *_Value) {
  if (!_Value) return;

  char buffer[10];
  switch (_zvyraznenie) {
  case 0:
    tft.setTextColor(TFT_BLACK, TFT_GREEN);
    break;
  case 1:
    tft.setTextColor(TFT_BLACK, TFT_YELLOW);
    break;
  case 2:
    tft.setTextColor(TFT_GREEN, TFT_GREEN);
    break;
  }
  tft.setCursor(posH, posV);

  if ((uint16_t)_Value >= 0x8000) {
    // String is in PROGMEM
    strcpy_P(buffer, _Value);
    tft.print(buffer);
  } else {
    // String is in RAM
    tft.print(_Value);
  }
}

void formatTime(unsigned long timestamp, char *buffer) {
  byte hours = timestamp / 3600;
  byte minutes = (timestamp % 3600) / 60;
  byte seconds = timestamp % 60;
  sprintf(buffer, "%02d:%02d:%02d", hours, minutes, seconds);
}

void levelZeroDisplay(byte _changeNumber) {

  // debugPrint("Device Type in levelZeroDisplay: ");
  // debugPrintln(dataFromDevice.destila.deviceType);
  switch (dataFromDevice.destila.deviceType) {
  case DEVICE_DESTILA:
    displayDestilaData(_changeNumber);
    break;
  case DEVICE_MUSHROOM:
    displayMushroomData(_changeNumber);
    break;
  case DEVICE_GREENHOUSE:
  case DEVICE_DRYROOM:
  case DEVICE_STORAGE:
  case DEVICE_LABORATORY:
  case DEVICE_GROWROOM:
  case DEVICE_CHAMBER:
    // Device display not yet implemented
    break;
  }
  previousData = dataFromDevice;
}

const char *errorEventLabel(byte eventId) {
  switch (eventId) {
  case 1:
    return "VapErr";
  case 2:
    return "OilErr";
  case 4:
    return "DeltaHi";
  case 5:
    return "OilHi";
  default:
    return "Unknown";
  }
}

void logErrorEvent(byte eventId) {
  errorLog[errorLogWriteIndex].timestamp = millis();
  errorLog[errorLogWriteIndex].eventId = eventId;
  errorLogWriteIndex = (errorLogWriteIndex + 1) % ERROR_LOG_SIZE;
  if (errorLogCount < ERROR_LOG_SIZE) errorLogCount++;
  browsePageDirty = true;
}

void setBrowsePage(byte newPage) {
  if (newPage >= BROWSE_PAGE_COUNT) return;
  if (browsePage != newPage) {
    browsePage = newPage;
    browsePageDirty = true;
  }
}

void renderBrowsePage() {
  prevBrowsePage = browsePage;
  browsePageDirty = false;

  if (browsePage == BROWSE_PAGE_ERRORS) {
    displayErrorLog();
  } else {
    initScreens();
  }
}

void displayErrorLog() {
  char lineBuffer[24];
  char timeBuffer[9];

  initDisplayBackground();
  tft.setTextColor(TFT_BLACK, TFT_GREEN);
  tft.setTextSize(2);

  txtBox(0, lineVPosition[0], lineHPosition[1] - 95, "ERROR LOG");

  if (errorLogCount == 0) {
    txtBox(0, lineVPosition[2], lineHPosition[1] - 95, "No errors logged");
    return;
  }

  byte startIndex =
      (errorLogWriteIndex + ERROR_LOG_SIZE - errorLogCount) % ERROR_LOG_SIZE;

  for (byte i = 0; i < errorLogCount && i < 5; i++) {
    byte entryIndex = (startIndex + i) % ERROR_LOG_SIZE;
    unsigned long seconds = errorLog[entryIndex].timestamp / 1000;
    formatTime(seconds, timeBuffer);
    sprintf(lineBuffer, "%s %s", timeBuffer,
            errorEventLabel(errorLog[entryIndex].eventId));
    txtBox(0, lineVPosition[i + 1], lineHPosition[1] - 95, lineBuffer);
  }
}
/*
void activateDisplayLeftSide(byte mode) {
  uint16_t w2, w5, w4, ws5, w10, w7, w6, w8;

  tft.setTextSize(3);
  w2 = tft.textWidth("Tp");
  w5 = tft.textWidth("Vykon");

  tft.setTextSize(2);
  w4 = tft.textWidth("Time");
  w10 = tft.textWidth("Target Dt");
  w7 = tft.textWidth("Boiling");
  ws5 = tft.textWidth("Dokap");
  w8 = tft.textWidth("Riadenie");
  w6 = tft.textWidth("heater");
  w4 = tft.textWidth("pump");

  tft.setTextSize(3);
  txtBox(mode, lineVPosition[0], lineHPosition[1] - w2 - 15, "Tp");
  txtBox(mode, lineVPosition[1], lineHPosition[1] - w2 - 15, "To");
  txtBox(mode, lineVPosition[2], lineHPosition[1] - w5 - 15, "Vykon");
  txtBox(mode, lineVPosition[3], lineHPosition[1] - w5 - 15, "Delta");

  tft.setTextSize(2);
  txtBox(mode, lineVPosition[4], lineHPosition[1] - w4 - 15, "Time");
  txtBox(mode, lineVPosition[5], lineHPosition[1] - w10 - 15, "Target Dt");
  txtBox(mode, lineVPosition[6], lineHPosition[1] - w7 - 15, "Boiling");
  txtBox(mode, lineVPosition[7], lineHPosition[1] - ws5 - 15, "Dokap");
  txtBox(mode, lineVPosition[8], lineHPosition[1] - w8 - 15, "Riadenie");
  txtBox(mode, lineVPosition[9], lineHPosition[1] - w6 - 15, "heater");
  txtBox(mode, lineVPosition[10], lineHPosition[1] - w4 - 15, "pump");
}
*/
void SettingBox() {
  char textBox[8];
  char menuBuffer[8];
  tft.setTextSize(3);

  // Display menu items
  for (byte i = 0; i <= 6; i++) {
    // Properly read menu item from PROGMEM
    strcpy_P(menuBuffer, (char *)pgm_read_word(&(menuItems[i])));
    txtBox(i == idx ? 1 : 0, lineSmallLettersPosition[i], lineHPosition[1] - 80,
           menuBuffer);

    // Display values
    if (i == 3) {
      strcpy_P(textBox,
               (dataFromDevice.destila.indik & B100) ? MAN_STR : AUTO_STR);
    } else {
      switch (i) {
      case 0:
        itoa(dataToSwitchingUnit.redt1, textBox, 10);
        break;
      case 1:
        itoa(dataToSwitchingUnit.redt2, textBox, 10);
        break;
      case 2:
        itoa(dataToSwitchingUnit.redt3, textBox, 10);
        break;
      case 4:
        itoa(dataToSwitchingUnit.revykon, textBox, 10);
        break;
      case 5:
        itoa(dataToSwitchingUnit.startOfBoiling, textBox, 10);
        break;
      case 6:
        itoa(dataToSwitchingUnit.startOfDokap, textBox, 10);
        break;
      }
    }
    txtBox(0, lineSmallLettersPosition[i], lineHPosition[1], textBox);
  }
}

void clearSettingBox() {
  debugPrint(" ClearSettingBox reached");
  tft.setTextSize(3);
  for (byte i = 0; i <= 6; i++) {
    txtBox(2, lineSmallLettersPosition[i], lineHPosition[1] - 80, "   ");
    txtBox(2, lineSmallLettersPosition[i], lineHPosition[1], "    ");
  }
}

void radioSetup() {
  radio.begin();
  // Robust link settings for noisy / high-attenuation environments.
  radio.setPALevel(RF24_PA_MAX);
  radio.setDataRate(RF24_250KBPS);
  radio.setChannel(90);
  // Don't set static payload size - using dynamic payloads
  radio.enableDynamicPayloads();
  radio.enableAckPayload();
  radio.setAutoAck(true);
  radio.setRetries(15, 15); // 15 attempts, 4000μs delay between attempts
  radio.setCRCLength(RF24_CRC_16);
  radio.setAddressWidth(5);

  // Open pipes with matching addresses
  radio.openWritingPipe(addresses[1]);    // Recvr
  radio.openReadingPipe(1, addresses[0]); // Trans
  // Set to receiving mode
  radio.startListening();
}

uint8_t receiver() {
  // SPI.begin();

  radio.startListening();
  delayMicroseconds(30);

  if (radio.available()) {
    while (radio.available())
      radio.read(&dataFromDevice, sizeof(dataFromDevice));

    radioConnectionActive = !radioConnectionActive; // Toggle indicator state

    // Pre-load ACK payload for NEXT transmission while still listening
    radio.writeAckPayload(1, &dataToSwitchingUnit, sizeof(dataToSwitchingUnit));

    // SPI.end();

    return 1;
  }

  // SPI.end();

  return 0;
}

void updateDisplay(int line, const char *value, byte mode, byte textSize) {
  if (!value) return; // Guard against null pointers

  tft.setTextSize(textSize);
  txtBox(mode, lineVPosition[line], lineHPosition[1], value);
}

void initDisplay() {
  char buffer[10];

  initDisplayBackground();

  tft.setTextColor(TFT_BLACK, TFT_GREEN);
  tft.setTextSize(3);

  strcpy_P(buffer, LABEL_TP);
  txtBox(0, lineVPosition[0], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_TO);
  txtBox(0, lineVPosition[1], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_VYKON);
  txtBox(0, lineVPosition[2], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_DELTA);
  txtBox(0, lineVPosition[3], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  tft.setTextSize(2);

  strcpy_P(buffer, LABEL_TIME);
  txtBox(0, lineVPosition[4], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_TARGET);
  txtBox(0, lineVPosition[5], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_BOILING);
  txtBox(0, lineVPosition[6], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_DOKAP);
  txtBox(0, lineVPosition[7], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_RIADENIE);
  txtBox(0, lineVPosition[8], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_HEATER);
  txtBox(0, lineVPosition[9], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);

  strcpy_P(buffer, LABEL_PUMP);
  txtBox(0, lineVPosition[10], lineHPosition[1] - tft.textWidth(buffer) - 15,
         buffer);
}

void initMushroomDisplay() {
  char buffer[10];

  // Basic screen setup
  initDisplayBackground();

  tft.setTextColor(TFT_BLACK, TFT_GREEN);
  tft.setTextSize(3); // Single size for all text

  // Parameters using lineSmallLettersPosition for vertical spacing
  strcpy_P(buffer, LABEL_TEMP);
  txtBox(0, lineSmallLettersPosition[0],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_HUMIDITY);
  txtBox(0, lineSmallLettersPosition[1],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_CO2);
  txtBox(0, lineSmallLettersPosition[2],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_TIME);
  txtBox(0, lineSmallLettersPosition[3],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_VENTTIME);
  txtBox(0, lineSmallLettersPosition[4],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_HUMTIME);
  txtBox(0, lineSmallLettersPosition[5],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);

  strcpy_P(buffer, LABEL_STATUS);
  txtBox(0, lineSmallLettersPosition[6],
         lineHPosition[1] - tft.textWidth(buffer) - 15, buffer);
}

void clearDisplaySides() {
  // Clear right side
  tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310,
               TFT_GREEN);

  // Clear left side values
  tft.setTextColor(TFT_GREEN, TFT_GREEN);
  for (int i = 0; i <= 10; i++) {
    txtBox(2, lineVPosition[i], lineHPosition[1], "    ");
  }
}

void displayMenuLevel(byte _idx, byte _previdx, byte level) {
  char buffer[8];
  tft.setTextSize(3);

  if (level == 1) {
    if (levelChange || (_idx != _previdx)) {
      // Handle previous item
      if (_idx != _previdx) {
        strcpy_P(buffer, (char *)pgm_read_word(&(menuItems[_previdx])));
        txtBox(0, lineSmallLettersPosition[_previdx], lineHPosition[1] - 80,
               buffer);
        delay(40);
      }

      // Handle current item
      strcpy_P(buffer, (char *)pgm_read_word(&(menuItems[_idx])));
      txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1] - 80, buffer);
    }
  } else if (level == 2) {
    if (changeFlag) {
      txtBox(2, lineSmallLettersPosition[_idx], lineHPosition[1], "    ");
      if (_idx == 3) {
        strcpy_P(buffer, startValues[3] == 0 ? AUTO_STR : MAN_STR);
      } else {
        itoa(startValues[_idx], buffer, 10);
      }
      txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1], buffer);
    }
  }
}

void deviceCode() {

  if (level == 0) levelZero();
  if (level == 1) levelOne();
  if (level == 2) levelTwo();
  signals();
  if (debug == 1) delay(5);

  changeFlag = LOW;
  levelChange = LOW;
}

void initScreens() {
  if (dataFromDevice.destila.deviceType == DEVICE_DESTILA) {
    initDisplay();
  } else if (dataFromDevice.destila.deviceType == DEVICE_MUSHROOM) {
    initMushroomDisplay();
  }
  levelZeroDisplay(0xFF);
}

void displayDestilaData(byte _changeNumber) {

  // Serial.println("Enter displayDestilaData");

  char textBox[8];
  char buffer[8];

  tft.setTextSize(3);

  // Handle steam and oil temperatures - only update if changed
  if (_changeNumber & TEMP_CHANGE) {
    // Handle steam temperature
    if (dataFromDevice.destila.indik & B00001000) {
      if (previousData.destila.indik & B00001000) {
        txtBox(2, lineVPosition[0], lineHPosition[1], "ERR");
      }
      txtBox(0, lineVPosition[0], lineHPosition[1], "ERR");
    } else {
      if (previousData.destila.indik & B00001000) {
        txtBox(2, lineVPosition[0], lineHPosition[1], "ERR");
      }
      itoa((byte)dataFromDevice.destila.tebyte, textBox, 10);
      txtBox(0, lineVPosition[0], lineHPosition[1], textBox);
    }

    // Handle oil temperature
    if (dataFromDevice.destila.indik & B00010000) {
      if (previousData.destila.indik & B00010000) {
        txtBox(2, lineVPosition[1], lineHPosition[1], "ERR");
      }
      txtBox(0, lineVPosition[1], lineHPosition[1], "ERR");
    } else {
      if (previousData.destila.indik & B00010000) {
        txtBox(2, lineVPosition[1], lineHPosition[1], "ERR");
      }
      itoa((byte)dataFromDevice.destila.t2byte, textBox, 10);
      txtBox(0, lineVPosition[1], lineHPosition[1], textBox);
    }
  }

  if (_changeNumber & POWER_CHANGE) {
    itoa((byte)previousData.destila.dutyCykle, textBox, 10);
    txtBox(2, lineVPosition[2], lineHPosition[1], textBox);
    itoa((byte)dataFromDevice.destila.dutyCykle, textBox, 10);
    txtBox(0, lineVPosition[2], lineHPosition[1], textBox);
  }

  if (_changeNumber & DELTA_CHANGE) {
    itoa((int)previousData.destila.delta, textBox, 10);
    txtBox(2, lineVPosition[3], lineHPosition[1], textBox);
    itoa((int)dataFromDevice.destila.delta, textBox, 10);
    txtBox(0, lineVPosition[3], lineHPosition[1], textBox);
  }

  tft.setTextSize(2);

  if (_changeNumber & TIME_CHANGE) {
    char timeBuffer[9];
    formatTime(dataFromDevice.destila.timeStamp, timeBuffer);
    txtBox(0, lineVPosition[4], lineHPosition[1], timeBuffer);
  }

  if (_changeNumber & TARGET_CHANGE) {
    if ((int)previousData.destila.targetDeltaToRemote >= 50) {
      strcpy_P(buffer, MAX_STR);
      txtBox(2, lineVPosition[5], lineHPosition[1], buffer);
    } else {
      itoa((int)previousData.destila.targetDeltaToRemote, textBox, 10);
      txtBox(2, lineVPosition[5], lineHPosition[1], textBox);
    }

    if ((int)dataFromDevice.destila.targetDeltaToRemote >= 50) {
      strcpy_P(buffer, MAX_STR);
      txtBox(0, lineVPosition[5], lineHPosition[1], buffer);
    } else {
      itoa((int)dataFromDevice.destila.targetDeltaToRemote, textBox, 10);
      txtBox(0, lineVPosition[5], lineHPosition[1], textBox);
    }
  }

  if (_changeNumber & BOILING_CHANGE) {
    itoa(dataToSwitchingUnit.startOfBoiling, textBox, 10);
    txtBox(2, lineVPosition[6], lineHPosition[1], textBox);
    txtBox(0, lineVPosition[6], lineHPosition[1], textBox);
    itoa(dataToSwitchingUnit.startOfDokap, textBox, 10);
    txtBox(2, lineVPosition[7], lineHPosition[1], textBox);
    txtBox(0, lineVPosition[7], lineHPosition[1], textBox);
  }

  if ((_changeNumber & STATUS_CHANGE) || (_changeNumber == 0xFF)) {
    if (_changeNumber == 0xFF) {
      strcpy_P(buffer,
               (dataFromDevice.destila.indik & B100) ? MAN_STR : AUTO_STR);
      txtBox(0, lineVPosition[8], lineHPosition[1], buffer);
      strcpy_P(buffer, (dataFromDevice.destila.indik & B1) ? OFF_STR : ON_STR);
      txtBox(0, lineVPosition[9], lineHPosition[1], buffer);
      strcpy_P(buffer, (dataFromDevice.destila.indik & B10) ? OFF_STR : ON_STR);
      txtBox(0, lineVPosition[10], lineHPosition[1], buffer);
    } else {
      if ((previousData.destila.indik & B100) !=
          (dataFromDevice.destila.indik & B100)) {
        strcpy_P(buffer,
                 (previousData.destila.indik & B100) ? MAN_STR : AUTO_STR);
        txtBox(2, lineVPosition[8], lineHPosition[1], buffer);
        strcpy_P(buffer,
                 (dataFromDevice.destila.indik & B100) ? MAN_STR : AUTO_STR);
        txtBox(0, lineVPosition[8], lineHPosition[1], buffer);
      }
      if ((previousData.destila.indik & B1) !=
          (dataFromDevice.destila.indik & B1)) {
        strcpy_P(buffer, (previousData.destila.indik & B1) ? OFF_STR : ON_STR);
        txtBox(2, lineVPosition[9], lineHPosition[1], buffer);
        strcpy_P(buffer,
                 (dataFromDevice.destila.indik & B1) ? OFF_STR : ON_STR);
        txtBox(0, lineVPosition[9], lineHPosition[1], buffer);
      }
      if ((previousData.destila.indik & B10) !=
          (dataFromDevice.destila.indik & B10)) {
        strcpy_P(buffer, (previousData.destila.indik & B10) ? OFF_STR : ON_STR);
        txtBox(2, lineVPosition[10], lineHPosition[1], buffer);
        strcpy_P(buffer,
                 (dataFromDevice.destila.indik & B10) ? OFF_STR : ON_STR);
        txtBox(0, lineVPosition[10], lineHPosition[1], buffer);
      }
    }
  }
}

void initDestilaParameters() {
  dataToSwitchingUnit.manaut = 0;
  dataToSwitchingUnit.revykon = 0;
  dataToSwitchingUnit.startOfBoiling = 82;
  dataToSwitchingUnit.startOfDokap = 92;
  dataToSwitchingUnit.redt1 = 2;
  dataToSwitchingUnit.redt2 = 2;
  dataToSwitchingUnit.redt3 = 3;

  startValues[0] = dataToSwitchingUnit.redt1;
  startValues[1] = dataToSwitchingUnit.redt2;
  startValues[2] = dataToSwitchingUnit.redt3;
  startValues[3] = dataToSwitchingUnit.manaut;
  startValues[4] = (int8_t)dataFromDevice.destila.dutyCykle;
  startValues[5] = dataToSwitchingUnit.startOfBoiling;
  startValues[6] = dataToSwitchingUnit.startOfDokap;
}

void initMushroomParameters() {
  // Initialize mushroom-specific parameters here
  dataToSwitchingUnit.manaut = 0;
  dataToSwitchingUnit.revykon = 0;
  // Add other mushroom-specific initializations
}

void initDeviceParameters() {
  switch (dataFromDevice.destila.deviceType) {
  case DEVICE_DESTILA:
    initDestilaParameters();
    break;
  case DEVICE_MUSHROOM:
    initMushroomParameters();
    break;
  case DEVICE_GREENHOUSE:
  case DEVICE_DRYROOM:
  case DEVICE_STORAGE:
  case DEVICE_LABORATORY:
  case DEVICE_GROWROOM:
  case DEVICE_CHAMBER:
    // Device parameters not yet implemented
    break;
  }
}

void displayMushroomData(byte _changeNumber) {

  char textBox[8];

  tft.setTextSize(3);

  // Display temperature
  if (_changeNumber & B00000001) {
    itoa((uint8_t)previousData.mushroom.temperature, textBox, 10);
    txtBox(2, lineSmallLettersPosition[0], lineHPosition[1], textBox);
    itoa((uint8_t)dataFromDevice.mushroom.temperature, textBox, 10);
    txtBox(0, lineVPosition[0], lineHPosition[1], textBox);
  }
  // Display radio connection status
  txtBox(0, lineSmallLettersPosition[0], lineHPosition[1] + 50,
         (dataFromDevice.mushroom.status & 0x80) ? "*" : " ");
  // Display humidity
  if (_changeNumber & B00000001) {
    itoa((uint8_t)previousData.mushroom.humidity, textBox, 10);
    txtBox(2, lineSmallLettersPosition[1], lineHPosition[1], textBox);
    itoa((uint8_t)dataFromDevice.mushroom.humidity, textBox, 10);
    txtBox(0, lineSmallLettersPosition[1], lineHPosition[1], textBox);
  }

  // Display CO2 level
  if (_changeNumber & B00000100) {
    itoa((uint16_t)previousData.mushroom.co2Level, textBox, 10);
    txtBox(2, lineSmallLettersPosition[2], lineHPosition[1], textBox);
    itoa((uint16_t)dataFromDevice.mushroom.co2Level, textBox, 10);
    txtBox(0, lineSmallLettersPosition[2], lineHPosition[1], textBox);
  }

  // Display timeParam1 (ventilation time)
  if (_changeNumber & B00001000) {
    itoa((uint16_t)previousData.mushroom.timeParam1, textBox, 10);
    txtBox(2, lineSmallLettersPosition[4], lineHPosition[1], textBox);
    itoa((uint16_t)dataFromDevice.mushroom.timeParam1, textBox, 10);
    txtBox(0, lineSmallLettersPosition[4], lineHPosition[1], textBox);
  }

  // Display timeParam2 (humidification time)
  if (_changeNumber & B00010000) {
    itoa((uint16_t)previousData.mushroom.timeParam2, textBox, 10);
    txtBox(2, lineSmallLettersPosition[5], lineHPosition[1], textBox);
    itoa((uint16_t)dataFromDevice.mushroom.timeParam2, textBox, 10);
    txtBox(0, lineSmallLettersPosition[5], lineHPosition[1], textBox);
  }
  tft.setTextSize(2);
  // Display process time
  if (_changeNumber & B10000000) {
    char timeBuffer[9];
    formatTime(previousData.mushroom.timeStamp, timeBuffer);
    txtBox(2, lineSmallLettersPosition[3] + 8, lineHPosition[1], timeBuffer);
    formatTime(dataFromDevice.mushroom.timeStamp, timeBuffer);
    txtBox(0, lineSmallLettersPosition[3] + 8, lineHPosition[1], timeBuffer);
  }
  // tft.setTextSize(3);

  // Display status
  // Display status for both relays
  if (_changeNumber & B01000000) {
    // First clear the line with spaces
    txtBox(0, lineSmallLettersPosition[6] + 8, lineHPosition[1], "        ");

    // Then display new status
    char statusText[8];
    sprintf(statusText, "H:%c V:%c",
            (dataFromDevice.mushroom.status & 0x01)
                ? '+'
                : '-', // Humidification status
            (dataFromDevice.mushroom.status & 0x02) ? '+'
                                                    : '-' // Ventilation status
    );
    txtBox(0, lineSmallLettersPosition[6] + 8, lineHPosition[1], statusText);
  }
}

void initDisplayBackground() {
  tft.fillScreen(TFT_MAROON);
  tft.fillRect(margin, margin, leftBoxWidth - 1, 310, TFT_GREEN);
  tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310,
               TFT_GREEN);
}

void logTemperature() {
  static uint32_t lastSaveTime = 0;
  uint32_t currentTime = millis();

  if (currentTime - lastSaveTime >= SAVE_INTERVAL) {
    uint8_t writePos = EEPROM.read(TEMP_LOG_SIZE);
    uint8_t temp = dataFromDevice.destila.deviceType == DEVICE_DESTILA
                       ? dataFromDevice.destila.tebyte
                       : dataFromDevice.mushroom.temperature;

    EEPROM.write(writePos, temp);
    writePos = (writePos + 1) % TEMP_LOG_SIZE;
    EEPROM.write(TEMP_LOG_SIZE, writePos);

    lastSaveTime = currentTime;
  }
}
