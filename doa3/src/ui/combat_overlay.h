#pragma once
void DrawCombatDebugOverlay();
/* Sparring Move Info / Frame Meter view controls (DOA5/6 style):
 * R3 (or F5) toggles Lock/Unlock of the Move Info pane; while unlocked,
 * Left/Right changes pages 1/3..3/3 of the selected side's pane.
 * 2.1.0.66: off for now (one page); CombatMoveHudHasPages() says which. */
bool CombatMoveHudHasPages();
void CombatMoveHudToggleLock();
bool CombatMoveHudUnlocked();
void CombatMoveHudStepPage(int delta);
void CombatMoveHudResetView();
/* Sparring > Show Move Info selector: 0 OFF, 1 LEFT (P1), 2 RIGHT (P2),
 * 3 BOTH. Each side has its own 3-page pane; pages 2/3 and 3/3 are blank
 * for now. Names: the 4 labels, in that order. */
int CombatMoveInfoView();
void CombatMoveInfoSetView(int view);
const char *const *CombatMoveInfoViewNames();
int CombatMoveInfoViewCount();   /* 3 while BOTH is off (2.1.0.66) */
/* 1.0.4: Debug > Cloth colliders. pick: -1 all, else one collider's index
 * in the current list. ClothColliderNames fills names with "Off", "All",
 * then one label per collider (static storage, valid until the next call)
 * and returns how many. */
int ClothColliderPick();
void ClothColliderSetPick(int pick);
int ClothColliderNames(const char **names, int max);
/* rollback.414: Debug > Hitboxes / Hurtboxes, the same way. attack: 1 hit,
 * 0 hurt. pick: -1 all, else side * slots + slot (hurt 16 slots a side,
 * hit 15). CombatVolumeNames fills "Off", "All", then P1 #0... P2 #n. */
int CombatVolumePick(int attack);
void CombatVolumeSetPick(int attack, int pick);
int CombatVolumeNames(int attack, const char **names, int max);
