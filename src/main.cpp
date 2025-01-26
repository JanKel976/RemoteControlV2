#include "RF24.h"
#include "nRF24L01.h"
#include <Arduino.h>
#include <EasyButton.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <avr/io.h>
#include <string.h>

// Debug print macro configuration
#define debug 0
#if debug == 1
#define debugPrint(x) Serial.print(x)
#define debugPrintln(x) Serial.println(x)
#else
#define debugPrint(x)
#define debugPrintln(x)
#endif

// Pin definitions
#define ButtonTPin 2
#define ButtonHPin 3
#define ButtonMPin 7
#define beeperPin 8
#define CUSTOM_GREY 0x6B6D // Updated grey color for TFT_eSPI

enum DeviceType {
  DEVICE_MUSHROOM = 0,
  DEVICE_GREENHOUSE = 1,
  DEVICE_DESTILA = 2,
  DEVICE_DRYROOM = 3,
  DEVICE_STORAGE = 4,
  DEVICE_LABORATORY = 5,
  DEVICE_GROWROOM = 6,
  DEVICE_CHAMBER = 7
};

// Display initialization with default 8MHz SPI frequency
static TFT_eSPI tft = TFT_eSPI();

// Button instances with 50ms debounce time
EasyButton buttonT(ButtonTPin, 50, false, false);
EasyButton buttonH(ButtonHPin, 50, false, false);
EasyButton buttonM(ButtonMPin, 50, false, false);

// Radio configuration
RF24 radio(9, 10);

// Display layout configuration
// Horizontal positions
const uint8_t margin = 5;
uint8_t leftBoxWidth = 120;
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

const byte TEMP_CHANGE = B00000001;
const byte TARGET_CHANGE = B00000010;
const byte POWER_CHANGE = B00000100;
const byte DELTA_CHANGE = B00001000;
const byte STATUS_CHANGE = B00010000;
const byte BOILING_CHANGE = B01000000;
const byte TIME_CHANGE = B10000000;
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
// Position arrays
int16_t lineVPosition[] = {posV1, posV2, posV3, posV4,  posV5, posV6,
                           posV7, posV8, posV9, posV10, posV11};
int16_t lineSmallLettersPosition[] = {posV1,  posVl2, posVl3, posVl4, posVl5,
                                      posVl6, posVl7, posVl8, posVl9, posVl10};
int16_t lineHPosition[] = {posH1, posH2};

// Timeout configuration for crash detection
const int crashTimeout = 20;

// Reset function declaration
void (*resetFunc)(void) = 0;

// Menu configuration arrays
int startValues[7] = {3, 3, 3, 0, 0, 79, 91}; // Initial values for menu items
                                              // Menu item labels
const int valueSpace[7] = {20,  20, 20, 1,
                           100, 86, 96}; // Maximum values for each menu item
const byte valueIncrement[7] = {1, 1, 1, 1,
                                5, 1, 1}; // Increment step for each menu item

// Define the PROGMEM strings:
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

const char *const menuItems[7] PROGMEM = {MENU_DT1, MENU_DT2, MENU_DT3, MENU_MA,
                                          MENU_VYK, MENU_SOB, MENU_SOD};
char buffer[5]; // Size of longest string + 1 for null terminator
// State variables

byte idx;
byte previdx;
bool changeFlag = 0;
byte changeNumber;
byte level;
byte prevlevel;
bool levelChange;

// ****testovanie alarmov ******

byte testState = 0;
unsigned long testTimer = 0;
bool runTests = true;

// Data structure for receiving data from switching unit
struct dataStruct {
  byte tebyte;             // Steam temperature
  byte t2byte;             // Oil temperature
  byte vykon;              // Current power
  int8_t delta;            // Temperature change over 30 seconds
  byte indik;              // Status indicators
  unsigned long timeStamp; // Process time
  int8_t targetDelta;      // Current target delta
};

// Data structure for sending control parameters to switching unit
struct recStruct {
  bool manaut;            // Manual/Auto mode selection
  int revykon;            // Manual power setting
  uint8_t startOfBoiling; // Temperature for end of first phase
  uint8_t startOfDokap;   // Temperature for start of final phase
  byte redt1;             // Control delta 1
  byte redt2;             // Control delta 2
  byte redt3;             // Control delta 3
};

struct IdentPacket {
  DeviceType deviceType; // Using the existing DeviceType enum
  byte firmwareVersion;
};

dataStruct dataFromSwitchingUnit;
dataStruct previousData;
recStruct dataToSwitchingUnit;
IdentPacket iPacket;
// Menu state enumeration
enum MenuState { STATE_ZERO, STATE_ONE, STATE_TWO };

