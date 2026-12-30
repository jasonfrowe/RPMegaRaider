/* RP6502 XRAM structures */

#ifndef XRAM_H
#define XRAM_H

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* From the docs: https://picocomputer.github.io/vga.html */
/* The addresses are in constants.h. */

#define xreg_vga_canvas(...) xreg(1, 0, 0, __VA_ARGS__)

/* VGA Mode 1: Character */

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_chars;
    int16_t height_chars;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_font_ptr;
} mode1_config_t;

/* VGA Mode 3: Bitmap */

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_px;
    int16_t height_px;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
} mode3_config_t;

/* VGA Mode 2: Tile */

#define xreg_vga_mode2(...) xreg(1, 0, 1, 2, __VA_ARGS__)

typedef struct
{
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_tiles;
    int16_t height_tiles;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_tile_ptr;
} mode2_config_t;

/* VGA Mode 4: Sprite */

#define xreg_vga_mode4(...) xreg(1, 0, 1, 4, __VA_ARGS__)

typedef struct
{
    int16_t x_pos_px;
    int16_t y_pos_px;
    uint16_t xram_sprite_ptr;
    uint8_t log_size;
    bool has_opacity_metadata;
} mode4_sprite_t;

/* Sets one member of a structure in XRAM, through portal 0. The SDK had this
 * until v0.34; it leaves RIA.step0 at 1 when the member is over one byte. */
#define xram0_struct_set(addr, type, member, val)                    \
    do                                                               \
    {                                                                \
        RIA.addr0 = (unsigned)offsetof(type, member) + (unsigned)(addr); \
        switch (sizeof(((type *)0)->member))                         \
        {                                                            \
        case 1:                                                      \
            RIA.rw0 = (val);                                         \
            break;                                                   \
        case 2:                                                      \
            RIA.step0 = 1;                                           \
            RIA.rw0 = (val) & 0xff;                                  \
            RIA.rw0 = ((val) >> 8) & 0xff;                           \
            break;                                                   \
        }                                                            \
    } while (0)

#endif
