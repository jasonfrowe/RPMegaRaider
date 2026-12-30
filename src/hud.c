#include <rp6502.h>
#include "xram.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "constants.h"
#include "hud.h"
#include "runningman.h"

#define RGB(r, g, b) ((b) << 11 | (g) << 6 | 0x20 | (r))

static const uint16_t text_palette[16] = {
    0,              // COL_NONE
    RGB(3, 2, 9),   // COL_PANEL
    RGB(9, 6, 22),  // COL_BAR
    RGB(23, 3, 10), // COL_CHOSEN
    RGB(11, 11, 20), // COL_DIM
    RGB(19, 20, 26),
    RGB(31, 31, 31),
    RGB(31, 9, 9),
    RGB(10, 28, 11),
    RGB(31, 27, 8),
    RGB(9, 27, 31),
};

// ---------------------------------------------------------------------------
// Score state
// ---------------------------------------------------------------------------
static int32_t s_score = 0;

void hud_reset_score(void) { s_score = 0; }
int32_t hud_get_score(void) { return s_score; }

void hud_add_score(int32_t delta)
{
    s_score += delta;
    if (s_score < 0)      s_score = 0;
    if (s_score > 999999) s_score = 999999;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------
void hud_init(void)
{
    RIA.addr0 = TEXT_PALETTE;
    RIA.step0 = 1;
    for (uint8_t i = 0; i < 16; i++) {
        RIA.rw0 = text_palette[i] & 0xFF;
        RIA.rw0 = text_palette[i] >> 8;
    }
    clear_text_screen();

    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, x_wrap,        false);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, y_wrap,        false);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, x_pos_px,      0);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, y_pos_px,      0);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, width_chars,   TEXT_W);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, height_chars,  TEXT_H);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, xram_data_ptr, TEXT_DATA_BASE);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, xram_palette_ptr, TEXT_PALETTE);
    xram0_struct_set(TEXT_MODE1_CFG, mode1_config_t, xram_font_ptr,    0xFFFF); // system CP437 font

    // Mode 1 (character), options=2 (4-bit color), config at TEXT_MODE1_CFG, plane 2
    xregn(1, 0, 1, 4, 1, 2, TEXT_MODE1_CFG, 2);
}

static void text_at(uint8_t x, uint8_t y)
{
    RIA.addr0 = TEXT_DATA_BASE + ((unsigned)y * TEXT_W + x) * 2u;
    RIA.step0 = 1;
}

void text_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t back)
{
    back <<= 4;
    for (; h; h--, y++) {
        text_at(x, y);
        for (uint8_t i = w; i; i--) {
            RIA.rw0 = ' ';
            RIA.rw0 = back;
        }
    }
}

void clear_text_screen(void)
{
    text_fill(0, 0, TEXT_W, TEXT_H, COL_NONE);
}

void draw_text(uint8_t x, uint8_t y, const char *str, uint8_t color, uint8_t back)
{
    text_at(x, y);
    color |= back << 4;
    while (*str) {
        RIA.rw0 = *str++;
        RIA.rw0 = color;
    }
}

void draw_score(uint8_t x, uint8_t y, int32_t score, uint8_t color, uint8_t back)
{
    char buf[7];
    buf[6] = '\0';
    for (uint8_t i = 6; i; ) {
        buf[--i] = (char)('0' + score % 10);
        score /= 10;
    }
    draw_text(x, y, buf, color, back);
}

void draw_pips(uint8_t x, uint8_t y, uint8_t glyph, uint8_t n, uint8_t of, uint8_t color)
{
    text_at(x, y);
    for (uint8_t i = 0; i < of; i++) {
        RIA.rw0 = glyph;
        RIA.rw0 = COL_PANEL << 4 | (i < n ? color : COL_DIM);
    }
}

void draw_panel(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const char *heading, uint8_t color)
{
    text_fill(x, y, w, 1, COL_BAR);
    text_fill(x, y + 1, w, h - 1, COL_PANEL);
    draw_text(x + (w - (uint8_t)strlen(heading)) / 2, y, heading, color, COL_BAR);
}

// ---------------------------------------------------------------------------
// The line at the top
// ---------------------------------------------------------------------------
static struct {
    int32_t score;
    uint8_t shield, shards;
} shown;

void show_hud(void)
{
    text_fill(0, 0, TEXT_W, 1, COL_PANEL);
    draw_text(27, 0, "SHARDS", COL_GREY, COL_PANEL);
    shown.score = -1;
    shown.shield = shown.shards = 0xFF;
    update_hud();
}

void update_hud(void)
{
    uint8_t shield = runningman_get_shield();
    uint8_t shards = runningman_get_shards();
    if (shown.shield != shield) {
        shown.shield = shield;
        // Without a charge the next hit is the last
        draw_text(1, 0, "SHIELD", shield ? COL_GREY : COL_RED, COL_PANEL);
        draw_pips(8, 0, GLYPH_BLOCK, shield, MAX_SHIELD_CHARGES, shield == 1 ? COL_YELLOW : COL_CYAN);
    }
    if (shown.shards != shards) {
        shown.shards = shards;
        draw_pips(34, 0, GLYPH_DIAMOND, shards, SHARDS_IN_MAZE, COL_GREEN);
    }
    if (shown.score != s_score) {
        shown.score = s_score;
        draw_score(17, 0, s_score, COL_WHITE, COL_PANEL);
    }
}
