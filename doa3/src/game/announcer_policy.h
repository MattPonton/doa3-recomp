#ifndef DOA3_ANNOUNCER_POLICY_H
#define DOA3_ANNOUNCER_POLICY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct Doa3AnnouncerState {
    bool survival_next_opponent;
    bool suppressed_valid;      /* rollback.400 */
    uint32_t suppressed_frame;  /* the frame whose 0x8002 was left out */
} Doa3AnnouncerState;

/* 3.1 Survival is mode 5. Suppress the intermediate opponent announcements,
 * while keeping the opening call and the player's final KO. The KO request
 * marks the transition; GET READY marks a fresh run, even on the same stage. */
/* rollback.400: the state lives outside the game's memory, so a rollback
 * does not take it back. Netplay resimulates frames: the frame whose 0x8002
 * was left out ran again with the flag already cleared, and the call played
 * on that game only (Matt and Gultigargar, co-op survival on rb396: the
 * host's announcer took a sound channel and a disc read the joiner's did
 * not, the next opponent's load came a frame later, and the two games put
 * different CPU members on point). `frame` is the game's frame number (the
 * same when a frame runs again): the frame that left the call out leaves it
 * out every time it runs. */
static inline bool doa3_announcer_suppress(Doa3AnnouncerState *state,
    uint16_t clip, uint8_t mode, uint8_t phase,
    uint8_t human0, uint8_t human1, uint16_t hp0, uint16_t hp1, uint32_t frame)
{
    if (mode != 5 || phase != 0 || clip == 0x8001) {
        state->survival_next_opponent = false;
        return false;
    }

    if (clip == 0x8003) {
        bool opponent_lost =
            (human0 == 1 && human1 == 0 && hp0 > 0 && hp1 == 0) ||
            (human1 == 1 && human0 == 0 && hp1 > 0 && hp0 == 0);
        state->survival_next_opponent = opponent_lost;
        return opponent_lost;
    }
    if (clip == 0x8002 && state->survival_next_opponent) {
        state->survival_next_opponent = false;
        state->suppressed_valid = true;
        state->suppressed_frame = frame;
        return true;
    }
    if (clip == 0x8002 && state->suppressed_valid && state->suppressed_frame == frame)
        return true;   /* rollback.400: the same frame again */
    return false;
}

#endif
