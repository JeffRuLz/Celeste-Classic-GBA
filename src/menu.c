#include "menu.h"

#include <gba_input.h>
#include <gba_sprites.h>
#include <gba_video.h>
#include <gba_systemcalls.h>

// The menu is one 64x64 sprite. The game uses sprite tiles 0-383 (sprite
// sheet and font), so the menu tiles go to rows 16-23, columns 0-7 of the
// sprite tile area (2D mapping, 32 tiles per row), which nothing else uses.
// While open, the menu takes OAM entry 0 and sprite palette 15; OAM entry 0
// is saved and restored, nothing else writes OAM while the game is paused.
#define MENU_TILE (16 * 32)
#define MENU_PAL 15
#define MENU_X (56 + 32)                  // PICO-8 screen starts at (56,16)
#define MENU_Y (16 + 45)
#define BOX_H 38
#define COL_BLACK 1                       // palette 15: 1 black, 6 light gray, 7 white

// PICO-8 3x5 font, chars 32..127; bit (y*3+x) set = pixel on
static const u16 font3x5[96] = {
	0x0000, 0x2092, 0x002d, 0x5f7d, 0x2f9f, 0x52a5, 0x7adb, 0x000a,
	0x224a, 0x2922, 0x55d5, 0x05d0, 0x1400, 0x01c0, 0x2000, 0x1494,
	0x7b6f, 0x7493, 0x73e7, 0x79a7, 0x49ed, 0x79cf, 0x7bc9, 0x4927,
	0x7bef, 0x49ef, 0x0410, 0x1410, 0x4454, 0x0e38, 0x1511, 0x21a7,
	0x636a, 0x5f78, 0x7ad8, 0x7278, 0x3b58, 0x72f8, 0x12f8, 0x7a78,
	0x5f68, 0x74b8, 0x34b8, 0x5ae8, 0x7248, 0x5bf8, 0x5b58, 0x3b70,
	0x1f78, 0x6750, 0x5778, 0x3870, 0x24b8, 0x6b68, 0x2f68, 0x7f68,
	0x5aa8, 0x79e8, 0x7338, 0x324b, 0x4491, 0x6926, 0x002a, 0x7000,
	0x0022, 0x5bef, 0x7aef, 0x624e, 0x7b6b, 0x72cf, 0x12cf, 0x7a4e,
	0x5bed, 0x7497, 0x3497, 0x5aed, 0x7249, 0x5b7f, 0x5b6b, 0x3b6e,
	0x13ef, 0x676a, 0x5aef, 0x39ce, 0x2497, 0x6b6d, 0x2f6d, 0x7f6d,
	0x5aad, 0x79ed, 0x72a7, 0x64d6, 0x2492, 0x3593, 0x03e0, 0x7b50
};

static u8 menu_px[64][64];                // 4-bit color per pixel, 0 transparent
static u32 menu_tiles[8][8 * 8];          // 8 rows of 8 tiles, 4bpp
static OBJATTR saved_oam0;
static int menu_sel = 0;

static void rect(int x0, int y0, int x1, int y1, int c){
	for(int y = y0; y <= y1; y++)
		for(int x = x0; x <= x1; x++)
			menu_px[y][x] = c;
}

static void text(const char *s, int x, int y, int c){
	for(; *s; s++, x += 4){
		u16 g = font3x5[(*s - 32) & 0x7f];
		for(int py = 0; py < 5; py++)
			for(int px = 0; px < 3; px++)
				if(g & (1 << (py * 3 + px)))
					menu_px[y + py][x + px] = c;
	}
}

static void menu_render(bool shake){
	rect(0, 0, 63, 63, 0);
	rect(0, 0, 63, BOX_H - 1, COL_BLACK);
	rect(1, 1, 62, 1, 7);
	rect(1, BOX_H - 2, 62, BOX_H - 2, 7);
	rect(1, 1, 1, BOX_H - 2, 7);
	rect(62, 1, 62, BOX_H - 2, 7);
	text("paused", 20, 5, 6);
	text("continue", 14, 14, 7);
	text(shake ? "shake: on" : "shake: off", 14, 21, 7);
	text("reset cart", 14, 28, 7);
	text(">", 8, 14 + 7 * menu_sel, 7);

	for(int ty = 0; ty < 8; ty++)
		for(int tx = 0; tx < 8; tx++)
			for(int y = 0; y < 8; y++){
				u32 w = 0;
				for(int x = 0; x < 8; x++)
					w |= (u32)menu_px[ty * 8 + y][tx * 8 + x] << (x * 4);
				menu_tiles[ty][tx * 8 + y] = w;
			}
}

void menu_present(){
	for(int r = 0; r < 8; r++)
		CpuFastSet(menu_tiles[r], (u8*)SPRITE_GFX + (MENU_TILE + r * 32) * 32, 8 * 8);
	OBJATTR *o = (OBJATTR*)OAM;
	o->attr0 = OBJ_Y(MENU_Y) | ATTR0_COLOR_16 | ATTR0_SQUARE;
	o->attr1 = OBJ_X(MENU_X) | ATTR1_SIZE_64;
	o->attr2 = OBJ_CHAR(MENU_TILE) | OBJ_PRIORITY(0) | ATTR2_PALETTE(MENU_PAL);
}

void menu_open(bool shake){
	menu_sel = 0;
	SPRITE_PALETTE[MENU_PAL * 16 + COL_BLACK] = RGB8(0x00, 0x00, 0x00);
	SPRITE_PALETTE[MENU_PAL * 16 + 6] = RGB8(0xC2, 0xC3, 0xC7);
	SPRITE_PALETTE[MENU_PAL * 16 + 7] = RGB8(0xFF, 0xF1, 0xE8);
	saved_oam0 = *(OBJATTR*)OAM;
	menu_render(shake);
}

void menu_close(){
	VBlankIntrWait(); // restore during vblank, so no frame shows half of it
	*(OBJATTR*)OAM = saved_oam0;
}

enum MenuAction menu_update(u16 kdown, bool shake){
	if(kdown & KEY_SELECT)
		return MENU_CONTINUE;
	if(kdown & KEY_UP)
		menu_sel = (menu_sel + 2) % 3;
	if(kdown & KEY_DOWN)
		menu_sel = (menu_sel + 1) % 3;
	enum MenuAction a = MENU_NONE;
	if(kdown & (KEY_A | KEY_B))
		a = menu_sel == 0 ? MENU_CONTINUE : menu_sel == 1 ? MENU_TOGGLE_SHAKE : MENU_RESET;
	menu_render(a == MENU_TOGGLE_SHAKE ? !shake : shake);
	return a;
}
