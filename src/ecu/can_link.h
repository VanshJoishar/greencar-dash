#pragma once
#include <Arduino.h>

struct CanFrameInfo {
  uint32_t id;
  uint8_t  dlc;
  uint8_t  data[8];
  uint32_t lastMs;
  uint32_t count;
};

struct CanStats {
  uint32_t rxTotal;
  uint32_t rxPerSec;
  uint32_t rxMissed;
  uint32_t busErrors;
  uint32_t txErrCnt;
  uint32_t rxErrCnt;
  uint8_t  state;      // twai_state_t: 0 stopped, 1 running, 2 bus-off, 3 recovering
  bool     started;
};

bool can_begin();                                   // install driver + start RX task (core 0)
void can_get_stats(CanStats& out);
int  can_get_recent(CanFrameInfo* dst, int maxN);   // distinct IDs seen, sorted by ID
