#pragma once
// Host shim for ReelTwo.h: just enough for core/Animation.h and core/Marcduino.h.
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#define PROGMEM
#define F(s) s
#define UNUSED_ARG(a) (void)(a);
#define strlen_P strlen
#define strncmp_P strncmp
class __FlashStringHelper;
typedef const __FlashStringHelper *PROGMEMString;
#define SizeOfArray(a) (sizeof(a) / sizeof((a)[0]))
unsigned long millis();
class Stream { public: virtual ~Stream() {} virtual int available() = 0; virtual int read() = 0; virtual size_t write(const uint8_t *, size_t) { return 0; } size_t write(uint8_t c) { return write(&c, 1); } size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); } };
class HardwareSerial : public Stream {};

// Arduino pieces used by ReelTwo's servo headers and MarcduinoPanel.h.
#include <algorithm>
#include <cmath>
using std::max;
using std::min;
typedef uint8_t byte;
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define HIGH 1
#define LOW 0
#define OUTPUT 1
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
void delay(unsigned long);
inline long random(long lo, long) { return lo; }
inline long random(long) { return 0; }
