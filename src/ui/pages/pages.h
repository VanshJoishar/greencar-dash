#pragma once
#include <Arduino.h>
#include "ecu/ecu_data.h"

// A page = "draw your static layout once" + "update the changing values".
struct Page {
  const char* name;
  void (*enter)();
  void (*update)(const EcuData& d, bool linked, uint32_t nowMs);
};

extern const Page PAGE_RACE;
extern const Page PAGE_ENGINE;
extern const Page PAGE_FUEL;
extern const Page PAGE_DIAG;

// Swipe order: add or reorder pages here.
extern const Page* const PAGES[];
extern const int PAGE_COUNT;
