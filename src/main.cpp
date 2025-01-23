#include <TFT_eSPI.h>
#include <SPI.h>
#include "RF24.h"
#include "nRF24L01.h"
#include <Arduino.h>
#include <EasyButton.h>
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
#define CUSTOM_GREY 0x6B6D  // Updated grey color for TFT_eSPI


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
const char *menuItems[7] = {"Dt1", "Dt2", "Dt3", "m/a",
                            "vyk", "SoB", "SoD"}; // Menu item labels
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
void txtBox(byte _zvyraznenie, int posV, int posH, String _Value);
void levelOneDisplay(byte _idx, byte _previdx);
void levelTwoDisplay(byte _idx, byte _previdx);
void levelZeroDisplay(byte changeNumber);

void activateDisplayLeftSide(byte mode);
void SettingBox();
void clearSettingBox();

void radioSetup();
uint8_t receiver();
//void SerialPrintReceivedData(bool radioStatus);
byte compareValuesToDisplay();
void updateDisplay(int line, String value, byte mode, byte textSize);
void initDisplay();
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
    levelZeroDisplay(0b11111111);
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
    //Serial.print("line 241 vykon for unit =");
    //Serial.println(dataFromSwitchingUnit.vykon, DEC);
  }
}

// Handle level 1 operations - parameter selection
void levelOne() {
  SPI.end();
  if (levelChange == HIGH) {
        if (prevlevel == 0) {
            SPI.end();
            startValues[3] = (dataFromSwitchingUnit.indik & B100) ? 1 : 0;
            // Draw background rectangles
            tft.fillRect(margin, margin, leftBoxWidth - 1, 310, TFT_GREEN);
            tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310, TFT_GREEN);
            SettingBox();
        }

        if (prevlevel == 2) {
            String textBox = (idx == 3) ? (startValues[3] == 0 ? "auto" : "man ") : String(startValues[idx]);
            txtBox(0, lineSmallLettersPosition[idx], lineHPosition[1] + 5, textBox);
            txtBox(1, lineSmallLettersPosition[idx], lineHPosition[1] - 80, String(menuItems[idx]));
        }
  }

  if (idx != previdx) {
    levelOneDisplay(idx, previdx);
    previdx = idx;
  }
}

// Handle level 2 operations - value modification
void levelTwo() {
  static byte _prevValuesIdx = startValues[idx];

  if (levelChange == HIGH) {
    txtBox(0, lineSmallLettersPosition[idx], lineHPosition[1] - 80,
           String(menuItems[idx]));

    String textBox;
    // Handle manual/auto mode display
    if (idx == 3) {
      if (startValues[3] == 0) {
        textBox = "auto";
      } else if (startValues[3] == 1) {
        textBox = "man ";
      }
    } else {
      textBox = String(startValues[idx]);
    }
    txtBox(1, lineSmallLettersPosition[idx], lineHPosition[1] + 5, textBox);
  }

  if (startValues[idx] != _prevValuesIdx) {
    levelTwoDisplay(idx, previdx);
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
  const uint8_t WARNING_TEMP_VAPOR = 30;
  const uint8_t CRITICAL_TEMP_VAPOR = 98;
  const uint8_t WARNING_TEMP_OIL = 140;
  const uint8_t CRITICAL_TEMP_OIL = 150;

  uint8_t alarmtype = 0;

  // Check vapor temperature thresholds
  if (dataFromSwitchingUnit.tebyte == WARNING_TEMP_VAPOR ||
      dataFromSwitchingUnit.tebyte == dataToSwitchingUnit.startOfBoiling ||
      dataFromSwitchingUnit.tebyte == dataToSwitchingUnit.startOfDokap) {
    alarmtype = 1;
  } else if (dataFromSwitchingUnit.tebyte == CRITICAL_TEMP_VAPOR) {
    alarmtype = 2;
  }

  // Check oil temperature thresholds
  if (dataFromSwitchingUnit.t2byte == WARNING_TEMP_OIL) {
    alarmtype = 1;
  } else if (dataFromSwitchingUnit.t2byte == CRITICAL_TEMP_OIL) {
    alarmtype = 2;
  }

  // Handle alarm states
  if (!alarmtype) {
    oneshotswitch = LOW;
    return;
  }

  if (!oneshotswitch) {
    switch (alarmtype) {
    case 1: // Warning alarm
      oneshotswitch = beeper(4, 1000, 1000);
      break;
    case 2: // Critical alarm
      oneshotswitch = beeper(40, 200, 1000);
      break;
    }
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

void txtBox(byte _zvyraznenie, int posV, int posH, String _Value) {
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
  tft.print(_Value);
}

void levelOneDisplay(byte _idx, byte _previdx) {
  tft.setTextSize(3);

  if (levelChange)
    txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1] - 80, String(menuItems[_idx]));

  if (_idx != _previdx) {
    txtBox(0, lineSmallLettersPosition[_previdx], lineHPosition[1] - 80, String(menuItems[_previdx]));
    delay(40);
    txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1] - 80, String(menuItems[_idx]));
    changeFlag = LOW;
  }
}