byte addresses[][6] = {"Desti", "Remot", "Ident"};
const uint64_t pipes[3] = {0xF0F0F0F0E1LL, 0xF0F0F0F0D2LL, 0xF0F0F0F0C3LL};

void setup();
void loop();
void buttonHPressedTwoSeconds();
void buttonTPressedTwoSeconds();
void buttonTPressed();
void buttonHPressed();
void buttobMOressed();
int menuEnd(unsigned long endtime, int CurrentLevel, byte _idx);
void buttonTISR();
void buttonHISR();
void levelZero(uint8_t _radioStatus);
void levelOne();
void levelTwo();
void signals();
bool beeper(int beeps, unsigned int periodaPipania, int frequency);
void beep();
void txtBox(byte _zvyraznenie, int posV, int posH, const char *_Value);

void levelZeroDisplay(byte changeNumber);
void displayMenuLevel(byte _idx, byte _previdx, byte level);

// void activateDisplayLeftSide(byte mode);
void SettingBox();
void clearSettingBox();

void radioSetup();
uint8_t receiver();
// void SerialPrintReceivedData(bool radioStatus);
byte compareValuesToDisplay();
void updateDisplay(int line, const char *value, byte mode, byte textSize);
void initDisplay();
void formatTime(unsigned long timestamp, char *buffer);
// bool waitForDestilaIdentification();
// uint8_t receiveIdentification();
// void printIdentificationData();
//  void alarmTests();

void setup() {
  Serial.begin(115200);
  // signal_time = round(millis() / 1000);
  pinMode(ButtonTPin, INPUT);
  pinMode(ButtonHPin, INPUT);

  // Initialize buttons and their interrupts
  buttonT.begin();
  buttonH.begin();
  buttonM.begin();

  // Configure button callbacks
  buttonT.onPressed(buttonTPressed);
  buttonT.onPressedFor(2000, buttonTPressedTwoSeconds);
  buttonT.enableInterrupt(buttonTISR);

  buttonH.onPressed(buttonHPressed);
  buttonH.onPressedFor(2000, buttonHPressedTwoSeconds);
  buttonH.enableInterrupt(buttonHISR);

  buttonM.onPressed(buttonHPressed);
  buttonM.onPressedFor(2000, buttonHPressedTwoSeconds);
  buttonM.enableInterrupt(buttonHISR);

  tft.init();
  tft.setRotation(0);

  // Initialize radio
  radio.begin();
  radioSetup();

  // waitForDestilaIdentification();
  //   Wait for device identification

  // while (!receiveIdentification()) {delay(100);}
  SPI.end();
  receiver();
  // Initialize display after successful identification
  previousData = dataFromSwitchingUnit;
  // Serial.print("line 239 indik
  // =");Serial.println(dataFromSwitchingUnit.indik,BIN);
  // dataFromSwitchingUnit.indik |= B10;  // Sets pump bit to ON

  // levelZeroDisplay(B11111111);
  initDisplay();
  // Initialize control parameters
  dataToSwitchingUnit.manaut = 0;
  dataToSwitchingUnit.revykon = 0;
  dataToSwitchingUnit.startOfBoiling = 82;
  dataToSwitchingUnit.startOfDokap = 92;
  dataToSwitchingUnit.redt1 = 2; // required delta for ukap state
  dataToSwitchingUnit.redt2 = 2; // required delta for boiling state
  dataToSwitchingUnit.redt3 = 3; // required delta for dokap state

  // Set initial menu values
  startValues[0] = dataToSwitchingUnit.redt1;
  startValues[1] = dataToSwitchingUnit.redt2;
  startValues[2] = dataToSwitchingUnit.redt3;
  startValues[3] = dataToSwitchingUnit.manaut;
  startValues[4] =
      dataFromSwitchingUnit.vykon; // vykon sa nastavi podla dat zo switch unit
  startValues[5] = dataToSwitchingUnit.startOfBoiling;
  startValues[6] = dataToSwitchingUnit.startOfDokap;
  levelZeroDisplay(B11111111);
}

void loop(void) {
  buttonT.update();
  buttonH.update();
  buttonM.update();
  uint8_t radioStatus = 0;
  static bool oneShotSwitch = 0;
  static unsigned long signal_time;
  // alarmTests();
  radioStatus = receiver();
  unsigned long currentTime = round(millis() / 1000);

  if (radioStatus) {
    signal_time = currentTime;
  } else if ((currentTime - signal_time) > crashTimeout && debug == 0) {
    beeper(1000, 300, 2000);
    resetFunc();
  }

  if (oneShotSwitch == 1) {
    if (level == 0) { levelZero(radioStatus); }
    if (level == 1) levelOne();
    if (level == 2) levelTwo();
    signals();
    if (debug == 1) delay(5);
  } else {
    // levelZeroDisplay(0b11111111);
  }
  // SerialPrintReceivedData(radioStatus);
  changeFlag = LOW;
  levelChange = LOW;
  oneShotSwitch = 1;
}

