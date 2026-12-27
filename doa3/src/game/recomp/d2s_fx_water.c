/* DOA2 Ultimate's water / splash module (DOA2.xbe 0x27C400-0x2801E0) runs
 * on DOA3's own copy of it (0xE4BB0-0xE8290: the same code, its pools at
 * 0x9BB490-0x9BF5F0, the splash art of the common objects 0x599078 /
 * 0x59907C). This is a thin adapter: the calls in the order DOA3's Beach
 * (0xEA640 / 0xEA7B0, DOA3's Island) makes them, and the stage's callbacks
 * in DOA3's slots:
 *   0x9BF5AC  water height (x, z) -> ST0   DOA2U 0xE650A4 (DOA3 default
 *             0xE7AD0: 1.0; Beach 0xF5B90)
 *   0x9BF5F0  low-cell test (x, z) -> EAX  DOA2U 0xE650F0 (default
 *             0x36C00: 1; Beach 0xEFBE0: floor 6 and ground <= 0.5)
 *   0x9BB900  floor test -> EAX            DOA2U 0xE613F0 (default 0x36C00)
 * Each is set after the module's own setup (0xE61E0 sets the defaults by
 * DOA3's stage id). A callback is a guest address: a host port of one needs
 * an entry the indirect calls resolve (recomp_lookup_manual). DOA3's draws
 * 0xE5740 / 0xE66D0 switch on DOA3's stage id; an imported stage gets
 * their default case (the crowns at the full fade, the droplets drawn as
 * they are). See d2s_fx.h. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "d2s_fx.h"

#define W_HEIGHT_CB D2S_VA(0x9BF5ACu)
#define W_LOW_CB    D2S_VA(0x9BF5F0u)
#define W_FLOOR_CB  D2S_VA(0x9BB900u)
#define W_RINGS     D2S_VA(0x9BB908u)   /* 12 x {float h[60], tail, head}: DOA2U 0x27D840's bone heights */
#define W_BONE_IDS  D2S_VA(0x299D84u)   /* 6 bone ids (bytes) */
#define W_BONES     D2S_VA(0x596AE4u)   /* fighter 0's bone positions' y, 0x20 a bone; fighter 1 + 0x1E0 */
#define W_FROZEN    D2S_VA(0x596AA5u)   /* the frame is held: nothing moves */

static int s_water_owner = -1;
int d2s_fx_water_mine(int stage) { return stage >= 0 && s_water_owner == stage && d2s_current() == stage; }
void d2s_fx_water_disown(void) { s_water_owner = -1; }

/* Beach's setup (0xEA640): 0xE7980(0), 0xE7980(1), 0xE4BB0, 0xE5380,
 * 0xE61E0, the callbacks, 0xE7020. A callback of 0 keeps the default. */
void d2s_fx_water_init(uint32_t height_va, uint32_t low_va, uint32_t floor_va)
{
    eax = 0; PUSH32(esp, 0); sub_000E7980();
    eax = 1; PUSH32(esp, 0); sub_000E7980();
    PUSH32(esp, 0); sub_000E4BB0();
    PUSH32(esp, 0); sub_000E5380();
    PUSH32(esp, 0); sub_000E61E0();
    MEM32(W_LOW_CB) = low_va ? low_va : 0x00036C00u;   /* 0xE61E0 does not reset W_LOW_CB */
    if (height_va) MEM32(W_HEIGHT_CB) = height_va;
    if (floor_va) MEM32(W_FLOOR_CB) = floor_va;
    PUSH32(esp, 0); sub_000E7020();
    s_water_owner = d2s_current();
}

/* Beach's round reset (0xEA7B0 on its reset flag +0x97) */
void d2s_fx_water_reset(void)
{
    uint32_t i, p;
    MEM32(D2S_VA(0x9BB8F8)) = 0xFFFFFFFFu;
    for (i = 0; i < 0x18; i++) MEM16(D2S_VA(0x9BB60Au) + i * 0x1Cu) = 0;
    for (p = D2S_VA(0x9BC4B0u); p > D2S_VA(0x9BC4ABu); p -= 4u) { MEM32(p + 8u) = 0; MEM32(p) = 0; }
    MEM32(D2S_VA(0x9BB5F0)) = 0xFFFFFFFFu;
    for (i = 0; i < 8; i++) { MEM16(D2S_VA(0x9BB4A4u) + i * 0x28u) = 0; MEM32(D2S_VA(0x9BB4B4u) + i * 0x28u) = 0x3F800000u; }
    PUSH32(esp, 0); sub_000E62F0();
    MEM32(D2S_VA(0x9BF5A8)) = 0xFFFFFFFFu;
    for (i = 0; i < 0x18; i++) { MEM8(D2S_VA(0x9BF0F0u) + i * 0x30u + 6u) = 0; MEM32(D2S_VA(0x9BF0F0u) + i * 0x30u) = 0; }
}

/* a live frame, Beach's (0xEA7B0): the bone heights' rings (DOA2U's
 * 0x27D840(0) / (1), inlined there), then 0xE4ED0, 0xE56B0, 0xE6510,
 * 0xE7290, 0xE51C0, 0xE6BF0 (= DOA2U 0x27EA00) */
void d2s_fx_water_update(void)
{
    unsigned k;
    if (MEM8(W_FROZEN)) return;
    for (k = 0; k < 12; k++) {
        uint32_t r = W_RINGS + k * 0xF8u, head = MEM32(r + 0xF4u), tail;
        if (head >= 0x3Cu) head = 0;
        MEM32(r + head * 4u) = MEM32(W_BONES + (k / 6u) * 0x1E0u + (uint32_t)MEM8(W_BONE_IDS + k % 6u) * 0x20u);
        if (0x3Bu < ++head) head = 0;
        MEM32(r + 0xF4u) = head;
        tail = MEM32(r + 0xF0u);
        if (tail >= 0x3Cu) tail = 0;
        if (tail == head) tail++;
        if (0x3Bu < tail) tail = 0;
        MEM32(r + 0xF0u) = tail;
    }
    PUSH32(esp, 0); sub_000E4ED0();
    PUSH32(esp, 0); sub_000E56B0();
    PUSH32(esp, 0); sub_000E6510();
    PUSH32(esp, 0); sub_000E7290();
    PUSH32(esp, 0); sub_000E51C0();
    PUSH32(esp, 0); sub_000E6BF0();
}

/* the crowns and droplets (Lost World 0x118FC0's pair) */
void d2s_fx_water_draw(void)
{
    PUSH32(esp, 0); sub_000E5740();
    PUSH32(esp, 0); sub_000E66D0();
}
