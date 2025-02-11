#ifndef MAIN_H
#define MAIN_H
#include <Arduino.h>
#define debug 1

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
#define CUSTOM_GREY 0x6B6D

// Enums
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

// Data structures
union deviceData {
  struct {
    DeviceType deviceType;
    unsigned long tebyte;
    unsigned long t2byte;
    unsigned long dutyCykle;
    unsigned long delta;
    unsigned long timeStamp;
    unsigned long targetDeltaToRemote;
    uint8_t indik;
  } destila;

  struct {
    DeviceType deviceType;
    uint16_t temperature;
    uint16_t humidity;
    uint16_t timeParam1;
    uint16_t timeParam2;
    uint16_t co2Level;
    uint16_t timeStamp;
    uint8_t status;
  } mushroom;
};

struct recStruct {
  bool manaut;
  int revykon;
  uint8_t startOfBoiling;
  uint8_t startOfDokap;
  byte redt1;
  byte redt2;
  byte redt3;
};

// Constants
extern const uint8_t margin;
extern const uint8_t posH1;
extern const uint8_t posH2;
extern const int posV1, posV2, posV3, posV4, posV5, posV6, posV7, posV8, posV9,
    posV10, posV11;
extern const int posVl2, posVl3, posVl4, posVl5, posVl6, posVl7, posVl8, posVl9,
    posVl10;

extern const byte TEMP_CHANGE;
extern const byte TARGET_CHANGE;
extern const byte POWER_CHANGE;
extern const byte DELTA_CHANGE;
extern const byte STATUS_CHANGE;
extern const byte BOILING_CHANGE;
extern const byte TIME_CHANGE;

// Add inside the header guards
extern const PROGMEM uint8_t ALARM_TEMPS[];
extern const PROGMEM uint16_t ALARM_PARAMS[];

// Function declarations
void setup();
void loop();
void buttonHPressedTwoSeconds();
void buttonTPressedTwoSeconds();
void buttonTPressed();
void buttonHPressed();
void buttobMOressed();
void signals();
void beep();
void initScreens();
void radioSetup();
void buttonTISR();
void buttonHISR();
void levelZero(uint8_t _radioStatus);
void levelOne();
void levelTwo();
bool beeper(int beeps, unsigned int periodaPipania, int frequency);
void txtBox(byte _zvyraznenie, int posV, int posH, const char *_Value);
void levelZeroDisplay(byte changeNumber);
void displayMenuLevel(byte _idx, byte _previdx, byte level);
void displayMushroomData(byte changeNumber);
void displayDestilaData(byte changeNumber);
void SettingBox();
void clearSettingBox();
void deviceCode(uint8_t _radioStatus);
uint8_t receiver();
byte compareValuesToDisplay();
void updateDisplay(int line, const char *value, byte mode, byte textSize);
void initDisplay();
void formatTime(unsigned long timestamp, char *buffer);
int menuEnd(unsigned long endtime, int CurrentLevel, byte _idx);
void initDestilaParameters();
void initMushroomParameters();
void initDeviceParameters();
void initDisplayBackground();
// void logTemperature();

enum MenuState { STATE_ZERO, STATE_ONE, STATE_TWO };

#endif // MAIN_H
