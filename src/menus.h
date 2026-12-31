#ifndef MENUS_H
#define MENUS_H

#include <stdbool.h>
#include <stdint.h>

// What a menu answers
typedef enum {
    MENU_NOTHING,
    MENU_START,
    MENU_RESUME,
    MENU_TITLE,
    MENU_QUIT,
    MENU_DONE
} MenuAnswer;

void load_best_score(void);
bool note_best_score(void); // true if the run's is a new best

// Each has one function that draws it, and one for every frame that it's there.
void show_title(void);
MenuAnswer title_menu(void);
void hide_title(void);

void show_pause(void);
MenuAnswer pause_menu(void);
void hide_pause(void);

void show_results(bool won);
MenuAnswer results_menu(void);

#endif // MENUS_H
