/* rollback.234: the Press Start shortcut of a netplay room (menu_shortcut.c) */
#pragma once
#include <stdint.h>

typedef struct { int port; uint32_t held[4], pressed[4]; } menu_press;   /* rollback.236: every controller */

void menu_shortcut_frame(void);                            /* each presented frame */
int  menu_shortcut_page0(uint32_t obj, menu_press *out);  /* before the main menu's page runs */
int  menu_shortcut_page2(uint32_t obj, menu_press *out);  /* before the Singles/Tag page runs */
void menu_shortcut_end(const menu_press *p);              /* after it ran */
