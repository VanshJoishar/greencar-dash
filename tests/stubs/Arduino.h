#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define PROGMEM
inline uint8_t pgm_read_byte(const void* p){return *(const uint8_t*)p;}
inline uint16_t pgm_read_word(const void* p){return *(const uint16_t*)p;}
inline uint32_t pgm_read_dword(const void* p){return *(const uint32_t*)p;}
uint32_t millis();
void delay(int);
class PrintStream {public: void println(const char*);void begin(int);int printf(const char*,...);};
extern PrintStream Serial;

class ESPClass {public: uint32_t getFreeHeap() const; uint32_t getFreePsram() const;};
extern ESPClass ESP;
