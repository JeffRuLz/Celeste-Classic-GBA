#ifndef MENU_H
#define MENU_H

#include <gba_types.h>

// PICO-8 style pause menu: "continue", screen shake toggle, "reset cart"
enum MenuAction { MENU_NONE, MENU_CONTINUE, MENU_TOGGLE_SHAKE, MENU_RESET };

void menu_open(bool shake);
// handles one frame of input; the menu stays open for MENU_NONE and MENU_TOGGLE_SHAKE
enum MenuAction menu_update(u16 kdown, bool shake);
// copies the menu into sprite VRAM/OAM; call right after VBlankIntrWait while open
void menu_present();
void menu_close();

#endif
