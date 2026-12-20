/* 2.0.1.36: the menu's own sounds, taken from the game's files */
#ifndef DOA3_UI_SOUNDS_H
#define DOA3_UI_SOUNDS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The Survival coin pickup (loadfile.afs > fight_se.wva, sound 0x2D), at the
 * SFX volume: a notice that someone joined your room or made a public one.
 * Read and decoded once, on the first call; silent if the file is missing. */
void ui_sound_coin(void);

#ifdef __cplusplus
}
#endif

#endif
