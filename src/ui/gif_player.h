#pragma once
#include <stdint.h>

// Looping animation for the easter-egg menu (src/ui/gif_data.h, made by
// tools/build_gif.py). Frames are JPEGs decoded straight into the framebuffer.
void gif_player_start(uint32_t now);    // draw the first frame (screen already cleared)
void gif_player_update(uint32_t now);   // call every UI frame; draws the next frame when due
