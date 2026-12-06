#pragma once
void DrawCombatDebugMenu();
void DrawMoveInfoToggle();
void DrawCombatDebugOverlay();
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
