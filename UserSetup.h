#define ST7735_DRIVER
#define TFT_WIDTH  80
#define TFT_HEIGHT 160
#define ST7735_REDTAB160x80
#define TFT_INVERSION_OFF

// VSPI — общая шина с CC1101
#define TFT_MOSI  23
#define TFT_SCLK  18
#define TFT_CS    22
#define TFT_DC    26
#define TFT_RST   16
#define TFT_MISO  19

// Подсветка (если BLK на GPIO27)
#define TFT_BL    27
#define TFT_BACKLIGHT_ON HIGH

#define SPI_FREQUENCY        20000000
#define SPI_READ_FREQUENCY   20000000

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF
#define SMOOTH_FONT

//остальное в коде
