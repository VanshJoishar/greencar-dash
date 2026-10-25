#pragma once
#include <Arduino.h>
#include "ui/limits.h"
#include "ecu/ecu_data.h"

enum class AlertLevel : uint8_t { NORMAL, WARNING, CRITICAL };
void alarms_update(const EcuData& d, bool linked, uint32_t now);
AlertLevel alarms_get(Channel c);
AlertLevel alarms_worst();
void alarms_diag(Channel c, float value, bool valid);
void alarms_clear_diag();
// Runtime thresholds (defaults from limits.h; settings/settings.cpp overrides them).
void alarms_set_limits(Channel c, const Limits &l);
bool alarms_flash_on(uint32_t now);
