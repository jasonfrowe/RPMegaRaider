#ifndef HUD_H
#define HUD_H

#include <stdint.h>
#include <stdbool.h>

// The colours of the text (hud.c has the palette)
enum {
    COL_NONE,    // see-through
    COL_PANEL,   // back of the panels
    COL_BAR,     // back of a panel's heading
    COL_CHOSEN,  // back of the chosen line in a menu
    COL_DIM,
    COL_GREY,
    COL_WHITE,
    COL_RED,
    COL_GREEN,
    COL_YELLOW,
    COL_CYAN,
};

// CP437
#define GLYPH_ARROW_R "\x10"
#define GLYPH_DIAMOND 0x04
#define GLYPH_BLOCK   0xFE

// Set up Mode 1 character config in XRAM and register the text plane.
// Call once during graphics initialisation.
void hud_init(void);

// All positions are of characters: 40x30.
void clear_text_screen(void);
void text_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t back);
void draw_text(uint8_t x, uint8_t y, const char *str, uint8_t color, uint8_t back);
void draw_score(uint8_t x, uint8_t y, int32_t score, uint8_t color, uint8_t back); // 6 digits
void draw_pips(uint8_t x, uint8_t y, uint8_t glyph, uint8_t n, uint8_t of, uint8_t color); // on COL_PANEL
void draw_panel(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const char *heading, uint8_t color);

// Score management.
void    hud_add_score(int32_t delta);   // clamps to [0, 999999]
void    hud_reset_score(void);
int32_t hud_get_score(void);

// The line at the top: the shield's charges, the score and the shards.
void show_hud(void);   // draws all of it
void update_hud(void); // draws what's changed

#endif // HUD_H
