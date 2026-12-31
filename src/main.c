#include <rp6502.h>
#include "xram.h"
#include <stdbool.h>
#include <stdlib.h>
#include "constants.h"
#include "input.h"
#include "runningman.h"
#include "stream.h"
#include "enemy.h"
#include "hud.h"
#include "menus.h"
#include "opl.h"
#include "sound.h"

// ---------------------------------------------------------------------------
// Graphics initialisation
// ---------------------------------------------------------------------------
static void init_graphics(void)
{
    // 320×240 canvas
    int rc;
    rc = xreg_vga_canvas(1);
    if (rc < 0) return;

    // Tilesets and palettes are already in XRAM (loaded from ROM at boot).

    // --- BG tile layer — plane 0 (furthest back) ---
    // OPTIONS: bit3=0 (8×8 tiles), bit[2:0]=2 (4-bit color) => 0x02
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, x_wrap,          true);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, y_wrap,          true);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, x_pos_px,        0);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, y_pos_px,        0);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, width_tiles,     RING_W);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, height_tiles,    RING_H);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, xram_data_ptr,    BG_TILEMAP_BASE);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, xram_palette_ptr, BG_PALETTE_BASE);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, xram_tile_ptr,    BG_TILES_BASE);

    rc = xreg_vga_mode2(0x02, BG_MODE2_CFG, 0, 0, 0);
    if (rc < 0) return;

    // --- FG tile layer — plane 1 (collision + visible terrain) ---
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, x_wrap,          true);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, y_wrap,          true);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, x_pos_px,        0);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, y_pos_px,        0);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, width_tiles,     RING_W);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, height_tiles,    RING_H);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, xram_data_ptr,    FG_TILEMAP_BASE);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, xram_palette_ptr, FG_PALETTE_BASE);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, xram_tile_ptr,    FG_TILES_BASE);

    rc = xreg_vga_mode2(0x02, FG_MODE2_CFG, 1, 0, 0);
    if (rc < 0) return;

    // --- Sprite layer — plane 2 (player + 7 enemies, contiguous config block) ---
    // Slot 0: player
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, x_pos_px,             0);
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, y_pos_px,             0);
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, xram_sprite_ptr,      PLAYER_SPRITE_BASE);
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, log_size,             4); // 16×16
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, has_opacity_metadata, false);

    // Slots 1-7: enemies — hidden off-screen initially, positions set by enemy_init
    {
        uint8_t i;
        for (i = 1; i < SHIELD_SLOT; i++) {
            unsigned cfg = ENEMY_CFG(i);
            xram0_struct_set(cfg, mode4_sprite_t, x_pos_px,             -32);
            xram0_struct_set(cfg, mode4_sprite_t, y_pos_px,             -32);
            xram0_struct_set(cfg, mode4_sprite_t, xram_sprite_ptr,      ENEMY_SPRITE_BASE);
            xram0_struct_set(cfg, mode4_sprite_t, log_size,             4); // 16×16
            xram0_struct_set(cfg, mode4_sprite_t, has_opacity_metadata, false);
        }
    }

    // Slot 8: shield overlay — 32×32 ring sprite, hidden until shield is drawn
    {
        unsigned cfg = ENEMY_CFG(SHIELD_SLOT);
        xram0_struct_set(cfg, mode4_sprite_t, x_pos_px,             -64);
        xram0_struct_set(cfg, mode4_sprite_t, y_pos_px,             -64);
        xram0_struct_set(cfg, mode4_sprite_t, xram_sprite_ptr,      SHIELD_SPRITE_BASE);
        xram0_struct_set(cfg, mode4_sprite_t, log_size,             5); // 32×32
        xram0_struct_set(cfg, mode4_sprite_t, has_opacity_metadata, false);
    }

    // Register all SPRITE_COUNT sprites with one xreg_vga_mode call.
    // LENGTH = SPRITE_COUNT covers slots 0..SPRITE_COUNT-1 from SPRITE_CFG.
    rc = xreg_vga_mode4(0, SPRITE_CFG, SPRITE_COUNT, 2, 0, 0);
    if (rc < 0) return;

    hud_init();
    OPL_Config(1, OPL_ADDR);
    opl_init();
    sound_init();
}

// ---------------------------------------------------------------------------
// Game state
// ---------------------------------------------------------------------------
typedef enum { STATE_TITLE, STATE_PLAYING, STATE_PAUSED, STATE_GAMEOVER } game_state_t;

static int16_t       s_cam_x     = 0;
static int16_t       s_cam_y     = 0;
static game_state_t  s_game_state  = STATE_TITLE;
// Delay before entering GAMEOVER on win so terminus fanfare can finish.
// 5 notes x 6 ticks = 30, +6 buffer = 36 frames (~0.6 s at 60 Hz).
#define WIN_FANFARE_TICKS 36u
static uint8_t       s_win_delay   = 0;

static int16_t clamp(int16_t v, int16_t max)
{
    return v < 0 ? 0 : v > max ? max : v;
}

static void track_player(void)
{
    s_cam_x = clamp(runningman_get_x() - SCREEN_HALF_WIDTH  + 8, WORLD_W_PX - SCREEN_WIDTH);
    s_cam_y = clamp(runningman_get_y() - SCREEN_HALF_HEIGHT + 8, WORLD_H_PX - SCREEN_HEIGHT);
}

// A new run: the maze from its start
static void reset_game(void)
{
    hud_reset_score();
    s_win_delay = 0;
    runningman_init();
    track_player();
    stream_init(s_cam_x, s_cam_y);
    enemy_init();
}

static void enter_title(void)
{
    s_game_state = STATE_TITLE;
    show_title();
    sound_init();
    opl_silence_all();
    music_init(DEMO_MUSIC_FILENAME);
}

