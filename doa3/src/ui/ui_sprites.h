/* rollback.343: the menu's pictures, from the player's own loadfile.afs.
 *
 * DOA3's sprite XPRs (loadfile.afs entries) hold the game's menu icons and
 * controller pictures; the online menu draws some of them. They are read and
 * decoded at run time, so no copy of them is kept in this project. */
#pragma once

#include "imgui.h"

struct UiSprite {
    ImTextureID id;   /* 0: not available (draw without it) */
    int w, h;
};

/* Texture `tex` (counting textures only, not palettes) of loadfile.afs entry
 * `entry`, which must be w x h, else it is taken as missing (a different
 * loadfile.afs). The first call reads and decodes it; a failure is
 * remembered, so later calls are cheap. */
UiSprite ui_sprite(unsigned entry, int tex, int w, int h);

/* rollback.457: an A8 texture of `entry` with a black outline `radius` texels
 * wide (0..4) baked in, white letters, for the netplay name tags. */
UiSprite ui_sprite_outlined(unsigned entry, int tex, int w, int h, int radius);

/* Frees the textures (the D3D11 device is going away). */
void ui_sprites_release(void);
