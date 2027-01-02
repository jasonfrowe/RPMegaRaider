#include <rp6502.h>
#include "xram.h"
#include <fcntl.h>
#include <unistd.h>
#include "constants.h"
#include "hud.h"
#include "input.h"
#include "logo_palette.h"
#include "menus.h"
#include "runningman.h"
#include "sound.h"

// ---------------------------------------------------------------------------
// The best score, which stays on the drive
// ---------------------------------------------------------------------------
#define BEST_FILE "MEGARAID.DAT"

static int32_t best_score = 0;

void load_best_score(void)
{
    int fd = open(BEST_FILE, O_RDONLY);
    if (fd < 0) return;
    int32_t score;
    if (read(fd, &score, sizeof(score)) == sizeof(score) && score >= 0 && score <= 999999) best_score = score;
    close(fd);
}

static void save_best_score(void)
{
    int fd = open(BEST_FILE, O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return;
    write(fd, &best_score, sizeof(best_score));
    close(fd);
}

// ---------------------------------------------------------------------------
// Lists to choose from
// ---------------------------------------------------------------------------
typedef struct {
    uint8_t x, y, w, count; // a line every two rows
    const char *const *lines;
} Menu;

static uint8_t chosen;
static uint8_t blink;

static void draw_line(const Menu *m, uint8_t i)
{
    uint8_t y = m->y + i * 2;
    uint8_t back = i == chosen ? COL_CHOSEN : COL_PANEL;
    text_fill(m->x, y, m->w, 1, back);
    draw_text(m->x + 3, y, m->lines[i], i == chosen ? COL_WHITE : COL_GREY, back);
}

static void draw_menu(const Menu *m)
{
    chosen = 0;
    blink = 0;
    for (uint8_t i = 0; i < m->count; i++) draw_line(m, i);
}

static void choose(const Menu *m, uint8_t i)
{
    uint8_t before = chosen;
    chosen = i;
    blink = 0;
    draw_line(m, before);
    draw_line(m, chosen);
    sound_play_menu_move();
}

// True when the chosen line is wanted
static bool run_menu(const Menu *m)
{
    if (pressed & PRESS_UP) choose(m, chosen ? chosen - 1 : m->count - 1);
    if (pressed & PRESS_DOWN) choose(m, chosen + 1 < m->count ? chosen + 1 : 0);
    if (!(blink & 15)) draw_text(m->x + 1, m->y + chosen * 2, blink & 16 ? " " : GLYPH_ARROW_R, COL_YELLOW, COL_CHOSEN);
    blink++;
    if (!(pressed & (PRESS_FIRE | PRESS_PAUSE))) return false;
    sound_play_menu_choose();
    return true;
}

// ---------------------------------------------------------------------------
// The title, over the start of the maze
// ---------------------------------------------------------------------------
static const char *const title_lines[] = {"START", "CONTROLS", "QUIT"};
enum { TITLE_START, TITLE_CONTROLS, TITLE_QUIT };
// QUIT is there only if a launcher started us: without one, exit() stops a MiSTer, a Pocket, RetroArch or a web page for good
static Menu title = {1, 19, 18, 3, title_lines};

#define SIDE_X 20
#define SIDE_Y 17
#define SIDE_W 19
#define SIDE_H 12

static void show_logo(void)
{
    RIA.addr0 = LOGO_PALETTE;
    RIA.step0 = 1;
    for (uint8_t i = 0; i < 16; i++) {
        RIA.rw0 = logo_palette[i] & 0xFF;
        RIA.rw0 = logo_palette[i] >> 8;
    }
    xram0_struct_set(LOGO_CFG, mode3_config_t, x_wrap, false);
    xram0_struct_set(LOGO_CFG, mode3_config_t, y_wrap, false);
    xram0_struct_set(LOGO_CFG, mode3_config_t, x_pos_px, (SCREEN_WIDTH - LOGO_W) / 2);
    xram0_struct_set(LOGO_CFG, mode3_config_t, y_pos_px, LOGO_Y);
    xram0_struct_set(LOGO_CFG, mode3_config_t, width_px, LOGO_W);
    xram0_struct_set(LOGO_CFG, mode3_config_t, height_px, LOGO_H);
    xram0_struct_set(LOGO_CFG, mode3_config_t, xram_data_ptr, LOGO_DATA);
    xram0_struct_set(LOGO_CFG, mode3_config_t, xram_palette_ptr, LOGO_PALETTE);
    // Plane 2, where the text is: only on these lines
    xregn(1, 0, 1, 6, 3, 2, LOGO_CFG, 2, LOGO_Y, LOGO_Y + LOGO_H);
}

static void draw_mission(void)
{
    static const char *const lines[] = {
        "CHARGE PACK  1000", "SHARD       10000", "TERMINUS    50000", "EXIT        23000", "DRONE HIT    -250",
    };
    draw_panel(SIDE_X, SIDE_Y, SIDE_W, SIDE_H, "YOUR MISSION", COL_YELLOW);
    for (uint8_t i = 0; i < 5; i++) draw_text(SIDE_X + 1, SIDE_Y + 2 + i, lines[i], i < 4 ? COL_WHITE : COL_RED, COL_PANEL);
    draw_text(SIDE_X + 1, SIDE_Y + 8, "A CHARGE PACK IS", COL_CYAN, COL_PANEL);
    draw_text(SIDE_X + 1, SIDE_Y + 9, "ONE MORE HIT FOR", COL_CYAN, COL_PANEL);
    draw_text(SIDE_X + 1, SIDE_Y + 10, "YOUR SHIELD.", COL_CYAN, COL_PANEL);
}

static void draw_controls(void)
{
    static const char *const what[] = {"RUN", "CLIMB", "JUMP", "PAUSE"};
    static const char *const how[] = {"STICK/ARROWS", "     UP/DOWN", "     A/SPACE", " START/ENTER"};
    draw_panel(SIDE_X, SIDE_Y, SIDE_W, SIDE_H, "CONTROLS", COL_YELLOW);
    for (uint8_t i = 0; i < 4; i++) {
        draw_text(SIDE_X + 6, SIDE_Y + 2 + i * 2, how[i], COL_WHITE, COL_PANEL);
        draw_text(SIDE_X + 1, SIDE_Y + 2 + i * 2, what[i], COL_CYAN, COL_PANEL);
    }
}

void show_title(void)
{
    title.count = ria_attr_get(RIA_ATTR_LAUNCHER) > 0 ? 3 : TITLE_QUIT;
    clear_text_screen();
    show_logo();
    draw_panel(1, 17, 18, 12, "ESCAPE THE VAULT", COL_YELLOW);
    draw_text(2, 26, "BEST SCORE", COL_DIM, COL_PANEL);
    draw_score(12, 27, best_score, COL_GREEN, COL_PANEL);
    draw_mission();
    draw_menu(&title);
}

MenuAnswer title_menu(void)
{
    uint8_t before = chosen;
    if ((pressed & (PRESS_ESC | PRESS_BACK)) && title.count > TITLE_QUIT && chosen != TITLE_QUIT) choose(&title, TITLE_QUIT);
    bool wanted = run_menu(&title);
    if (chosen != before) {
        if (chosen == TITLE_CONTROLS) draw_controls();
        else if (before == TITLE_CONTROLS) draw_mission();
    }
    if (!wanted || chosen == TITLE_CONTROLS) return MENU_NOTHING;
    return chosen == TITLE_START ? MENU_START : MENU_QUIT;
}

void hide_title(void)
{
    clear_text_screen();
    xregn(1, 0, 1, 6, 1, 2, TEXT_MODE1_CFG, 2, 0, SCREEN_HEIGHT);
}

// ---------------------------------------------------------------------------
// Pause
// ---------------------------------------------------------------------------
static const char *const pause_lines[] = {"RESUME", "TITLE SCREEN"};
static const Menu pause = {12, 14, 16, 2, pause_lines};

void show_pause(void)
{
    draw_panel(12, 11, 16, 8, "PAUSED", COL_YELLOW);
    draw_menu(&pause);
}

MenuAnswer pause_menu(void)
{
    static const MenuAnswer answers[] = {MENU_RESUME, MENU_TITLE};
    // Start goes on, whatever is chosen. (Enter is Start too, but here it chooses)
    if ((pressed & (PRESS_ESC | PRESS_BACK | PRESS_PAUSE)) && !(pressed & PRESS_FIRE)) return MENU_RESUME;
    return run_menu(&pause) ? answers[chosen] : MENU_NOTHING;
}

void hide_pause(void)
{
    text_fill(12, 11, 16, 8, COL_NONE);
}

// ---------------------------------------------------------------------------
// The end
// ---------------------------------------------------------------------------
#define RESULTS_X 9
#define RESULTS_Y 8

static uint16_t results_timer;

bool note_best_score(void)
{
    if (hud_get_score() <= best_score) return false;
    best_score = hud_get_score();
    save_best_score();
    return true;
}

void show_results(bool won)
{
    int32_t score = hud_get_score();
    uint8_t shards = runningman_get_shards();
    bool terminus = runningman_has_terminus();

    update_hud();
    draw_panel(RESULTS_X, RESULTS_Y, 22, 13, won ? "YOU ESCAPED!" : "GAME OVER", won ? COL_GREEN : COL_RED);
    draw_text(RESULTS_X + 2, RESULTS_Y + 2, "SCORE", COL_GREY, COL_PANEL);
    draw_score(RESULTS_X + 14, RESULTS_Y + 2, score, COL_WHITE, COL_PANEL);
    draw_text(RESULTS_X + 2, RESULTS_Y + 4, "SHARDS", COL_GREY, COL_PANEL);
    draw_pips(RESULTS_X + 15, RESULTS_Y + 4, GLYPH_DIAMOND, shards, SHARDS_IN_MAZE, COL_GREEN);
    draw_text(RESULTS_X + 2, RESULTS_Y + 6, "TERMINUS", COL_GREY, COL_PANEL);
    draw_text(RESULTS_X + 17, RESULTS_Y + 6, terminus ? "YES" : " NO", terminus ? COL_GREEN : COL_DIM, COL_PANEL);
    if (note_best_score()) {
        draw_text(RESULTS_X + 3, RESULTS_Y + 8, "NEW BEST SCORE!!", COL_YELLOW, COL_PANEL);
    } else {
        draw_text(RESULTS_X + 2, RESULTS_Y + 8, "BEST", COL_GREY, COL_PANEL);
        draw_score(RESULTS_X + 14, RESULTS_Y + 8, best_score, COL_YELLOW, COL_PANEL);
    }
    draw_text(RESULTS_X + 6, RESULTS_Y + 11, "PRESS JUMP", COL_WHITE, COL_PANEL);
    results_timer = 0;
}

MenuAnswer results_menu(void)
{
    // Back to the title by itself after 30 seconds
    if (++results_timer > 1800 || (pressed & (PRESS_FIRE | PRESS_PAUSE | PRESS_ESC))) return MENU_DONE;
    return MENU_NOTHING;
}
