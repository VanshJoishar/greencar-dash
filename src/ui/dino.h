#pragma once
#include <stdint.h>
#include "board/page_button.h"

// Bearcat Runner: one-button endless runner (tap = jump) with Baxter over autocross cones.
// Drawn with small off-screen patches only, so the RGB panel never shifts.
void dino_draw_title_overlay();               // sprites + best score on the title card
void dino_start(uint32_t now);                // clear screen, start a new run
void dino_update(ButtonEvent btn, uint32_t now);  // call once per UI frame while playing
