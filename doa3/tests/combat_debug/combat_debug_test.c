#include "combat_debug.h"
#include "recomp/recomp_types.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
ptrdiff_t g_xbox_mem_offset = 0x20000000;
static int online;
int netplay_active(void) { return online; }
static void position(unsigned address, float x, float y, float z)
{ MEMF(address)=x; MEMF(address+4)=y; MEMF(address+8)=z; }

int main(void)
{
    CombatExchange e;
    /* Helena/Ayane live capture: jab reaction starts at attack frame 13.
     * Ayane is neutral at frame 24; Helena is neutral after frame 26. */
    for (unsigned kind=COMBAT_CONTACT_HIT; kind<=COMBAT_CONTACT_BLOCK; ++kind) {
        unsigned reaction=kind==COMBAT_CONTACT_BLOCK ? 0x4000 : 0x401E;
        unsigned category=kind==COMBAT_CONTACT_BLOCK ? 7 : 9;
        combat_debug_exchange_start(&e,0x8A,reaction,kind);
        for (unsigned tick=0; tick<=14; ++tick)
            combat_debug_exchange_update(&e,tick<14 ? 0x8A : 0,tick<14 ? 3 : 0,
                tick<11 ? reaction : 0,tick<11 ? category : 0,0);
        CHECK(e.status==COMBAT_EXCHANGE_COMPLETE && e.advantage==-3);
        CHECK(e.attacker_ready==14 && e.defender_ready==11);
    }
    /* Completed logic-step trace, kick 008D: 26 ticks to attacker neutral,
     * 33 on hit / 18 on block. External polling can mix phases of a tick. */
    for (unsigned kind=COMBAT_CONTACT_HIT; kind<=COMBAT_CONTACT_BLOCK; ++kind) {
        unsigned end=kind==COMBAT_CONTACT_BLOCK ? 18 : 33;
        unsigned reaction=kind==COMBAT_CONTACT_BLOCK ? 0x4004 : 0x4081;
        combat_debug_exchange_start(&e,0x8D,reaction,kind);
        for (unsigned tick=0; tick<=33; ++tick)
            combat_debug_exchange_update(&e,tick<26 ? 0x8D : 0,tick<26 ? 3 : 0,
                tick<end ? reaction : 0,tick<end ? (kind==COMBAT_CONTACT_BLOCK ? 7 : 8) : 0,0);
        CHECK(e.status==COMBAT_EXCHANGE_COMPLETE && e.advantage==(kind==COMBAT_CONTACT_BLOCK ? -8 : 7));
    }
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_BLOCK);
    combat_debug_exchange_update(&e,0,0,0,0,0);
    CHECK(e.status==COMBAT_EXCHANGE_COMPLETE && e.advantage==0);
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_HIT);
    combat_debug_exchange_update(&e,43,3,100,9,0); /* attack string */
    CHECK(e.status==COMBAT_EXCHANGE_UNSUPPORTED);
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_HIT);
    combat_debug_exchange_update(&e,42,3,101,9,0); /* fall/another reaction */
    CHECK(e.status==COMBAT_EXCHANGE_UNSUPPORTED);
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_BLOCK);
    combat_debug_exchange_update(&e,42,3,100,7,1); /* early guard cancel */
    CHECK(e.status==COMBAT_EXCHANGE_UNSUPPORTED);
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_HIT);
    combat_debug_exchange_update(&e,42,3,100,12,0); /* wake-up */
    CHECK(e.status==COMBAT_EXCHANGE_UNSUPPORTED);
    combat_debug_exchange_start(&e,42,100,COMBAT_CONTACT_HIT);
    for (unsigned tick=0; tick<=300; ++tick)
        combat_debug_exchange_update(&e,42,3,100,8,0);
    CHECK(e.status==COMBAT_EXCHANGE_UNSUPPORTED);

    CombatFighter f={0};
    for (unsigned i=1; i<=20; ++i)
        combat_debug_timing_update(&f, 42, i, 2,
            i<10 ? COMBAT_STARTUP : i<=12 ? COMBAT_ACTIVE : COMBAT_RECOVERY);
    CHECK(f.current.first_active==10 && f.current.active_frames==3);
    CHECK(f.current.last_active==12 && !f.current.partial);
    CHECK(f.current.recovery_frames==8 && f.current.active_windows==1);
    CHECK(f.current.timeline[8]==COMBAT_STARTUP);
    CHECK(f.current.timeline[9]==COMBAT_ACTIVE && f.current.timeline[12]==COMBAT_RECOVERY);
    combat_debug_timing_update(&f,42,20,2,COMBAT_RECOVERY); /* duplicate render/pause */
    CHECK(f.current.active_frames==3);
    CHECK(f.current.recovery_frames==8);
    combat_debug_timing_update(&f,0,1,0,0);
    CHECK(!f.current.valid && f.previous.ended && !f.previous.interrupted);
    CHECK(f.previous.frame-f.previous.last_active==8);
    combat_debug_timing_update(&f,42,1,2,0);
    combat_debug_timing_update(&f,42,2,2,1);
    combat_debug_timing_update(&f,43,1,3,0);
    CHECK(f.previous.interrupted && f.previous.frame==2);
    combat_debug_timing_update(&f,43,4,3,1);
    CHECK(f.current.partial); /* missed frames cannot become full frame data */
    CHECK(f.current.timeline[1]==COMBAT_UNKNOWN && f.current.timeline[2]==COMBAT_UNKNOWN);
    combat_debug_timing_update(&f,43,1,3,0); /* restart same move */
    CHECK(!f.current.partial && f.current.active_frames==0);
    combat_debug_timing_update(&f,43,2,3,1);
    combat_debug_timing_update(&f,43,3,3,0);
    combat_debug_timing_update(&f,43,4,3,1);
    CHECK(f.current.active_frames==2 && f.current.last_active==4);
    CHECK(f.current.active_windows==2 && f.current.recovery_frames==0);
    CHECK(f.current.timeline[2]==COMBAT_STARTUP); /* a gap is not recovery */
    combat_debug_timing_update(&f,43,COMBAT_TIMELINE_FRAMES+10,3,COMBAT_RECOVERY);
    CHECK(f.current.partial && f.current.recovery_frames==1); /* bounded timeline */

    /* Live Helena capture: 008A has 11 inactive frames, active on 12-13,
     * then 13 recovery frames (14-26), before neutral resets the counter. */
    memset(&f,0,sizeof(f));
    for (unsigned i=1; i<=26; ++i)
        combat_debug_timing_update(&f,0x8A,i,3,
            i<12 ? COMBAT_STARTUP : i<14 ? COMBAT_ACTIVE : COMBAT_RECOVERY);
    combat_debug_timing_update(&f,0,1,0,COMBAT_STARTUP);
    CHECK(f.previous.first_active==12 && f.previous.active_frames==2);
    CHECK(f.previous.recovery_frames==13 && !f.previous.interrupted && !f.previous.partial);

    const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    float a[3]={0,0,.5f}, b[3]={.5f,.5f,.5f}, p[4];
    CHECK(combat_debug_project_line(identity,a,b,p));
    CHECK(p[0]==0 && p[2]==.5f && p[3]==.5f);
    a[0]=-2; b[0]=2;
    CHECK(combat_debug_project_line(identity,a,b,p));
    CHECK(fabsf(p[0]+1)<.0001f && fabsf(p[2]-1)<.0001f);
    a[0]=b[0]=0; a[2]=-1; b[2]=1;
    CHECK(combat_debug_project_line(identity,a,b,p));
    a[2]=b[2]=-1;
    CHECK(!combat_debug_project_line(identity,a,b,p));
    a[2]=NAN;
    CHECK(!combat_debug_project_line(identity,a,b,p));

    CHECK(VirtualAlloc((void *)g_xbox_mem_offset,0x1000000,
        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE)==(void *)g_xbox_mem_offset);
    for (unsigned i=0;i<16;++i) {
        MEM8(0x30E404+i)=(uint8_t)i;
        MEM8(0x30E41C+i)=(uint8_t)i;
        MEMF(0x598C30+i*4)=identity[i];
    }
    MEM8(0x59CF59)=7; MEM8(0x59CFC1)=13;
    /* A mirrored P2 uses entry 4 for collision position 3. */
    MEM16(0x5A261A)=1;
    MEM8(0x30E41C+3)=4; MEM8(0x30E41C+4)=3;
    MEM8(0x59CF58+0x68+0x39)=1;
    MEM8(0x5A2638+(15+4)*2)=1;
    position(0x593040+(15+3)*16,1,2,3);
    MEMF(0x5A2728+(15+3)*4)=.15f;
    MEM8(0x5A2818+2)=1;
    position(0x598C80+16,4,5,6); MEMF(0x5969A0+4)=.2f;
    MEM8(0x5A2818+(16+4)*2)=3;
    position(0x596590+(16+3)*32,7,8,9);
    position(0x596590+(16+3)*32+16,10,11,12);
    MEMF(0x59CE78+(16+3)*4)=.25f;
    CombatSnapshot snapshot;
    CHECK(!combat_debug_snapshot(&snapshot));
    combat_debug_set_flags(7);
    combat_debug_capture();
    CHECK(combat_debug_snapshot(&snapshot) && snapshot.count==3);
    CHECK(!snapshot.volumes[0].attack && snapshot.volumes[0].a[0]==4);
    CHECK(snapshot.volumes[1].cylinder && snapshot.volumes[1].b[2]==12);
    CHECK(snapshot.volumes[2].attack && snapshot.volumes[2].side==1);
    CHECK(snapshot.volumes[2].a[0]==1 && snapshot.volumes[2].radius==.15f);
    MEM8(0x596A37)=1; MEM8(0x5A27A0)=1;
    Sleep(275); /* The old wall-clock expiration hid paused boxes. */
    CHECK(combat_debug_snapshot(&snapshot) && snapshot.count==3);
    unsigned frozen_active=snapshot.fighter[1].current.active_frames;
    for (unsigned repeat=0;repeat<20;++repeat) CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.fighter[1].current.active_frames==frozen_active);
    MEM8(0xC59865)++; CHECK(!combat_debug_snapshot(&snapshot)); /* Different stage. */
    MEM8(0xC59865)--;
    MEM8(0x5A2858)++; CHECK(!combat_debug_snapshot(&snapshot)); /* Different mode. */
    MEM8(0x5A2858)--;
    MEM8(0x59CF59)++; CHECK(!combat_debug_snapshot(&snapshot)); /* Different fighter. */
    MEM8(0x59CF59)--;
    MEM8(0x596A37)=4; CHECK(!combat_debug_snapshot(&snapshot)); /* Loading/transition. */
    MEM8(0x596A37)=1; MEM8(0x5A27A0)=0;
    CHECK(!combat_debug_snapshot(&snapshot)); /* Unpaused stale boxes still expire. */
    MEM8(0x5A27A0)=1;
    combat_debug_set_flags(0); combat_debug_set_flags(COMBAT_HURTBOXES);
    CHECK(combat_debug_snapshot(&snapshot) && snapshot.count==3); /* Enable while paused. */
    CHECK(snapshot.fighter[1].current.active_frames==0); /* No synthetic logic tick. */
    MEM8(0x5A27A0)=0; MEM8(0x596A37)=0;
    combat_debug_set_flags(7);
    MEM8(0x5A28E5)=1;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.volumes[2].spent);
    MEM8(0x59CF58+0x68+0x39)=0; /* stale attack geometry is not active */
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.count==2);
    MEMF(0x5969A0+4)=NAN;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.count==1);
    /* Read the same move timing records as AE8D0, retaining the base values
     * when an attack is cancelled and the next move uses another record. */
    MEM8(0x59CF5B)=0;
    MEM32(0x5A0CF4)=0xE00000;
    MEM32(0xE00050)=0xE00100;
    MEM16(0xE00100+42*12)=10;
    MEM16(0xE00102+42*12)=3;
    MEM16(0xE00104+42*12)=12;
    MEM16(0x59CF86)=42; MEM8(0x59CF8B)=2;
    MEM16(0x9B28A0)=1;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.fighter[0].current.base_valid);
    CHECK(snapshot.fighter[0].current.base_startup==10);
    CHECK(snapshot.fighter[0].current.base_active==3);
    CHECK(snapshot.fighter[0].current.base_recovery==12);
    MEM16(0x59CF86)=43;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.fighter[0].previous.interrupted);
    CHECK(snapshot.fighter[0].previous.base_recovery==12);
    CHECK(!snapshot.fighter[0].current.base_valid); /* empty table entry */
    MEM8(0xC59867)=1; MEMF(0x30E3FC)=2;
    MEMF(0x250EF4)=1; MEMF(0x250ED0)=.5f;
    MEM16(0x59CF86)=42;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.fighter[0].current.base_startup==5);
    CHECK(snapshot.fighter[0].current.base_active==2);
    CHECK(snapshot.fighter[0].current.base_recovery==6);
    combat_debug_set_flags(0); combat_debug_set_flags(7);
    MEMF(0x30E3FC)=NAN;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(!snapshot.fighter[0].current.base_valid);
    MEM8(0xC59867)=0;
    MEM32(0xE00050)=0xFFFFFFFC; /* invalid pointer must never be dereferenced */
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(!snapshot.fighter[0].current.base_valid);
    MEM32(0x5A0CF4)=0;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(!snapshot.fighter[0].current.base_valid);

    /* Stage boundary records: two X/Z indices, normal angle, surface type.
     * Draw collision boundaries, excluding ordinary floor and FE records. */
    combat_debug_set_flags(COMBAT_HAZARDS);
    CHECK(combat_debug_flags()==COMBAT_HAZARDS);
    MEM32(0x9B80F8)=0xE02000; MEM32(0x9B8104)=0xE03000; MEM32(0x9B810C)=3;
    MEMF(0xE02000)=0; MEMF(0xE02004)=.5f;
    MEMF(0xE02008)=1.5f; MEMF(0xE0200C)=.5f;
    for (unsigned i=0;i<3;++i) {
        MEM16(0xE03000+i*8)=0; MEM16(0xE03002+i*8)=1;
    }
    MEM8(0xE03006)=10; MEM8(0xE0300E)=0; MEM8(0xE03016)=0xFE;
    MEM32(0x9B8110)=0xE04000; MEM32(0x9B80F4)=3; MEM32(0x9B8100)=3;
    MEMF(0x9B80E0)=0; MEMF(0x9B80FC)=0; MEMF(0x9B80E8)=1;
    MEMF(0x9B80EC)=.25f; MEMF(0x2511BC)=1.f/1024;
    for (unsigned i=0;i<9;++i) MEM16(0xE04000+i*2)=0x8000 | 1024;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.wall_count==2 && snapshot.object_count==0);
    CHECK(snapshot.walls[0].points[0][1]==2.25f);
    CHECK(snapshot.walls[0].points[3][1]==5.25f);
    CHECK(snapshot.walls[1].points[1][0]==1.5f);
    CHECK(snapshot.walls[0].type==10 && snapshot.floor_count==0);
    /* Slippery cells follow native material bits, including the high-bit
     * boundary variants; dry ground is excluded. Flat adjacent cells merge. */
    MEM8(0x59D084)=0x47;
    MEM16(0xE04000)=0x6400; MEM16(0xE04002)=0xE400;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.floor_count==1 && snapshot.floors[0].points[2][2]==2);
    CHECK(fabsf(snapshot.floors[0].points[0][1]-2.27f)<.0001f);
    /* A nonplanar height must split the merged run, preserving its corner. */
    MEM16(0xE04002)=0xE600;
    combat_debug_set_flags(0); combat_debug_set_flags(COMBAT_HAZARDS);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.floor_count==2 && snapshot.floors[0].points[2][2]==1);
    /* Stage 44's native exception also makes material zero slippery. */
    MEM8(0x59D084)=0x44;
    for (unsigned i=0;i<9;++i) MEM16(0xE04000+i*2)=0x8400;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.floor_count==2);
    MEM8(0x59D084)=0x47;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.floor_count==0);
    MEM32(0x9B8110)=0xFFFFFFFC;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.floor_count==0);
    MEM32(0x9B8110)=0xE04000;
    /* Capture a leaning elliptical cylinder; broken objects and old stages
     * must disappear, without mutating the game's geometry buffer. */
    position(0xE05000,1,2,3); position(0xE05028,.5f,2,0);
    MEMF(0xE05010)=.3f; MEMF(0xE05014)=4; MEMF(0xE05018)=.6f;
    combat_debug_hazard_object(3,0xE05000,1);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==1 && snapshot.objects[0].radius_z==.6f);
    CHECK(snapshot.objects[0].axis[0]==.5f && MEMF(0xE05004)==2);
    combat_debug_hazard_disabled(3,1);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==0);
    combat_debug_hazard_disabled(3,0);
    combat_debug_hazard_object(3,0xE05000,1);
    MEM8(0x591F50)=1;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==0);
    combat_debug_hazard_disabled(3,1);
    combat_debug_hazard_object(3,0xE05000,1);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==0); /* a geometry query cannot revive a broken object */
    combat_debug_hazard_disabled(3,0);
    combat_debug_hazard_object(3,0xE05000,1);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==1);
    MEMF(0xE0502C)=0; /* invalid axis cannot divide by zero in drawing */
    combat_debug_hazard_object(3,0xE05000,1);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==0);
    combat_debug_hazard_object(64,0xFFFFFFFF,1);
    combat_debug_hazard_object(3,0xFFFFFFFF,1);
    MEM32(0x9B80F8)=0;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.wall_count==0);
    MEM32(0x9B80F8)=0xE02000;
    MEM32(0x9B810C)=4097;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.wall_count==0); /* reject corrupt record counts */
    MEM32(0x9B810C)=1; MEMF(0xE02008)=600;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.wall_count==512 && snapshot.hazards_truncated);
    /* Each hazard selection captures only its own category; toggling another
     * category must not erase an enabled object's observed geometry. */
    MEM32(0x9B810C)=2; MEMF(0xE02008)=1.5f;
    MEM8(0xE03006)=10; MEM8(0xE0300E)=12;
    MEM16(0xE04000)=0x6400; MEM16(0xE04002)=0xE400;
    MEMF(0xE0502C)=2;
    const unsigned selections[] = {COMBAT_WALLS, COMBAT_SPECIAL_BOUNDARIES,
        COMBAT_SLIPPERY_GROUND, COMBAT_STAGE_OBJECTS};
    for (unsigned i=0; i<4; ++i) {
        combat_debug_set_flags(selections[i]);
        combat_debug_hazard_object(3,0xE05000,1);
        combat_debug_capture(); combat_debug_snapshot(&snapshot);
        CHECK(snapshot.wall_count==(i<2 ? 2u : 0u));
        if (i<2) CHECK(snapshot.walls[0].type==(i==0 ? 10u : 12u));
        CHECK(snapshot.floor_count==(i==2 ? 1u : 0u));
        CHECK(snapshot.object_count==(i==3 ? 1u : 0u));
        CHECK(!snapshot.hazards_truncated);
    }
    combat_debug_set_flags(COMBAT_STAGE_OBJECTS | COMBAT_SLIPPERY_GROUND);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.object_count==1 && snapshot.floor_count==1 && !snapshot.wall_count);
    combat_debug_set_flags(COMBAT_SPECIAL_BOUNDARIES | COMBAT_SLIPPERY_GROUND);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(!snapshot.object_count && snapshot.floor_count==1 && snapshot.wall_count==2);
    combat_debug_set_flags(COMBAT_FRAMES);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.wall_count==0 && snapshot.object_count==0 && snapshot.floor_count==0);
    /* Guest hook integration: contacts belong to the attacker; reaction state
     * only becomes available after B7180. Both sides share one logic clock. */
    MEM8(0x596A37)=2; MEM8(0xC59866)=0;
    MEM16(0x59CF78)=MEM16(0x59CFE0)=300;
    combat_debug_logic_tick();
    MEM16(0x59CF86)=0x8A; MEM8(0x59CF8B)=3; MEM8(0x59CF96)=1;
    MEM8(0x59CFFE)=0;
    CombatContact contact=combat_debug_contact_begin();
    CHECK(contact.mask==1 && contact.move[0]==0x8A);
    MEM16(0x59CFEE)=0x4000; MEM8(0x59CFF3)=7; MEM8(0x59CFFC)=1;
    MEM8(0x59D008)=0;
    combat_debug_contact_end(contact);
    for (unsigned tick=0; tick<=14; ++tick) {
        if (tick==11) { MEM8(0x59CFF3)=0; MEM16(0x59CFEE)=0; }
        if (tick==14) { MEM8(0x59CF8B)=0; MEM16(0x59CF86)=0; }
        combat_debug_logic_tick();
    }
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.exchange[0].status==COMBAT_EXCHANGE_COMPLETE);
    CHECK(snapshot.exchange[0].kind==COMBAT_CONTACT_BLOCK && snapshot.exchange[0].advantage==-3);
    CHECK(snapshot.exchange[1].status==COMBAT_EXCHANGE_NONE);
    /* Repeated renders do not advance the simulation measurement. */
    unsigned elapsed=snapshot.exchange[0].elapsed;
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[0].elapsed==elapsed);
    MEM8(0x596A37)=4; combat_debug_logic_tick(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[0].status==COMBAT_EXCHANGE_NONE);
    MEM8(0x596A37)=2;
    /* Mirrored attacker P2, plus a same-ID restart before recovery ends. */
    MEM16(0x59CFEE)=42; MEM8(0x59CFF3)=3; MEM8(0x59CFFE)=1;
    MEM8(0x59CF96)=0;
    contact=combat_debug_contact_begin(); CHECK(contact.mask==2);
    MEM16(0x59CF86)=100; MEM8(0x59CF8B)=9; MEM8(0x59CF94)=1;
    combat_debug_contact_end(contact);
    MEM16(0x9B28A2)=13; MEM16(0x9B28A0)=1; combat_debug_logic_tick();
    combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[1].status==COMBAT_EXCHANGE_PENDING);
    MEM16(0x9B28A2)=1; combat_debug_logic_tick(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[1].status==COMBAT_EXCHANGE_UNSUPPORTED);
    combat_debug_set_flags(COMBAT_HITBOXES);
    combat_debug_set_flags(COMBAT_FRAMES);
    combat_debug_capture(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[1].status==COMBAT_EXCHANGE_NONE);
    /* Throws/holds are not mislabeled as successful strikes; trades rejected. */
    MEM8(0x59CF8B)=4; MEM8(0x59CF96)=1;
    CHECK(combat_debug_contact_begin().mask==2);
    MEM8(0x59CF8B)=3;
    contact=combat_debug_contact_begin(); CHECK(contact.mask==3);
    MEM8(0x59CF8B)=9; MEM8(0x59CFF3)=9;
    MEM8(0x59CF94)=MEM8(0x59CFFC)=1;
    combat_debug_contact_end(contact); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[0].status==COMBAT_EXCHANGE_UNSUPPORTED);
    CHECK(snapshot.exchange[1].status==COMBAT_EXCHANGE_UNSUPPORTED);
    MEM8(0xC59866)=1; combat_debug_logic_tick(); combat_debug_snapshot(&snapshot);
    CHECK(snapshot.exchange[0].status==COMBAT_EXCHANGE_NONE);
    MEM8(0xC59866)=0;
    combat_debug_set_flags(COMBAT_HAZARDS);
    online=1;
    CHECK(!combat_debug_flags() && !combat_debug_snapshot(&snapshot));
    online=0;
    combat_debug_set_flags(0);
    CHECK(!combat_debug_snapshot(&snapshot));

    /* Frame meter: records an exchange, computes conventional startup + total +
     * advantage, freezes after COMBAT_METER_HOLD idle frames, resets on next action,
     * and scrolls cleanly past COMBAT_METER_FRAMES. */
    combat_frame_meter_reset();
    {
        CombatFrameMeter m;
        combat_frame_meter_snapshot(&m);
        CHECK(!m.visible && m.length == 0);
        /* Idle frames before any activity are ignored. */
        for (int i = 0; i < 5; ++i) combat_frame_meter_push(COMBAT_METER_IDLE, COMBAT_METER_IDLE);
        combat_frame_meter_snapshot(&m);
        CHECK(!m.visible && m.length == 0);

        /* P1 11F startup (11 STR + 2 ACT + 13 RCV = 26F); P2 blocks on frame 12 for 12F (12..23) -> -3F. */
        for (int f = 1; f <= 26; ++f) {
            CombatMeterPhase p1 = combat_frame_meter_move_phase((unsigned)f, 11, 2, 13);
            CombatMeterPhase p2 = (f >= 12 && f <= 23) ? COMBAT_METER_GUARD_STUN : COMBAT_METER_IDLE;
            combat_frame_meter_push(p1, p2);
        }
        /* Push 10 idle frames -> meter freezes and advantage is complete (-3F). */
        for (int i = 0; i < COMBAT_METER_HOLD; ++i)
            combat_frame_meter_push(COMBAT_METER_IDLE, COMBAT_METER_IDLE);
        combat_frame_meter_snapshot(&m);
        CHECK(m.visible && m.length == 26 + COMBAT_METER_HOLD);
        CHECK(m.summary_valid && m.attacker == 0 && m.startup == 11);
        CHECK(m.has_total && m.total == 26);
        CHECK(m.has_advantage && m.advantage == -3);

        /* Extra idle frames while frozen do not grow the bar. */
        combat_frame_meter_push(COMBAT_METER_IDLE, COMBAT_METER_IDLE);
        combat_frame_meter_snapshot(&m);
        CHECK(m.length == 26 + COMBAT_METER_HOLD);

        /* Next non-idle frame resets the frozen meter and starts a new exchange. */
        combat_frame_meter_push(COMBAT_METER_IDLE, COMBAT_METER_STARTUP);
        combat_frame_meter_snapshot(&m);
        CHECK(m.length == 1 && m.summary_valid && m.attacker == 1 && m.startup == 1);

        /* Long exchange past the meter's length scrolls without overflowing. */
        for (int i = 0; i < COMBAT_METER_FRAMES + 20; ++i)
            combat_frame_meter_push(COMBAT_METER_HIT_STUN, COMBAT_METER_RECOVERY);
        combat_frame_meter_snapshot(&m);
        CHECK(m.length == COMBAT_METER_FRAMES);
    }

    /* DOA3.1 Skill Info: live tick-by-tick frames (13(2)23), ticking CR(-2..+37),
     * 0-startup Hold (0(22)8), Catch Throw vs Throw, Jump P/K, Taunt (0(0)66),
     * and multi-hit / string chaining (17(3)44(5)24). */
    MEM8(0x596A37) = 2; MEM8(0xC59866) = 0;
    MEM8(0x59CF59) = 9; MEM8(0x59CFC1) = 13; /* P1 = Bass (9) */
    MEM8(0x59CF5B) = 0; MEM8(0x59CF58 + 0x32) = 0;
    MEM8(0x59CFC3) = 1; MEM8(0x59CFC0 + 0x32) = 0;
    MEM32(0x5A0CF4) = 0xE00000;
    MEM32(0xE00000) = 0xE06000; /* sec 0: moves */
    MEM32(0xE00008) = 0xE07000; /* sec 2: hits */
    MEM32(0xE00050) = 0xE00100; /* sec 0x14: frames */
    /* Move 42: Bass P+K-like 13(2)23 = 38F */
    MEM16(0xE00100 + 42 * 12) = 13;
    MEM16(0xE00102 + 42 * 12) = 2;
    MEM16(0xE00104 + 42 * 12) = 23;
    MEM8(0xE06000 + 42 * 8 + 4) = 5;
    MEM16(0xE07000 + 5 * 0x24 + 0x18) = 2;  /* MID P */
    MEM8(0xE07000 + 5 * 0x24 + 0x1E) = 6;   /* priority 6 */
    MEM8(0xE07000 + 5 * 0x24 + 0x23) = 24;  /* base damage 24 */
    /* Catch throw table at 0x2D2D80: Bass (9), move 0x131 */
    MEM16(0x2D2D80) = 9; MEM16(0x2D2D82) = 0x131;
    MEM16(0x2D2D84) = 0xFF; MEM16(0x2D2D86) = 0xFFFF;

    MEM8(0x59CF8C) = 1; /* crouching */
    MEM8(0x9B23DC) = 1; /* P1 back turned */
    MEM8(0x9B2434 + 1) = 1; MEM16(0x9B2454 + 2) = 18; MEM16(0x9B2740 + 2) = 40;
    MEM32(0x9B3788 + 4) = 54;
    combat_debug_set_flags(COMBAT_FRAMES | COMBAT_FRAME_METER);

    /* Tick through Bass P+K, hitting P2 into Critical Stun on frame 14 and holding
     * CR for 37F after Bass finishes. The phase byte is written as the game does,
     * one frame late (0 on 1-13, 1 on 14-15, 2 after), so the real move is
     * 12(2)24 = 38F; each phase change relabels the frame before it. */
    MEM16(0x59CF86) = 42; MEM8(0x59CF8B) = 3;
    MEM8(0x59CFF3) = 0; MEM16(0x59CFEE) = 0; MEM8(0x59CFFC) = 0; MEM8(0x59D008) = 0;
    for (unsigned f = 1u; f <= 38u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        MEM8(0x59CF91) = (uint8_t)(f <= 13u ? 0u : f <= 15u ? 1u : 2u);
        if (f == 14u) {
            MEM8(0x59CF96) = 1; /* HitOther */
            CombatContact cc = combat_debug_contact_begin();
            MEM8(0x59CF96) = 0;
            MEM8(0x59CFF3) = 8; /* Critical Stun */
            MEM16(0x59CFEE) = 0x4010;
            MEM8(0x59CFFC) = 1; /* PlayNewAnimation */
            combat_debug_contact_end(cc);
            MEM8(0x59CFFC) = 0;
        }
        combat_debug_logic_tick();
        combat_debug_capture();
        CHECK(combat_debug_snapshot(&snapshot));
        if (f == 1u) {
            CHECK(snapshot.move_info[0].seg_count == 1 && snapshot.move_info[0].segs[0].frames == 1);
            CHECK(snapshot.move_info[0].total_frames == 1);
        } else if (f == 13u) {
            CHECK(snapshot.move_info[0].seg_count == 1 && snapshot.move_info[0].segs[0].frames == 13);
        } else if (f == 14u) {
            CHECK(snapshot.move_info[0].seg_count == 2 && snapshot.move_info[0].segs[0].frames == 12 &&
                  snapshot.move_info[0].segs[1].frames == 2);
            CHECK(snapshot.move_info[0].outcome == COMBAT_OUTCOME_CRITICAL &&
                  snapshot.move_info[0].has_cr_advantage && snapshot.move_info[0].advantage == -25);
        } else if (f == 20u) {
            CHECK(snapshot.move_info[0].seg_count == 3 && snapshot.move_info[0].segs[0].frames == 12 &&
                  snapshot.move_info[0].segs[1].frames == 2 && snapshot.move_info[0].segs[2].frames == 6);
        } else if (f == 37u) {
            CHECK(snapshot.move_info[0].advantage == -2);
        } else if (f == 38u) {
            CHECK(snapshot.move_info[0].seg_count == 3 && snapshot.move_info[0].segs[0].frames == 12 &&
                  snapshot.move_info[0].segs[1].frames == 2 && snapshot.move_info[0].segs[2].frames == 24);
            CHECK(snapshot.move_info[0].total_frames == 38);
            CHECK(snapshot.move_info[0].advantage == -1);
        }
    }
    /* Frame 39: Bass returns to IDLE while P2 is still in CR -> CR(+-0), then ticks up to CR(+37). */
    MEM8(0x59CF8B) = 0; MEM16(0x59CF86) = 0;
    for (unsigned extra = 0u; extra <= 37u; ++extra) {
        if (extra == 37u) { MEM8(0x59CFF3) = 0; MEM16(0x59CFEE) = 0; } /* CR ends on +37 */
        combat_debug_logic_tick();
        combat_debug_capture();
        CHECK(combat_debug_snapshot(&snapshot));
        CHECK(snapshot.move_info[0].outcome == COMBAT_OUTCOME_CRITICAL &&
              snapshot.move_info[0].has_cr_advantage &&
              snapshot.move_info[0].advantage == (short)extra);
    }
    /* Metadata checks preserved alongside live tracking. */
    CHECK(snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_STRIKE);
    CHECK(snapshot.move_info[0].move_category == COMBAT_MOVE_CAT_MID_P);
    CHECK(snapshot.move_info[0].has_priority && snapshot.move_info[0].priority == 6);
    CHECK(snapshot.move_info[0].status == COMBAT_STATUS_CROUCHING);
    CHECK(snapshot.move_info[0].facing == 1);
    CHECK(snapshot.move_info[0].crit_damage == 18 && snapshot.move_info[0].crit_limit == 40);
    CHECK(snapshot.move_info[0].combo_damage == 54 && snapshot.move_info[0].max_combo == 54);

    /* Standing Hold: 0(22)8 (no +1 startup inflation). */
    MEM16(0xE00100 + 50 * 12) = 0; MEM16(0xE00102 + 50 * 12) = 22; MEM16(0xE00104 + 50 * 12) = 8;
    MEM16(0x59CF86) = 50; MEM8(0x59CF8B) = 5;
    for (unsigned f = 1u; f <= 30u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        combat_debug_logic_tick();
    }
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick(); combat_debug_capture();
    CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_HOLD);
    CHECK(snapshot.move_info[0].seg_count == 3 && snapshot.move_info[0].segs[0].frames == 0 &&
          snapshot.move_info[0].segs[1].frames == 22 && snapshot.move_info[0].segs[2].frames == 8);
    CHECK(snapshot.move_info[0].total_frames == 30);

    /* Catch Throw vs regular Throw. */
    MEM16(0xE00100 + 0x131 * 12) = 6; MEM16(0xE00102 + 0x131 * 12) = 2; MEM16(0xE00104 + 0x131 * 12) = 20;
    MEM16(0x59CF86) = 0x131; MEM8(0x59CF8B) = 16; MEM16(0x9B28A0) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_CATCH_THROW);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();
    MEM16(0xE00100 + 0x120 * 12) = 5; MEM16(0xE00102 + 0x120 * 12) = 2; MEM16(0xE00104 + 0x120 * 12) = 20;
    MEM16(0x59CF86) = 0x120; MEM8(0x59CF8B) = 16; MEM16(0x9B28A0) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_THROW);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();

    /* Jumping Strike categories: JUMP P (0xFFF5..0xFFFE) and JUMP K (0xFFEB..0xFFF4). */
    MEM16(0xE00100 + 60 * 12) = 10; MEM16(0xE00102 + 60 * 12) = 4; MEM16(0xE00104 + 60 * 12) = 15;
    MEM8(0xE06000 + 60 * 8 + 4) = 6;
    MEM16(0xE07000 + 6 * 0x24 + 0x18) = 0xFFF6; MEM8(0xE07000 + 6 * 0x24 + 0x1A) = 2; /* JUMP MID P */
    MEM16(0x59CF86) = 60; MEM8(0x59CF8B) = 2; MEM8(0x59CF91) = 0; MEM16(0x9B28A0) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_category == COMBAT_MOVE_CAT_MID_P && snapshot.move_info[0].move_jump);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();
    MEM16(0xE07000 + 6 * 0x24 + 0x18) = 0xFFEC; MEM8(0xE07000 + 6 * 0x24 + 0x1A) = 0; /* JUMP HIGH K (level 0 = High) */
    MEM16(0x59CF86) = 60; MEM8(0x59CF8B) = 2; MEM8(0x59CF91) = 0; MEM16(0x9B28A0) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_category == COMBAT_MOVE_CAT_HIGH_K && snapshot.move_info[0].move_jump);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();

    /* Taunt (0(0)66) chained into string strike -> 0(0)70(4)12; Multi-hit -> 17(3)44(5)24. */
    MEM16(0x59CF86) = 0x90; MEM8(0x59CF8B) = 13; /* PLAYER_STATE_OTHER taunt */
    for (unsigned f = 1u; f <= 66u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        combat_debug_logic_tick();
    }
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].seg_count == 3 && snapshot.move_info[0].segs[0].frames == 0 &&
          snapshot.move_info[0].segs[1].frames == 0 && snapshot.move_info[0].segs[2].frames == 66);
    /* Chain directly into a strike without returning to IDLE. Byte 0 on 1-4, 1 on
     * 5-8, 2 after (one frame late) = a real 3(4)13 strike -> 0(0)69(4)13. */
    MEM16(0x59CF86) = 42; MEM8(0x59CF8B) = 3;
    for (unsigned f = 1u; f <= 20u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        MEM8(0x59CF91) = (uint8_t)(f <= 4u ? 0u : f <= 8u ? 1u : 2u);
        combat_debug_logic_tick();
    }
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].seg_count == 5 &&
          snapshot.move_info[0].segs[0].frames == 0 && snapshot.move_info[0].segs[1].frames == 0 &&
          snapshot.move_info[0].segs[2].frames == 69 && snapshot.move_info[0].segs[3].frames == 4 &&
          snapshot.move_info[0].segs[4].frames == 13 && snapshot.move_info[0].total_frames == 86);
    /* MOVE FRAMES: the chained strike on its own is 3(4)13, total 20. */
    CHECK(snapshot.move_info[0].move_seg_count == 3 &&
          snapshot.move_info[0].move_segs[0].frames == 3 && snapshot.move_info[0].move_segs[1].frames == 4 &&
          snapshot.move_info[0].move_segs[2].frames == 13 && snapshot.move_info[0].move_total_frames == 20);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();

    /* Multi-hit single move; the byte pattern (one frame late) is a real 16(3)44(5)25. */
    MEM16(0x59CF86) = 42; MEM8(0x59CF8B) = 3;
    for (unsigned f = 1u; f <= 93u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        MEM8(0x59CF91) = (uint8_t)(f <= 17u ? 0u : f <= 20u ? 1u : f <= 64u ? 2u : f <= 69u ? 1u : 2u);
        combat_debug_logic_tick();
    }
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].seg_count == 5 &&
          snapshot.move_info[0].segs[0].frames == 16 && snapshot.move_info[0].segs[1].frames == 3 &&
          snapshot.move_info[0].segs[2].frames == 44 && snapshot.move_info[0].segs[3].frames == 5 &&
          snapshot.move_info[0].segs[4].frames == 25 && snapshot.move_info[0].total_frames == 93);
    /* A multi-hit single move is one move ID: MOVE FRAMES matches STRING FRAMES. */
    CHECK(snapshot.move_info[0].move_seg_count == 5 &&
          snapshot.move_info[0].move_segs[0].frames == 16 && snapshot.move_info[0].move_segs[2].frames == 44 &&
          snapshot.move_info[0].move_segs[4].frames == 25 && snapshot.move_info[0].move_total_frames == 93);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();

    /* Recorded from the game (Hayate 66PP, Dec 11 2026): 66P (13A) reads byte 0 on
     * frames 1-13, 1 on 14-15, 2 on 16-25; the follow-up (140) starts with the old
     * 2 on its frame 1, then 0 on 2-24, 1 on 25-26, 2 on 27-51. Records: 12/2/24
     * and 23/2/26. MOVE FRAMES is the follow-up alone; the string keeps the gap. */
    combat_frame_meter_reset();
    MEM16(0xE00100 + 0x13A * 12) = 12; MEM16(0xE00102 + 0x13A * 12) = 2; MEM16(0xE00104 + 0x13A * 12) = 24;
    MEM16(0xE00100 + 0x140 * 12) = 23; MEM16(0xE00102 + 0x140 * 12) = 2; MEM16(0xE00104 + 0x140 * 12) = 26;
    MEM16(0x59CF86) = 0x13A; MEM8(0x59CF8B) = 3;
    for (unsigned f = 1u; f <= 25u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        MEM8(0x59CF91) = (uint8_t)(f <= 13u ? 0u : f <= 15u ? 1u : 2u);
        combat_debug_logic_tick();
    }
    MEM16(0x59CF86) = 0x140;
    for (unsigned f = 1u; f <= 51u; ++f) {
        MEM16(0x9B28A0) = (uint16_t)f;
        MEM8(0x59CF91) = (uint8_t)(f == 1u ? 2u : f <= 24u ? 0u : f <= 26u ? 1u : 2u);
        combat_debug_logic_tick();
    }
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].move_seg_count == 3 &&
          snapshot.move_info[0].move_segs[0].frames == 23 && snapshot.move_info[0].move_segs[1].frames == 2 &&
          snapshot.move_info[0].move_segs[2].frames == 26 && snapshot.move_info[0].move_total_frames == 51);
    CHECK(snapshot.move_info[0].seg_count == 5 &&
          snapshot.move_info[0].segs[0].frames == 12 && snapshot.move_info[0].segs[1].frames == 2 &&
          snapshot.move_info[0].segs[2].frames == 34 && snapshot.move_info[0].segs[3].frames == 2 &&
          snapshot.move_info[0].segs[4].frames == 26 && snapshot.move_info[0].total_frames == 76);
    /* The meter's cells and STARTUP summary say the same: 12 startup, active on 13-14. */
    CHECK(snapshot.meter.summary_valid && snapshot.meter.startup == 12u);
    CHECK(snapshot.meter.phases[0][11] == COMBAT_METER_STARTUP &&
          snapshot.meter.phases[0][12] == COMBAT_METER_ACTIVE &&
          snapshot.meter.phases[0][13] == COMBAT_METER_ACTIVE &&
          snapshot.meter.phases[0][14] == COMBAT_METER_RECOVERY);
    MEM8(0x59CF8B) = 0; combat_debug_logic_tick();

    /* Frame Meter: Unholdable Critical Stun frames (deep orange) vs Holdable CR (yellow),
     * plus grounded Wall Hit / Wall Crumple (0x41D0/0x41D1 -> deep orange, NOT KND). */
    combat_frame_meter_reset();
    /* The Frame Meter runs on its own with Show Move Info off. */
    combat_debug_set_flags(COMBAT_FRAME_METER);
    MEM8(0x59C5B8 + 1) = 0;  /* P2 holds not globally disabled */
    MEM8(0x9B23DC + 1) = 0;  /* P2 facing forward */
    /* Global reaction record for 0x4020 (0x2C94E0 + (0x4020 - 0x401E)*0x10): hold_delay = 10 */
    MEM8(0x2C94E0 + 2 * 0x10 + 4) = 10;
    MEM8(0x59CFF3) = 8; MEM16(0x59CFEE) = 0x4020; MEM8(0x59CFFC) = 0; MEM8(0x59D008) = 0;
    MEM16(0x9B272C + 2) = 9; /* frame 9 < 10 -> UNHOLDABLE */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.length >= 1 &&
          snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);
    {   /* Turning Move Info back on keeps the meter's history. */
        unsigned len = snapshot.meter.length;
        combat_debug_set_flags(COMBAT_FRAMES | COMBAT_FRAME_METER);
        combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
        CHECK(snapshot.meter.length == len);
    }
    MEM16(0x9B272C + 2) = 10; /* frame 10 >= 10 -> HOLDABLE (yellow) */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_HIT_STUN);
    /* Back-turned in CR: always UNHOLDABLE even after hold_delay! */
    MEM8(0x9B23DC + 1) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);
    MEM8(0x9B23DC + 1) = 0;
    /* Wall Crumple (0x4273 front, 0x4274 back), Wall Stagger (0x4271/0x4272 -> 0x428F/0x4290),
     * and Danger Zone hit (0x41D0): UNHOLDABLE standing stun, not KND. */
    MEM8(0x59CFF3) = 9;
    {
        const uint16_t wall_moves[] = { 0x4273u, 0x4274u, 0x4271u, 0x4272u, 0x428Fu, 0x4290u, 0x41D0u };
        for (unsigned wi = 0u; wi < sizeof(wall_moves) / sizeof(wall_moves[0]); ++wi) {
            MEM16(0x59CFEE) = wall_moves[wi];
            combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
            CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);
        }
    }
    /* Hard Wall Splat / KO (st == 9, 0x42A1 / 0x41D2): KND. */
    MEM16(0x59CFEE) = 0x42A1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_KNOCKDOWN);
    MEM16(0x59CFEE) = 0x41D2;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_KNOCKDOWN);

    /* Connected 0-frame Hold (st == 6, opp_st == 11, e.g. Gen Fu 49F) leaving P1 at +12,
     * with COMBAT_METER_GRAB on P1 and COMBAT_METER_UNHOLDABLE_STUN on P2. */
    MEM8(0x59CF8B) = 0; MEM8(0x59CFF3) = 0; combat_debug_logic_tick();
    combat_frame_meter_reset();
    MEM8(0x59CF8B) = 6; MEM16(0x59CF86) = 0x185;
    MEM8(0x59CFF3) = 11; MEM16(0x59CFEE) = 0x42C0; MEM8(0x9B26FD) = 1; /* HCH */
    for (unsigned f = 0u; f < 10u; ++f) combat_debug_logic_tick();
    combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);
    /* P1 finishes hold; P2 stays held 12 more frames -> +12. */
    MEM8(0x59CF8B) = 0;
    for (unsigned f = 0u; f < 12u; ++f) combat_debug_logic_tick();
    MEM8(0x59CFF3) = 0;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].valid && snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_HOLD &&
          snapshot.move_info[0].outcome == COMBAT_OUTCOME_HIT && snapshot.move_info[0].advantage == 12 &&
          snapshot.move_info[0].counter == COMBAT_COUNTER_HCH);
    CHECK(snapshot.meter.summary_valid && snapshot.meter.has_advantage && snapshot.meter.advantage == 12);

    /* Down Throw on an already-downed opponent (e.g. Bass 2T: opp 12 -> 10 -> 0) leaving +10. */
    MEM8(0x9B26FD) = 0;
    combat_frame_meter_reset();
    MEM8(0x59CFF3) = 12; MEM16(0x59CFEE) = 0x6E; MEM8(0x59CFFC) = 1;
    MEM16(0xE00100 + 0x105 * 12) = 4; MEM16(0xE00102 + 0x105 * 12) = 2; MEM16(0xE00104 + 0x105 * 12) = 18;
    MEM8(0x59CF8B) = 16; MEM16(0x59CF86) = 0x105;
    for (unsigned f = 1u; f <= 4u; ++f) { MEM16(0x9B28A0) = (uint16_t)f; combat_debug_logic_tick(); }
    MEM8(0x59CF8B) = 4; MEM16(0x59CF86) = 0x106;
    MEM8(0x59CFF3) = 10; MEM16(0x59CFEE) = 0x42C2;
    for (unsigned f = 0u; f < 8u; ++f) combat_debug_logic_tick();
    MEM8(0x59CF8B) = 0;
    for (unsigned f = 0u; f < 10u; ++f) combat_debug_logic_tick();
    MEM8(0x59CFF3) = 0;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].valid && snapshot.move_info[0].move_kind == COMBAT_MOVE_KIND_THROW &&
          snapshot.move_info[0].outcome == COMBAT_OUTCOME_HIT && snapshot.move_info[0].advantage == 10);
    CHECK(snapshot.meter.summary_valid && snapshot.meter.has_advantage && snapshot.meter.advantage == 10);

    /* Slamming Throw (st == 4 -> 0, opp 10 -> 12): still reports KND. */
    MEM8(0x59CF8B) = 4; MEM16(0x59CF86) = 0x107;
    MEM8(0x59CFF3) = 10; MEM16(0x59CFEE) = 0x42C4;
    for (unsigned f = 0u; f < 6u; ++f) combat_debug_logic_tick();
    MEM8(0x59CF8B) = 0; MEM8(0x59CFF3) = 12; MEM16(0x59CFEE) = 0x6E;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.move_info[0].valid && snapshot.move_info[0].outcome == COMBAT_OUTCOME_KNOCKDOWN);

    /* Combo Throw / Combo Hold / Throw Escape Frame Meter window highlights.
     * Build a synthetic command table for P1 at 0xE10000 (root + 0x04 -> 0xE10000):
     *   cat 5 (Combo Throw): scripts for 0x168 (Bass Kitchen Sink) and 0x16C (Hayabusa Izuna)
     *   cat 6 (Combo Hold):  script for 0x1B8 (Hayabusa 4F vs Mid Punch)
     *   cat 0x10 (Escape):   script for 0x169 (Bass Kitchen Sink victim; NO entry for 0x16D or 0x1B9!)
     * Global cat 0x10 (0x2C9420 + 0x40 -> 0xE10200): Neutral Throw Escape (0x84 -> 0x86, win=16). */
    MEM32(0xE00004) = 0xE10000;
    MEM32(0xE10000 + 5 * 4) = 0xE10100;
    MEM32(0xE10000 + 6 * 4) = 0xE10120;
    MEM32(0xE10000 + 0x10 * 4) = 0xE10140;
    MEM32(0x2C9420 + 0x10 * 4) = 0xE10160;
    /* Script 1 (cat 5, 0x168 -> 0x16A): backwards bytes at 0xE10200..0xE10209 */
    MEM16(0xE10200) = 0x16A; MEM8(0xE10202) = 0x22;
    MEM8(0xE10203) = 0x68; MEM8(0xE10204) = 0x01; MEM8(0xE10205) = 0x14;
    MEM8(0xE10206) = 0xFF; MEM8(0xE10207) = 0x00;
    MEM8(0xE10208) = 0x03; MEM8(0xE10209) = 0x06;
    /* Script 2 (cat 5, 0x16C -> 0x16E): backwards bytes at 0xE10210..0xE10219 */
    MEM16(0xE10210) = 0x16E; MEM8(0xE10212) = 0x22;
    MEM8(0xE10213) = 0x6C; MEM8(0xE10214) = 0x01; MEM8(0xE10215) = 0x14;
    MEM8(0xE10216) = 0xFF; MEM8(0xE10217) = 0x00;
    MEM8(0xE10218) = 0x03; MEM8(0xE10219) = 0x06;
    MEM32(0xE10100) = 0xE10209; MEM32(0xE10104) = 0xE10219; MEM32(0xE10108) = 0;
    /* Script 3 (cat 6, 0x1B8 -> 0x1BA): backwards bytes at 0xE10220..0xE10229 */
    MEM16(0xE10220) = 0x1BA; MEM8(0xE10222) = 0x22;
    MEM8(0xE10223) = 0xB8; MEM8(0xE10224) = 0x01; MEM8(0xE10225) = 0x14;
    MEM8(0xE10226) = 0xFF; MEM8(0xE10227) = 0x00;
    MEM8(0xE10228) = 0x01; MEM8(0xE10229) = 0x06;
    MEM32(0xE10120) = 0xE10229; MEM32(0xE10124) = 0;
    /* Script 4 (cat 0x10, 0x169 -> 0x16C): backwards bytes at 0xE10230..0xE10239 */
    MEM16(0xE10230) = 0x16C; MEM8(0xE10232) = 0x22;
    MEM8(0xE10233) = 0x69; MEM8(0xE10234) = 0x01; MEM8(0xE10235) = 0x14;
    MEM8(0xE10236) = 0xFF; MEM8(0xE10237) = 0x00;
    MEM8(0xE10238) = 0x03; MEM8(0xE10239) = 0x06;
    MEM32(0xE10140) = 0xE10239; MEM32(0xE10144) = 0;
    /* Script 5 (global cat 0x10, 0x17(0x84) win=16 -> 0x86): backwards bytes at 0xE10240..0xE10249 */
    MEM16(0xE10240) = 0x86; MEM8(0xE10242) = 0x22;
    MEM8(0xE10243) = 0x84; MEM8(0xE10244) = 0x00; MEM8(0xE10245) = 0x17;
    MEM8(0xE10246) = 16;   MEM8(0xE10247) = 0x00;
    MEM8(0xE10248) = 0x03; MEM8(0xE10249) = 0x06;
    MEM32(0xE10160) = 0xE10249; MEM32(0xE10164) = 0;

    /* 1) Two-sided Combo Throw (Bass 214F+P): BOTH rows highlight in [37..87], normal outside. */
    MEM8(0x59CF8B) = 0; MEM8(0x59CFF3) = 0; combat_debug_logic_tick();
    combat_frame_meter_reset();
    MEM16(0x59CF88) = 0xFFFF; MEM16(0x59CFF0) = 0xFFFF; /* NextMove = -1 */
    MEM8(0x4DA338) = 1; MEM8(0x4DA339) = 1;
    MEM16(0x4DA190) = 37; MEM16(0x4DA192) = 37; MEM16(0x4DA314) = 87;
    MEM8(0x59CF8B) = 4; MEM16(0x59CF86) = 0x168;
    MEM8(0x59CFF3) = 10; MEM16(0x59CFEE) = 0x169;
    MEM16(0x4DA378) = 36; MEM16(0x4DA37A) = 36; /* before window */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);
    MEM16(0x4DA378) = 37; MEM16(0x4DA37A) = 37; /* inside window */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB_WINDOW);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_GRAB_ESCAPE);
    MEM16(0x59CF88) = 0x16A; /* P1 buffered Combo Throw -> P1 window closes */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    MEM16(0x59CF88) = 0xFFFF; MEM16(0x4DA378) = 88; MEM16(0x4DA37A) = 88; /* after window */
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);

    /* 2) One-sided Combo Throw (Hayabusa 426F+P): ONLY P1 highlights; P2 stays UNH. */
    MEM8(0x4DA338) = 1; MEM8(0x4DA339) = 0;
    MEM16(0x4DA190) = 15; MEM16(0x4DA192) = 15; MEM16(0x4DA314) = 62;
    MEM8(0x59CF8B) = 4; MEM16(0x59CF86) = 0x16C;
    MEM8(0x59CFF3) = 10; MEM16(0x59CFEE) = 0x16D;
    MEM16(0x4DA378) = 20; MEM16(0x4DA37A) = 20;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB_WINDOW);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);

    /* 3) One-sided Combo Hold (Hayabusa 4F vs Mid Punch): ONLY P1 highlights; P2 stays UNH. */
    MEM8(0x4DA338) = 1; MEM8(0x4DA339) = 0;
    MEM16(0x4DA190) = 15; MEM16(0x4DA192) = 15; MEM16(0x4DA314) = 39;
    MEM8(0x59CF8B) = 6; MEM16(0x59CF86) = 0x1B8;
    MEM8(0x59CFF3) = 11; MEM16(0x59CFEE) = 0x1B9;
    MEM16(0x4DA378) = 20; MEM16(0x4DA37A) = 20;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB_WINDOW);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);

    /* 4) Neutral Throw (0x84 / 0x85): ONLY P2 highlights on frames [1..17]; P1 stays GRB. */
    MEM8(0x4DA338) = 0; MEM8(0x4DA339) = 1;
    MEM16(0x4DA190) = 15; MEM16(0x4DA192) = 15; MEM16(0x4DA314) = 19;
    MEM8(0x59CF8B) = 4; MEM16(0x59CF86) = 0x84;
    MEM8(0x59CFF3) = 10; MEM16(0x59CFEE) = 0x85;
    MEM16(0x4DA378) = 1; MEM16(0x4DA37A) = 1;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_GRAB_ESCAPE);
    MEM16(0x4DA378) = 17; MEM16(0x4DA37A) = 17;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_GRAB_ESCAPE);
    MEM16(0x4DA378) = 18; MEM16(0x4DA37A) = 18;
    combat_debug_logic_tick(); combat_debug_capture(); CHECK(combat_debug_snapshot(&snapshot));
    CHECK(snapshot.meter.phases[0][snapshot.meter.length - 1] == COMBAT_METER_GRAB);
    CHECK(snapshot.meter.phases[1][snapshot.meter.length - 1] == COMBAT_METER_UNHOLDABLE_STUN);

    combat_debug_set_flags(0);
    VirtualFree((void *)g_xbox_mem_offset,0,MEM_RELEASE);
    puts("Combat timing, projection, collision volumes, stage hazards, move info, frame meter, and controls passed.");
    return 0;
}
