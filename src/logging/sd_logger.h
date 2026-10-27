#pragma once
#include <stdint.h>

// SD-card session logging (background task on core 0).
//
// When a card is present and ECU data arrives, a session starts and two CSV
// files are written to /logs on the card:
//   S0007_2026-10-22_1430_Vansh_Joishar_data.csv  one row every SD_LOG_ROW_MS with
//        every decoded channel (blank cell = stale/missing)
//   S0007_2026-10-22_1430_Vansh_Joishar_can.csv   every CAN frame: time, ID, ID name,
//        raw bytes, and the decoded values in that frame
// Both files carry a "driver" column. Nothing is recorded until the driver is
// chosen at boot (sd_logger_set_session).
// The card can be inserted at any time; it is checked every few seconds.
// Data is flushed to the card every SD_FLUSH_MS, so a power cut loses at most that.

enum class SdState : uint8_t { OFF, NO_CARD, READY, LOGGING, ERROR, NOT_RECORDING };

void sd_logger_begin();     // call from setup() after display/IO expander init
SdState sd_logger_state();
// Called when the driver is chosen (at boot, or again from the driver menu mid-session,
// which closes the current files and starts new ones). record=false disables logging.
void sd_logger_set_session(const char *driver, bool record);
// Called by the CAN task for every received frame (never blocks).
void sd_logger_push_frame(uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t ms);
