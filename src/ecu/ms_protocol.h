#pragma once
#include <Arduino.h>
#include "ecu_data.h"

// Decodes one MegaSquirt "advanced realtime broadcast" CAN frame (11-bit ID,
// big-endian). Returns true if the frame was an ECU frame we understood.
bool ms_decode(uint32_t id, const uint8_t* d, uint8_t dlc, EcuData& out);