void buttonHPressedTwoSeconds() {
  if (level < 2) {
    prevlevel = level;
    level = level + 1;
    levelChange = HIGH;
    beep();
  }

  while (buttonH.isPressed())
    delay(200);

  debugPrint(" ButtonH pressed for two seconds");
  debugPrint("   level = ");
  debugPrint(level);
  debugPrint("   prevlevel = ");
  debugPrintln(prevlevel);
}

void buttonTPressedTwoSeconds() {
  if (level > 0) {
    prevlevel = level;
    level = level - 1;
    levelChange = HIGH;
    beep();
  }

  while (buttonT.isPressed())
    delay(200);

  debugPrint("ButtonT pressed for two seconds");
  debugPrint("   level = ");
  debugPrint(level);
  debugPrint("   prevlevel = ");
  debugPrintln(prevlevel);
}

void buttonTPressed() {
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

void buttobMOressed() {}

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
void levelZero(uint8_t _radioStatus) {

  if (_radioStatus) {
    static byte _previndik;
    byte data = dataFromSwitchingUnit.indik;
    if (_previndik != data) { _previndik = data; }
  }

  changeNumber = compareValuesToDisplay();

  if (levelChange == 1) {

    initDisplay();
    levelZeroDisplay(0b11111111);
  }

  if (changeNumber != 0) {
    levelZeroDisplay(changeNumber);
    // Serial.print("line 241 vykon for unit =");
    // Serial.println(dataFromSwitchingUnit.vykon, DEC);
  }
}

// Handle level 1 operations - parameter selection
void levelOne() {
  SPI.end();

  if (levelChange == HIGH) {
    if (prevlevel == 0) {

      SPI.end();
      startValues[3] = (dataFromSwitchingUnit.indik & B100) ? 1 : 0;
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
  static byte _prevValuesIdx = startValues[idx];
  char textBox[8];
  char menuBuffer[8];

  if (levelChange == HIGH) {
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

  if (startValues[idx] != _prevValuesIdx) {
    displayMenuLevel(idx, previdx, 2);
    _prevValuesIdx = startValues[idx];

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
  if (dataFromSwitchingUnit.tebyte == pgm_read_byte(&ALARM_TEMPS[0]) ||
      dataFromSwitchingUnit.tebyte == dataToSwitchingUnit.startOfBoiling ||
      dataFromSwitchingUnit.tebyte == dataToSwitchingUnit.startOfDokap) {
    alarmtype = 1;
  } else if (dataFromSwitchingUnit.tebyte == pgm_read_byte(&ALARM_TEMPS[1])) {
    alarmtype = 2;
  }

  // Check oil temperature thresholds
  if (dataFromSwitchingUnit.t2byte == pgm_read_byte(&ALARM_TEMPS[2])) {
    alarmtype = 1;
  } else if (dataFromSwitchingUnit.t2byte == pgm_read_byte(&ALARM_TEMPS[3])) {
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
  static byte prevbyte;
  static byte prevb2te;
  static int prevvykon;
  static int prevdelta;
  static byte previndik;
  static int prevrevykon;
  static unsigned long previous_timeStamp;
  static int previous_target_delta;
  static byte previous_Boiling_Point;
  static byte previous_Dokap_Point;

  if ((prevbyte != dataFromSwitchingUnit.tebyte) |
      (prevb2te != dataFromSwitchingUnit.t2byte)) {
    prevbyte = dataFromSwitchingUnit.tebyte;
    prevb2te = dataFromSwitchingUnit.t2byte;
    _dataChange |= B00000001;
  }

  if (previous_target_delta != dataFromSwitchingUnit.targetDelta) {
    previous_target_delta = dataFromSwitchingUnit.targetDelta;
    _dataChange = B00000010 | _dataChange;
  }

  if (prevvykon != dataFromSwitchingUnit.vykon) {
    prevvykon = dataFromSwitchingUnit.vykon;
    _dataChange = B00000100 | _dataChange;
  }

  if (prevdelta != dataFromSwitchingUnit.delta) {
    prevdelta = dataFromSwitchingUnit.delta;
    _dataChange = B00001000 | _dataChange;
  }

  if (previndik != dataFromSwitchingUnit.indik) {
    previndik = dataFromSwitchingUnit.indik;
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

  if (previous_timeStamp != dataFromSwitchingUnit.timeStamp) {
    previous_timeStamp = dataFromSwitchingUnit.timeStamp;
    _dataChange = B10000000 | _dataChange;
  }

  // if (_dataChange == B00010000) _dataChange = 0;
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

void levelZeroDisplay(byte changeNumber) {
  char textBox[8];
  char buffer[8];

    Serial.print("indik = ");
    Serial.print(dataFromSwitchingUnit.indik, BIN);
    Serial.print(" changeNumber = ");
    Serial.println(changeNumber, BIN);

// At the start of temperature section:
tft.setTextSize(3);

// Handle steam temperature
if (dataFromSwitchingUnit.indik & B00001000) {
    // Steam sensor failed - clear any temperature and show ERR
    if (previousData.indik & B00001000) {
        txtBox(2, lineVPosition[0], lineHPosition[1], "ERR");
    }
    txtBox(0, lineVPosition[0], lineHPosition[1], "ERR");
} else {
    // Steam sensor working - show temperature
    if (previousData.indik & B00001000) {
        txtBox(2, lineVPosition[0], lineHPosition[1], "ERR");
    }
    itoa(previousData.tebyte, textBox, 10);
    txtBox(2, lineVPosition[0], lineHPosition[1], textBox);
    itoa(dataFromSwitchingUnit.tebyte, textBox, 10);
    txtBox(0, lineVPosition[0], lineHPosition[1], textBox);
}

// Handle oil temperature
if (dataFromSwitchingUnit.indik & B00010000) {
    // Oil sensor failed - clear any temperature and show ERR
    if (previousData.indik & B00010000) {
        txtBox(2, lineVPosition[1], lineHPosition[1], "ERR");
    }
    txtBox(0, lineVPosition[1], lineHPosition[1], "ERR");
} else {
    // Oil sensor working - show temperature
    if (previousData.indik & B00010000) {
        txtBox(2, lineVPosition[1], lineHPosition[1], "ERR");
    }
    itoa(previousData.t2byte, textBox, 10);
    txtBox(2, lineVPosition[1], lineHPosition[1], textBox);
    itoa(dataFromSwitchingUnit.t2byte, textBox, 10);
    txtBox(0, lineVPosition[1], lineHPosition[1], textBox);
}

  if (changeNumber & POWER_CHANGE) {
    itoa(previousData.vykon, textBox, 10);
    txtBox(2, lineVPosition[2], lineHPosition[1], textBox);
    itoa(dataFromSwitchingUnit.vykon, textBox, 10);
    txtBox(0, lineVPosition[2], lineHPosition[1], textBox);
  }

  if (changeNumber & DELTA_CHANGE) {
    itoa(previousData.delta, textBox, 10);
    txtBox(2, lineVPosition[3], lineHPosition[1], textBox);
    itoa(dataFromSwitchingUnit.delta, textBox, 10);
    txtBox(0, lineVPosition[3], lineHPosition[1], textBox);
  }

  tft.setTextSize(2);

  if (changeNumber & TIME_CHANGE) {
    char timeBuffer[9];
    formatTime(previousData.timeStamp, timeBuffer);
    txtBox(2, lineVPosition[4], lineHPosition[1], timeBuffer);
    formatTime(dataFromSwitchingUnit.timeStamp, timeBuffer);
    txtBox(0, lineVPosition[4], lineHPosition[1], timeBuffer);
    
    tft.setTextSize(3);
    // Steam temperature sensor (bit 3)
    if (dataFromSwitchingUnit.indik & B00001000) {
        txtBox(0, lineVPosition[0], lineHPosition[1], "ERR");
    }
    
    // Oil temperature sensor (bit 4)
    if (dataFromSwitchingUnit.indik & B00010000) {
        txtBox(0, lineVPosition[1], lineHPosition[1], "ERR");
    }
    tft.setTextSize(2);
  }

  if (changeNumber & TARGET_CHANGE) {
    if (previousData.targetDelta >= 50) {
      strcpy_P(buffer, MAX_STR);
      txtBox(2, lineVPosition[5], lineHPosition[1], buffer);
    } else {
      itoa(previousData.targetDelta, textBox, 10);
      txtBox(2, lineVPosition[5], lineHPosition[1], textBox);
    }

    if (dataFromSwitchingUnit.targetDelta >= 50) {
      strcpy_P(buffer, MAX_STR);
      txtBox(0, lineVPosition[5], lineHPosition[1], buffer);
    } else {
      itoa(dataFromSwitchingUnit.targetDelta, textBox, 10);
      txtBox(0, lineVPosition[5], lineHPosition[1], textBox);
    }
  }

  if (changeNumber & BOILING_CHANGE) {
    itoa(dataToSwitchingUnit.startOfBoiling, textBox, 10);
    txtBox(2, lineVPosition[6], lineHPosition[1], textBox);
    txtBox(0, lineVPosition[6], lineHPosition[1], textBox);
    itoa(dataToSwitchingUnit.startOfDokap, textBox, 10);
    txtBox(2, lineVPosition[7], lineHPosition[1], textBox);
    txtBox(0, lineVPosition[7], lineHPosition[1], textBox);
  }

  if ((changeNumber & STATUS_CHANGE) || (changeNumber == 0xFF)) {
    if (changeNumber == 0xFF) {
      strcpy_P(buffer,
               (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
      txtBox(0, lineVPosition[8], lineHPosition[1], buffer);
      strcpy_P(buffer, (dataFromSwitchingUnit.indik & B1) ? OFF_STR : ON_STR);
      txtBox(0, lineVPosition[9], lineHPosition[1], buffer);
      strcpy_P(buffer, (dataFromSwitchingUnit.indik & B10) ? OFF_STR : ON_STR);
      txtBox(0, lineVPosition[10], lineHPosition[1], buffer);
    } else {
      if ((previousData.indik & B100) != (dataFromSwitchingUnit.indik & B100)) {
        strcpy_P(buffer, (previousData.indik & B100) ? MAN_STR : AUTO_STR);
        txtBox(2, lineVPosition[8], lineHPosition[1], buffer);
        strcpy_P(buffer,
                 (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
        txtBox(0, lineVPosition[8], lineHPosition[1], buffer);
      }
      if ((previousData.indik & B1) != (dataFromSwitchingUnit.indik & B1)) {
        strcpy_P(buffer, (previousData.indik & B1) ? OFF_STR : ON_STR);
        txtBox(2, lineVPosition[9], lineHPosition[1], buffer);
        strcpy_P(buffer, (dataFromSwitchingUnit.indik & B1) ? OFF_STR : ON_STR);
        txtBox(0, lineVPosition[9], lineHPosition[1], buffer);
      }
      if ((previousData.indik & B10) != (dataFromSwitchingUnit.indik & B10)) {
        strcpy_P(buffer, (previousData.indik & B10) ? OFF_STR : ON_STR);
        txtBox(2, lineVPosition[10], lineHPosition[1], buffer);
        strcpy_P(buffer,
                 (dataFromSwitchingUnit.indik & B10) ? OFF_STR : ON_STR);
        txtBox(0, lineVPosition[10], lineHPosition[1], buffer);
      }
    }
  }

  previousData = dataFromSwitchingUnit;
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
               (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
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

  radio.enableAckPayload();
  radio.setRetries(15, 15);
  radio.setPALevel(RF24_PA_LOW);
  radio.setDataRate(RF24_1MBPS);
  radio.setChannel(0);

  // Configure pipes using both addressing methods
  // For the remote control
  // Should be:
  radio.openWritingPipe(addresses[0]);    // Write to Destila's reading pipe
  radio.openReadingPipe(1, addresses[1]); // Read from Destila's writing pipe
  radio.openReadingPipe(2, addresses[2]); // Identification pipe

  // printf_begin();
  radio.printDetails();
}

uint8_t receiver() {
  SPI.begin();
  delay(5);
  radio.startListening();

  if (radio.available()) {
    while (radio.available())
      radio.read(&dataFromSwitchingUnit, sizeof(dataFromSwitchingUnit));
    delay(5);
    radio.writeAckPayload(1, &dataToSwitchingUnit, sizeof(dataToSwitchingUnit));
    // Add this line
    SPI.end();
    delay(5);
    return 1;
  }
  SPI.end();
  delay(5);
  return 0;
}

void updateDisplay(int line, const char *value, byte mode, byte textSize) {
  if (!value) return; // Guard against null pointers

  tft.setTextSize(textSize);
  txtBox(mode, lineVPosition[line], lineHPosition[1], value);
}

void initDisplay() {
  char buffer[10];

  tft.fillScreen(TFT_MAROON);
  tft.fillRect(margin, margin, leftBoxWidth - 1, 310, TFT_GREEN);
  tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310,
               TFT_GREEN);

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
  } else if (level == 2 && changeFlag) {
    if (_idx == 3) {
      strcpy_P(buffer, startValues[3] == 0 ? AUTO_STR : MAN_STR);
    } else {
      itoa(startValues[_idx], buffer, 10);
    }
    txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1], buffer);
  }
}
