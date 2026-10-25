#pragma once
// The SD card's chip-select is CH422G EXIO4. Reading the DI0 button briefly
// releases all CH422G pins (including that chip-select), so the button poll and
// SD transfers must never overlap. The SD logger holds this lock during file
// operations; the button poll only *tries* to take it and skips a poll if busy.
void sdbus_init();
void sdbus_take();       // blocking (SD logger task)
bool sdbus_try_take();   // non-blocking (button poll); true if no SD logger exists
void sdbus_give();
