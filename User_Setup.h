#ifndef USER_SETUP_LOADED
#define USER_SETUP_LOADED
// Rest of your setup code
#endif

// Display driver
#define ILI9341_DRIVER

// Define pins
#define TFT_MISO 12
#define TFT_MOSI 11
#define TFT_SCLK 13
#define TFT_CS   4
#define TFT_DC   6
#define TFT_RST  5

// Only enable basic font
#define LOAD_GLCD

// SPI settings
#define SPI_FREQUENCY 8000000

// Disable all unused features
#define DISABLE_READING
#define DISABLE_WRITING
#define DISABLE_SMOOTH_CIRCLES
#define DISABLE_ALL_TOUCH
#define DISABLE_ALL_BUTTONS
#define DISABLE_TOUCH_LIBRARY
#define TOUCH_CS -1  // No touch screen - suppress warning

// Additional optimizations
#define DISABLE_FULL_ROTATION
#define DISABLE_EXTRA_ROTATIONS