void levelTwoDisplay(byte _idx, byte _previdx) {
  if (changeFlag == HIGH) {
    tft.setTextSize(3);
    if (_idx == 3) {
      if (startValues[3] == 0) {
        txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1], "auto");
        dataToSwitchingUnit.manaut = 0;
      } else {
        txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1], "man ");
        dataToSwitchingUnit.manaut = 1;
      }
    } else {
      txtBox(1, lineSmallLettersPosition[_idx], lineHPosition[1], String(startValues[_idx]));
      changeFlag = LOW;
    }
  }
}

String formatTime(unsigned long timestamp) {
  byte hours = timestamp / 3600;
  byte minutes = (timestamp % 3600) / 60;
  byte seconds = timestamp % 60;

  String timeStr =
      (hours < 10 ? "0" : "") + String(hours) + ":" +
      (minutes < 60 ? (minutes < 10 ? "0" : "") + String(minutes) : "00") +
      ":" + (seconds < 60 ? (seconds < 10 ? "0" : "") + String(seconds) : "00");
  timeStr.reserve(8);
  while (timeStr.length() < 8) {
    timeStr += " ";
  }
  return timeStr;
}

void levelZeroDisplay(byte changeNumber) {
  const byte TEMP_CHANGE = B00000001;
  const byte TARGET_CHANGE = B00000010;
  const byte POWER_CHANGE = B00000100;
  const byte DELTA_CHANGE = B00001000;
  const byte STATUS_CHANGE = B00010000;
  const byte BOILING_CHANGE = B01000000;
  const byte TIME_CHANGE = B10000000;

  if (changeNumber & TEMP_CHANGE) {
    updateDisplay(0, String(previousData.tebyte, 10), 2, 3);
    updateDisplay(1, String(previousData.t2byte, 10), 2, 3);
    updateDisplay(0, String(dataFromSwitchingUnit.tebyte, 10), 0, 3);
    updateDisplay(1, String(dataFromSwitchingUnit.t2byte, 10), 0, 3);
  }
  if (changeNumber & POWER_CHANGE) {
    updateDisplay(2, String(previousData.vykon, 10), 2, 3);
    updateDisplay(2, String(dataFromSwitchingUnit.vykon, 10), 0, 3);
  }
  if (changeNumber & DELTA_CHANGE) {
    updateDisplay(3, String(previousData.delta, 10), 2, 3);
    updateDisplay(3, String(dataFromSwitchingUnit.delta, 10), 0, 3);
  }

  if (changeNumber & TIME_CHANGE) {
    updateDisplay(4, formatTime(previousData.timeStamp), 2, 2);
    updateDisplay(4, formatTime(dataFromSwitchingUnit.timeStamp), 0, 2);
  }

  if (changeNumber & TARGET_CHANGE) {
    strcpy_P(buffer, MAX_STR);
    String oldTarget = (previousData.targetDelta >= 50)
                           ? buffer
                           : String(previousData.targetDelta);
    String newTarget = (dataFromSwitchingUnit.targetDelta >= 50)
                           ? buffer
                           : String(dataFromSwitchingUnit.targetDelta);
    updateDisplay(5, oldTarget, 2, 2);
    updateDisplay(5, newTarget, 0, 2);
  }

  if (changeNumber & BOILING_CHANGE) {
    updateDisplay(6, String(dataToSwitchingUnit.startOfBoiling, 10), 2, 2);
    updateDisplay(7, String(dataToSwitchingUnit.startOfDokap, 10), 2, 2);
    updateDisplay(6, String(dataToSwitchingUnit.startOfBoiling, 10), 0, 2);
    updateDisplay(7, String(dataToSwitchingUnit.startOfDokap, 10), 0, 2);
  }

  if ((changeNumber & STATUS_CHANGE) || (changeNumber == 0xFF)) {
    if (changeNumber == 0xFF) {
      strcpy_P(buffer,
               (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
      updateDisplay(8, buffer, 0, 2);
      strcpy_P(buffer, (dataFromSwitchingUnit.indik & B1) ? OFF_STR : ON_STR);
      updateDisplay(9, buffer, 0, 2);
      strcpy_P(buffer, (dataFromSwitchingUnit.indik & B10) ? OFF_STR : ON_STR);
      updateDisplay(10, buffer, 0, 2);
    } else {
      if ((previousData.indik & B100) != (dataFromSwitchingUnit.indik & B100)) {
        strcpy_P(buffer, (previousData.indik & B100) ? MAN_STR : AUTO_STR);
        updateDisplay(8, buffer, 2, 2);
        strcpy_P(buffer,
                 (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
        updateDisplay(8, buffer, 0, 2);
      }
      if ((previousData.indik & B1) != (dataFromSwitchingUnit.indik & B1)) {
        strcpy_P(buffer, (previousData.indik & B1) ? OFF_STR : ON_STR);
        updateDisplay(9, buffer, 2, 2);
        strcpy_P(buffer, (dataFromSwitchingUnit.indik & B1) ? OFF_STR : ON_STR);
        updateDisplay(9, buffer, 0, 2);
      }
      if ((previousData.indik & B10) != (dataFromSwitchingUnit.indik & B10)) {
        strcpy_P(buffer, (previousData.indik & B10) ? OFF_STR : ON_STR);
        updateDisplay(10, buffer, 2, 2);
        strcpy_P(buffer,
                 (dataFromSwitchingUnit.indik & B10) ? OFF_STR : ON_STR);
        updateDisplay(10, buffer, 0, 2);
      }
    }
  }

  previousData = dataFromSwitchingUnit;
}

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

void SettingBox() {
  String textBox;
  tft.setTextSize(3);

  for (byte i = 0; i <= 6; i++) {
    if (i == idx)
      txtBox(1, lineSmallLettersPosition[i], lineHPosition[1] - 80,
             String(menuItems[i]));
    else
      txtBox(0, lineSmallLettersPosition[i], lineHPosition[1] - 80,
             String(menuItems[i]));
  }

  strcpy_P(buffer, (dataFromSwitchingUnit.indik & B100) ? MAN_STR : AUTO_STR);
  textBox = String(buffer);

  txtBox(0, lineSmallLettersPosition[0], lineHPosition[1],
         String(dataToSwitchingUnit.redt1, 10));
  txtBox(0, lineSmallLettersPosition[1], lineHPosition[1],
         String(dataToSwitchingUnit.redt2, 10));
  txtBox(0, lineSmallLettersPosition[2], lineHPosition[1],
         String(dataToSwitchingUnit.redt3, 10));
  txtBox(0, lineSmallLettersPosition[3], lineHPosition[1], textBox);
  txtBox(0, lineSmallLettersPosition[4], lineHPosition[1],
         String(dataToSwitchingUnit.revykon, 10));
  txtBox(0, lineSmallLettersPosition[5], lineHPosition[1],
         String(dataToSwitchingUnit.startOfBoiling, 10));
  txtBox(0, lineSmallLettersPosition[6], lineHPosition[1],
         String(dataToSwitchingUnit.startOfDokap, 10));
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

void updateDisplay(int line, String value, byte mode, byte textSize) {
  tft.setTextSize(textSize);
  txtBox(mode, lineVPosition[line], lineHPosition[1], value);
}
/*
void SerialPrintReceivedData(bool radioStatus) {
  //uint8_t hodiny = dataFromSwitchingUnit.timeStamp / 3600;
  //uint8_t minuty = (dataFromSwitchingUnit.timeStamp - (hodiny * 3600)) / 60;

  debugPrint("debugging - 10:   ");
  debugPrint(dataFromSwitchingUnit.timeStamp);
  debugPrint(F("  at:  "));
  debugPrint(hodiny);
  debugPrint(":");
  debugPrint(minuty);
  debugPrint(" dataChange: ");
  debugPrint(compareValuesToDisplay());
  debugPrint(" tp:");
  debugPrint(dataFromSwitchingUnit.tebyte);
  debugPrint(" to:");
  debugPrint(dataFromSwitchingUnit.t2byte);
  debugPrint(" vyk:");
  debugPrint(dataFromSwitchingUnit.vykon);
  debugPrint(" dt:");
  debugPrintln(dataFromSwitchingUnit.delta);
  debugPrint(" riadenie = ");
  debugPrint(aktualRiadenie == 0 ? " auto " : "  man ");
  debugPrint(" indik:");
  debugPrint(dataFromSwitchingUnit.indik);
  debugPrint("  required delta =");
  debugPrintln(dataFromSwitchingUnit.targetDelta);
  debugPrintln("  ");
  debugPrint(" levelchange: ");
  debugPrint(levelChange);
  debugPrint(" changeFlag:");
  debugPrint(changeFlag);
  debugPrint(" radioStatus:");
  debugPrintln(radioStatus);
  if (debug) delay(100);
}

bool waitForDestilaIdentification() {
  radio.openReadingPipe(2, pipes[2]); // Use the identification pipe

  tft.begin();
  tft.setTextSize(2);
  tft.fillScreen(TFT_MAROON);
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(20, 120);
  tft.print("Waiting for destila...");

  unsigned long startTime = millis();

  while ((millis() - startTime) < 30000) {
    radio.startListening();
    if (radio.available()) {
      radio.read(&iPacket, sizeof(iPacket));
      if (iPacket.deviceType == DEVICE_DESTILA) {
        printIdentificationData(); // Print received data to Serial
        tft.fillScreen(TFT_MAROON);
        tft.setCursor(20, 120);
        tft.print("Connected to Destila!");
        delay(1000);
        return true;
      }
    }
    delay(100);
  }
  return false;
}
uint8_t receiveIdentification() {
  radio.openReadingPipe(2, addresses[2]);
  delay(5);
  bool success;

  radio.startListening();
  int packetSize = sizeof(iPacket);
  if (radio.available()) {
    while (radio.available())
      radio.read(&iPacket, packetSize);
    // printIdentificationData();  // Print received data
    Serial.print("Identification received = ");
    success = 1;
  } else {
    success = 0;
  }

  Serial.print("Identification received = ");
  Serial.println(success);
  return success;
}

void printIdentificationData() {
  Serial.println("-------- Device Identification --------");
  Serial.print("Device Type: ");
  switch (iPacket.deviceType) {
  case DEVICE_DESTILA:
    Serial.println("Destila");
    break;
  case DEVICE_MUSHROOM:
    Serial.println("Mushroom");
    break;
  case DEVICE_GREENHOUSE:
    Serial.println("Greenhouse");
    break;
    // Add other cases as needed
  }
  Serial.print("Firmware Version: ");
  Serial.println(iPacket.firmwareVersion);
  Serial.println("------------------------------------");
}

void alarmTests() {

  // In loop():
  if (runTests) {
    if (millis() - testTimer >= 10000) { // 5s to hear complete alarm sequence
      testTimer = millis();

      switch (testState) {
      case 0:
        Serial.println("Test 1: Vapor warning (30°C)");
        dataFromSwitchingUnit.tebyte = 30;
        beeper(4, 1000, 1000);
        break;

      case 1:
        dataFromSwitchingUnit.tebyte = 0;
        break;

      case 2:
        Serial.println("Test 2: Vapor critical (98°C)");
        dataFromSwitchingUnit.tebyte = 98;
        beeper(40, 200, 1000);
        break;

      case 3:
        dataFromSwitchingUnit.tebyte = 0;
        break;

      case 4:
        Serial.println("Test 3: Oil warning (140°C)");
        dataFromSwitchingUnit.t2byte = 140;
        beeper(4, 1000, 1000);
        break;

      case 5:
        dataFromSwitchingUnit.t2byte = 0;
        break;

      case 6:
        Serial.println("Test 4: Oil critical (150°C)");
        dataFromSwitchingUnit.t2byte = 150;
        beeper(40, 200, 1000);
        break;

      case 7:
        dataFromSwitchingUnit.t2byte = 0;
        break;

      case 8:
        Serial.println("Test 5: Start of boiling");
        dataFromSwitchingUnit.tebyte = dataToSwitchingUnit.startOfBoiling;
        beeper(4, 1000, 1000);
        break;

      case 9:
        dataFromSwitchingUnit.tebyte = 0;
        break;

      case 10:
        Serial.println("Test 6: Start of dokap");
        dataFromSwitchingUnit.tebyte = dataToSwitchingUnit.startOfDokap;
        beeper(4, 1000, 1000);
        break;

      case 11:
        dataFromSwitchingUnit.tebyte = 0;
        runTests = false;
        Serial.println("Tests completed");
        break;
      }
      testState++;
    }
  }
}
*/


void initDisplay() {
    tft.fillScreen(TFT_MAROON);
    tft.fillRect(margin, margin, leftBoxWidth - 1, 310, TFT_GREEN);
    tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310, TFT_GREEN);
    
    tft.setTextColor(TFT_BLACK, TFT_GREEN);
    tft.setTextSize(3);
    
    txtBox(0, lineVPosition[0], lineHPosition[1] - tft.textWidth("Tp") - 15, "Tp");
    txtBox(0, lineVPosition[1], lineHPosition[1] - tft.textWidth("To") - 15, "To");
    txtBox(0, lineVPosition[2], lineHPosition[1] - tft.textWidth("Vykon") - 15, "Vykon");
    txtBox(0, lineVPosition[3], lineHPosition[1] - tft.textWidth("Delta") - 15, "Delta");

    tft.setTextSize(2);
    txtBox(0, lineVPosition[4], lineHPosition[1] - tft.textWidth("Time") - 15, "Time");
    txtBox(0, lineVPosition[5], lineHPosition[1] - tft.textWidth("Target Dt") - 15, "Target Dt");
    txtBox(0, lineVPosition[6], lineHPosition[1] - tft.textWidth("Boiling") - 15, "Boiling");
    txtBox(0, lineVPosition[7], lineHPosition[1] - tft.textWidth("Dokap") - 15, "Dokap");
    txtBox(0, lineVPosition[8], lineHPosition[1] - tft.textWidth("Riadenie") - 15, "Riadenie");
    txtBox(0, lineVPosition[9], lineHPosition[1] - tft.textWidth("heater") - 15, "heater");
    txtBox(0, lineVPosition[10], lineHPosition[1] - tft.textWidth("pump") - 15, "pump");
}

void clearDisplaySides() {
    // Clear right side
    tft.fillRect(posH2 - 4, margin, 240 - leftBoxWidth - 3 * margin, 310, TFT_GREEN);
    
    // Clear left side values
    tft.setTextColor(TFT_GREEN, TFT_GREEN);
    for(int i = 0; i <= 10; i++) {
        txtBox(2, lineVPosition[i], lineHPosition[1], "    ");
    }
}