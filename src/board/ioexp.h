#pragma once
#include <Arduino.h>

// CH422G shared LCD control and DI0 inputs.
bool ioexp_begin();
void ioexp_write(uint8_t mask);
void ioexp_set(uint8_t bit, bool level);

// Read the Waveshare isolated DI0 input. Restores output mode and last output
// latch immediately. Return false on communication failure.
bool ioexp_read_di0(bool &active);