static void enter_game(void)
{
    s_game_state = STATE_PLAYING;
    hide_title();
    show_hud();
    opl_silence_all();
    music_init(GAME_MUSIC_FILENAME);
    swallow_buttons();
}

static void enter_pause(void)
{
    s_game_state = STATE_PAUSED;
    sound_init();
    opl_silence_all();
    show_pause();
}

static void resume(void)
{
    s_game_state = STATE_PLAYING;
    hide_pause();
    swallow_buttons();
}

static void enter_game_over(bool won)
{
    s_game_state = STATE_GAMEOVER;
    opl_silence_all();
    hide_pause();
    show_results(won);
    swallow_buttons();
}

static void quit(void)
{
    sound_init();
    opl_silence_all();
    stream_close_files();
    exit(0);
}

// They're in front of the text, so there are none where a panel is
static void hide_sprites(void)
{
    for (uint8_t i = 0; i < SPRITE_COUNT; i++)
        xram0_struct_set(ENEMY_CFG(i), mode4_sprite_t, y_pos_px, -64);
}

static void draw_player(void)
{
    int16_t x = runningman_get_x() - s_cam_x;
    int16_t y = runningman_get_y() - s_cam_y;
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, x_pos_px, x);
    xram0_struct_set(SPRITE_CFG, mode4_sprite_t, y_pos_px, y);

    // Slot 8: shield ring — 32×32, centred -8px around the 16×16 player
    uint8_t charges = runningman_get_shield();
    unsigned cfg = ENEMY_CFG(SHIELD_SLOT);
    if (charges > 0u && runningman_shield_is_visible()) {
        unsigned frame = (charges >= 3u) ? 0u : (charges == 2u) ? 1u : 2u;
        xram0_struct_set(cfg, mode4_sprite_t, x_pos_px, x - 8);
        xram0_struct_set(cfg, mode4_sprite_t, y_pos_px, y - 8);
        xram0_struct_set(cfg, mode4_sprite_t, xram_sprite_ptr, (uint16_t)(SHIELD_SPRITE_BASE + frame * SHIELD_FRAME_SIZE));
    } else {
        xram0_struct_set(cfg, mode4_sprite_t, y_pos_px, -64);
    }
}

static void draw_frame(void)
{
    stream_commit();
    runningman_flush_tile_writes();
    stream_animate_shard();

    int16_t fg_x = -(int16_t)(s_cam_x % (RING_W * TILE_W));
    int16_t fg_y = -(int16_t)(s_cam_y % (RING_H * TILE_H));
    int16_t bg_x = -(int16_t)((s_cam_x / 2) % (RING_W * TILE_W));
    int16_t bg_y = -(int16_t)((s_cam_y / 2) % (RING_H * TILE_H));
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, x_pos_px, bg_x);
    xram0_struct_set(BG_MODE2_CFG, mode2_config_t, y_pos_px, bg_y);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, x_pos_px, fg_x);
    xram0_struct_set(FG_MODE2_CFG, mode2_config_t, y_pos_px, fg_y);

    if (s_game_state == STATE_PAUSED || s_game_state == STATE_GAMEOVER) {
        hide_sprites();
    } else {
        enemy_draw_all(s_cam_x, s_cam_y);
        draw_player();
    }
    if (s_game_state == STATE_PLAYING) update_hud();
}

static void play(void)
{
    if (pressed & (PRESS_PAUSE | PRESS_ESC)) {
        enter_pause();
        return;
    }
    runningman_update();
    enemy_update_all(runningman_get_x(), runningman_get_y(), s_cam_x);

    if (!runningman_is_alive()) {
        enter_game_over(false);
    } else if (runningman_is_game_won()) {
        // Delay transition so the terminus fanfare can finish.
        if (s_win_delay == 0u) {
            s_win_delay = WIN_FANFARE_TICKS;
        } else if (--s_win_delay == 0u) {
            enter_game_over(true);
        }
    }
}

static void answer(MenuAnswer a)
{
    switch (a) {
        case MENU_START:    enter_game(); break;
        case MENU_RESUME:   resume(); break;
        case MENU_TITLE:    note_best_score(); reset_game(); enter_title(); break;
        case MENU_QUIT:     quit(); break;
        case MENU_DONE:     reset_game(); enter_title(); break;
        case MENU_NOTHING:  break;
    }
}

int main(void)
{
    uint8_t vsync_last = 0;

    xregn(0, 0, 0, 1, KEYBOARD_INPUT);
    xregn(0, 0, 2, 1, GAMEPAD_INPUT);

    init_input_system();
    load_best_score();

    if (stream_open_files() < 0) return 1;
    reset_game();

    // Initialize graphics AFTER heavy stream_init XRAM writes to prevent VGA overload.
    init_graphics();
    enter_title();

    while (true) {
        // Spin-wait for vsync; prefetch maze data during idle scan time.
        while (RIA.vsync == vsync_last)
            stream_prefetch(s_cam_x, s_cam_y);
        vsync_last = RIA.vsync;

        // VBLANK: XRAM writes happen here, but for those of the menus.
        draw_frame();

        // Audio: music sequencer + SFX (OPL writes via addr1, VBLANK-safe)
        if (s_game_state != STATE_PAUSED) update_music();
        sound_update(s_game_state == STATE_PLAYING
            ? enemy_get_active_type_mask(s_cam_x) : 0u);

        handle_input();
        switch (s_game_state) {
            case STATE_TITLE:    answer(title_menu()); break;
            case STATE_PLAYING:  play(); break;
            case STATE_PAUSED:   answer(pause_menu()); break;
            case STATE_GAMEOVER: answer(results_menu()); break;
        }

        // Camera tracks player every frame.
        track_player();
    }
}
