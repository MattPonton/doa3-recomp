#include "combat_overlay.h"
#include "combat_world.h"
#include "pause_menu.h"
#include "imgui.h"
#include "../game/combat_debug.h"
#include "../game/free_camera.h"
#include "../game/video_settings.h"
#include "../online/netplay_session.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
int  s_hud_side   = 0;        /* Move Info selector: 0 Left Side (P1), 1 Right Side (P2), 2 Both Sides */
int  s_hud_page   = 0;        /* page 1/3..3/3 of that side's pane (only 1/3 has content for now) */
bool s_hud_unlocked = false;  /* DOA5/6 style: R3 toggles Lock/Unlock; Left/Right switches page while unlocked */
const char *const kMoveInfoViews[] = { "OFF", "LEFT", "RIGHT", "BOTH" };
/* 2.1.0.66 (Matt): one page and no BOTH view for 2.1.0. Pages 2-3 and a
 * redesigned BOTH are planned for a later version; flip these to bring the
 * R3 lock, the page switch and the BOTH choice back. */
constexpr bool kSkillInfoPages = false;
constexpr int  kMoveInfoViewCount = 3;   /* 4 with BOTH */
}

int CombatMoveInfoView()
{
    return (combat_debug_flags() & COMBAT_FRAMES) ? s_hud_side + 1 : 0;
}
void CombatMoveInfoSetView(int view)
{
    unsigned flags = combat_debug_stored_flags();
    if (view >= kMoveInfoViewCount) view = 1;
    if (view <= 0) {
        flags &= ~COMBAT_FRAMES;
        CombatMoveHudResetView();
    } else {
        if (!(flags & COMBAT_FRAMES) || s_hud_side != view - 1) CombatMoveHudResetView();
        s_hud_side = view - 1;
        flags |= COMBAT_FRAMES;
    }
    combat_debug_set_flags(flags);
}
const char *const *CombatMoveInfoViewNames() { return kMoveInfoViews; }
int CombatMoveInfoViewCount() { return kMoveInfoViewCount; }

bool CombatMoveHudHasPages() { return kSkillInfoPages; }
void CombatMoveHudToggleLock() { if (kSkillInfoPages) s_hud_unlocked = !s_hud_unlocked; }
bool CombatMoveHudUnlocked() { return s_hud_unlocked; }
void CombatMoveHudStepPage(int delta)
{
    if (!kSkillInfoPages) return;
    int p = (s_hud_page + delta) % 3;
    if (p < 0) p += 3;
    s_hud_page = p;
}
void CombatMoveHudResetView()
{
    s_hud_page = 0;
    s_hud_unlocked = false;
}

/* rollback.414: one hitbox / hurtbox at a time (Debug menu) */
static int s_vol_pick[2] = { -1, -1 };   /* [attack] */
static int vol_slots(int attack) { return attack ? 15 : 16; }
int CombatVolumePick(int attack) { return s_vol_pick[attack ? 1 : 0]; }
void CombatVolumeSetPick(int attack, int pick)
{
    int n = 2 * vol_slots(attack);
    s_vol_pick[attack ? 1 : 0] = pick < -1 || pick >= n ? -1 : pick;
}
int CombatVolumeNames(int attack, const char **names, int max)
{
    static char labels[2][32][40];
    CombatSnapshot snap;
    int have = combat_debug_snapshot(&snap), per = vol_slots(attack), out = 0;
    attack = attack ? 1 : 0;
    if (max < 2) return 0;
    names[out++] = "Off";
    names[out++] = "All";
    for (int k = 0; k < 2 * per && out < max; ++k) {
        int side = k / per, slot = k % per;
        const char *what = attack ? "not active" : "none";
        if (have)
            for (unsigned i = 0; i < snap.count; ++i) {
                const CombatVolume &v = snap.volumes[i];
                if (v.attack == attack && v.side == side && v.slot == slot) {
                    what = v.cylinder ? "capsule" : "sphere";
                    break;
                }
            }
        snprintf(labels[attack][k], sizeof labels[attack][k], "P%d #%d %s", side + 1, slot, what);
        names[out++] = labels[attack][k];
    }
    return out;
}
static int s_cloth_pick = -1;
int ClothColliderPick() { return s_cloth_pick; }
void ClothColliderSetPick(int pick) { s_cloth_pick = pick < -1 ? -1 : pick; }
static const char *const kClothShape[8] = {
    "box", "box", "capsule", "sphere", "ellipsoid", "box (inside)", "capsule (inside)", "tapered capsule"
};
int ClothColliderNames(const char **names, int max)
{
    static ClothCollider list[CLOTH_DEBUG_MAX];
    static char labels[CLOTH_DEBUG_MAX][72];
    float matrix[16];
    int n = 0, out = 0;
    if (max < 2) return 0;
    names[out++] = "Off";
    names[out++] = "All";
    if (combat_debug_flags() & COMBAT_CLOTH) n = cloth_debug_snapshot(list, CLOTH_DEBUG_MAX, matrix);
    for (int i = 0; i < n && out < max; ++i) {
        const ClothCollider &c = list[i];
        char bone[12];
        if (c.bone == 0xFF) snprintf(bone, sizeof bone, "world");
        else snprintf(bone, sizeof bone, "bone %u", c.bone);
        char owner[24];
        if (c.shared) snprintf(owner, sizeof owner, "%s %u +%u", c.kind ? "grid" : "chain", c.index, c.shared);
        else snprintf(owner, sizeof owner, "%s %u", c.kind ? "grid" : "chain", c.index);
        snprintf(labels[i], sizeof labels[i], "P%u #%d %s, %s, %s", c.player + 1u, i,
                 c.shape < 8 ? kClothShape[c.shape] : "?", bone, owner);
        names[out++] = labels[i];
    }
    return out;
}

namespace {
struct View {
    const float *matrix;
    ImDrawList *draw;
    float x, y, w, h;
    void line(const float a[3], const float b[3], ImU32 color) const {
        float p[4];
        if (!combat_debug_project_line(matrix, a, b, p)) return;
        draw->AddLine(ImVec2(x+(p[0]+1)*w*.5f, y+(1-p[1])*h*.5f),
                      ImVec2(x+(p[2]+1)*w*.5f, y+(1-p[3])*h*.5f), color, 1.5f);
    }
    void triangle(const float a[3], const float b[3], const float c[3], ImU32 color) const {
        float polygon[12][4], clipped[12][4];
        const float *vertices[3] = {a,b,c};
        int count = 3;
        for (int i=0; i<3; ++i) {
            for (int j=0; j<4; ++j) {
                polygon[i][j] = vertices[i][0]*matrix[j] + vertices[i][1]*matrix[4+j]
                    + vertices[i][2]*matrix[8+j] + matrix[12+j];
                if (!std::isfinite(polygon[i][j])) return;
            }
        }
        // Clip surfaces before division so flying through a hitbox cannot
        // produce inverted or enormous triangles at the near plane.
        for (int plane=0; plane<7 && count; ++plane) {
            auto distance = [plane](const float *p) {
                switch (plane) {
                case 0: return p[3]-.0001f;
                case 1: return p[2];
                case 2: return p[3]-p[2];
                case 3: return p[3]+p[0];
                case 4: return p[3]-p[0];
                case 5: return p[3]+p[1];
                default: return p[3]-p[1];
                }
            };
            int next = 0;
            for (int i=0; i<count; ++i) {
                const float *p=polygon[i], *q=polygon[(i+1)%count];
                float dp=distance(p), dq=distance(q);
                if (dp >= 0) {
                    for (int j=0; j<4; ++j) clipped[next][j]=p[j];
                    ++next;
                }
                if ((dp < 0) != (dq < 0)) {
                    float t=dp/(dp-dq);
                    for (int j=0; j<4; ++j) clipped[next][j]=p[j]+t*(q[j]-p[j]);
                    ++next;
                }
            }
            count=next;
            for (int i=0; i<count; ++i)
                for (int j=0; j<4; ++j) polygon[i][j]=clipped[i][j];
        }
        if (count < 3) return;
        ImVec2 points[12];
        for (int i=0; i<count; ++i)
            points[i]=ImVec2(x+(polygon[i][0]/polygon[i][3]+1)*w*.5f,
                            y+(1-polygon[i][1]/polygon[i][3])*h*.5f);
        draw->AddConvexPolyFilled(points,count,color);
    }
};
void solid_sphere(const View &view, const CombatVolume &v, ImU32 color)
{
    constexpr int slices=24, rings=12;
    float points[rings+1][slices][3];
    for (int i=0; i<=rings; ++i) {
        float latitude=i*3.14159265359f/rings;
        for (int j=0; j<slices; ++j) {
            float longitude=j*6.28318530718f/slices;
            points[i][j][0]=v.a[0]+v.radius*std::sin(latitude)*std::cos(longitude);
            points[i][j][1]=v.a[1]+v.radius*std::cos(latitude);
            points[i][j][2]=v.a[2]+v.radius*std::sin(latitude)*std::sin(longitude);
        }
    }
    // Both surfaces contribute a light tint; no mesh-edge antialiasing,
    // which would leave dark seams between the translucent triangles.
    ImDrawListFlags old_flags=view.draw->Flags;
    view.draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    color=(color & ~IM_COL32_A_MASK) | (80u << IM_COL32_A_SHIFT);
    for (int i=0; i<rings; ++i) for (int j=0; j<slices; ++j) {
        int next=(j+1)%slices;
        if (i) view.triangle(points[i][j],points[i+1][j],points[i][next],color);
        if (i+1<rings) view.triangle(points[i][next],points[i+1][j],points[i+1][next],color);
    }
    view.draw->Flags=old_flags;
}
void circle(const View &view, const float center[3], const float u[3],
            const float v[3], float radius, ImU32 color)
{
    float previous[3];
    for (int j=0; j<3; ++j) previous[j] = center[j] + radius*u[j];
    for (int i=1; i<=24; ++i) {
        float angle = i*(6.28318530718f/24), next[3];
        for (int j=0; j<3; ++j)
            next[j] = center[j] + radius*(u[j]*std::cos(angle) + v[j]*std::sin(angle));
        view.line(previous, next, color);
        for (int j=0; j<3; ++j) previous[j] = next[j];
    }
}
void shape(const View &view, const CombatVolume &v, ImU32 force = 0)
{
    ImU32 color = v.attack ? (v.side ? IM_COL32(255,85,170,240) : IM_COL32(255,70,55,240))
                          : (v.side ? IM_COL32(60,210,255,185) : IM_COL32(60,255,125,185));
    if (v.spent) color = IM_COL32(255,190,55,200);
    if (force) color = force;
    if (v.attack && !v.cylinder) {
        solid_sphere(view,v,color);
        return;
    }
    if (!v.cylinder) {
        const float axes[3][3] = {{1,0,0},{0,1,0},{0,0,1}};
        for (int i=0; i<3; ++i) circle(view, v.a, axes[i], axes[(i+1)%3], v.radius, color);
        return;
    }
    float d[3], u[3], w[3];
    float length = 0;
    for (int j=0; j<3; ++j) { d[j]=v.b[j]-v.a[j]; length+=d[j]*d[j]; }
    if (length < 1e-10f) return;
    length = std::sqrt(length);
    for (float &x : d) x /= length;
    // Cross with the least parallel of world up and world right.
    if (std::fabs(d[1]) < .9f) { u[0]=-d[2]; u[1]=0; u[2]=d[0]; }
    else { u[0]=0; u[1]=d[2]; u[2]=-d[1]; }
    length=std::sqrt(u[0]*u[0]+u[1]*u[1]+u[2]*u[2]);
    for (float &x : u) x /= length;
    w[0]=d[1]*u[2]-d[2]*u[1]; w[1]=d[2]*u[0]-d[0]*u[2]; w[2]=d[0]*u[1]-d[1]*u[0];
    circle(view, v.a, u, w, v.radius, color);
    circle(view, v.b, u, w, v.radius, color);
    for (int i=0; i<8; ++i) {
        float a[3], b[3], angle=i*6.28318530718f/8;
        for (int j=0; j<3; ++j) {
            float offset=v.radius*(u[j]*std::cos(angle)+w[j]*std::sin(angle));
            a[j]=v.a[j]+offset; b[j]=v.b[j]+offset;
        }
        view.line(a,b,color);
    }
}
/* 1.0.4: cloth colliders. Parameters are in the bone's space (row
 * vectors, p' = p * m); see sub_0003C4E0's shape table. */
void cloth_point(const ClothCollider &c, const float l[3], float o[3])
{
    for (int j=0; j<3; ++j) o[j] = l[0]*c.m[j] + l[1]*c.m[4+j] + l[2]*c.m[8+j] + c.m[12+j];
}
void cloth_line(const View &view, const ClothCollider &c, const float a[3],
                const float b[3], ImU32 color)
{
    float wa[3], wb[3];
    cloth_point(c,a,wa); cloth_point(c,b,wb);
    view.line(wa,wb,color);
}
/* A ring of radius r around axis `axis` at height h, centered at (c0, c1)
 * in the other two axes, with radii r0/r1 so ellipses work too. */
void cloth_ring(const View &view, const ClothCollider &c, int axis, float h,
                const float center[3], float r0, float r1, ImU32 color)
{
    int a0 = (axis+1)%3, a1 = (axis+2)%3;
    float prev[3], cur[3];
    for (int i=0; i<=24; ++i) {
        float t = i*(6.28318530718f/24);
        cur[axis] = h;
        cur[a0] = center[a0] + r0*std::cos(t);
        cur[a1] = center[a1] + r1*std::sin(t);
        if (i) cloth_line(view,c,prev,cur,color);
        for (int j=0; j<3; ++j) prev[j]=cur[j];
    }
}
/* Half-circle arcs closing a capsule's end: the handlers measure past an
 * end from the end's center, so the ends are hemispheres. */
void cloth_cap(const View &view, const ClothCollider &c, int axis,
               const float center[3], float h, float r, float dir, ImU32 color)
{
    for (int k=0; k<2; ++k) {
        int across = (axis+1+k)%3, other = (axis+2-k)%3;
        float prev[3], cur[3];
        for (int i=0; i<=12; ++i) {
            float t = i*(3.14159265359f/12);
            cur[axis] = h + dir*r*std::sin(t);
            cur[across] = center[across] + r*std::cos(t);
            cur[other] = center[other];
            if (i) cloth_line(view,c,prev,cur,color);
            for (int j=0; j<3; ++j) prev[j]=cur[j];
        }
    }
}
void cloth_tube(const View &view, const ClothCollider &c, int axis,
                const float center[3], float h0, float h1, float r0, float r1, ImU32 color)
{
    int a0 = (axis+1)%3, a1 = (axis+2)%3;
    cloth_ring(view,c,axis,h0,center,r0,r0,color);
    cloth_ring(view,c,axis,h1,center,r1,r1,color);
    cloth_cap(view,c,axis,center,h0,r0,h0 <= h1 ? -1.f : 1.f,color);
    cloth_cap(view,c,axis,center,h1,r1,h0 <= h1 ? 1.f : -1.f,color);
    for (int i=0; i<8; ++i) {
        float t=i*6.28318530718f/8, a[3], b[3];
        a[axis]=h0; b[axis]=h1;
        a[a0]=center[a0]+r0*std::cos(t); a[a1]=center[a1]+r0*std::sin(t);
        b[a0]=center[a0]+r1*std::cos(t); b[a1]=center[a1]+r1*std::sin(t);
        cloth_line(view,c,a,b,color);
    }
}
void cloth_box(const View &view, const ClothCollider &c, const float lo[3],
               const float hi[3], ImU32 color)
{
    float v[8][3];
    for (int i=0; i<8; ++i)
        for (int j=0; j<3; ++j) v[i][j] = (i>>j)&1 ? hi[j] : lo[j];
    for (int i=0; i<8; ++i)
        for (int j=0; j<3; ++j)
            if (!((i>>j)&1)) cloth_line(view,c,v[i],v[i|(1<<j)],color);
}
void cloth_shape(const View &view, const ClothCollider &c, bool picked = false)
{
    ImU32 color = picked ? IM_COL32(255,255,255,255)
                : c.player & 1 ? IM_COL32(255,150,40,210) : IM_COL32(255,235,60,210);
    const float *p = c.p;
    for (int i=0; i<6; ++i) if (!std::isfinite(p[i])) return;
    switch (c.shape) {
    case 0: {   /* box, two corners */
        float lo[3], hi[3];
        for (int j=0; j<3; ++j) { lo[j]=std::fmin(p[j],p[3+j]); hi[j]=std::fmax(p[j],p[3+j]); }
        cloth_box(view,c,lo,hi,color);
        break; }
    case 1: case 5: {   /* box, x/y/z ranges (1 pushes out, 5 keeps in) */
        float lo[3] = {p[0],p[2],p[4]}, hi[3] = {p[1],p[3],p[5]};
        cloth_box(view,c,lo,hi,c.shape==5 && !picked ? IM_COL32(120,200,255,200) : color);
        break; }
    case 2: case 6: {   /* cylinder along axis p0 (6 keeps in) */
        int axis = (int)p[0];
        if (axis < 0 || axis > 2) break;
        float center[3] = {0,0,0};
        /* the other two axes, in the handler's order */
        if (axis==0) { center[2]=p[1]; center[1]=p[2]; }
        else if (axis==1) { center[0]=p[1]; center[2]=p[2]; }
        else { center[0]=p[1]; center[1]=p[2]; }
        cloth_tube(view,c,axis,center,p[4],p[5],p[3],p[3],
                   c.shape==6 && !picked ? IM_COL32(120,200,255,200) : color);
        break; }
    case 3: {   /* sphere */
        float center[3] = {p[0],p[1],p[2]};
        for (int axis=0; axis<3; ++axis)
            cloth_ring(view,c,axis,center[axis],center,p[3],p[3],color);
        break; }
    case 4: {   /* ellipsoid */
        float center[3] = {p[0],p[1],p[2]}, r[3] = {p[3],p[4],p[5]};
        for (int axis=0; axis<3; ++axis)
            cloth_ring(view,c,axis,center[axis],center,r[(axis+1)%3],r[(axis+2)%3],color);
        break; }
    case 7: {   /* tapered cylinder along z */
        float center[3] = {p[0],p[1],0};
        cloth_tube(view,c,2,center,p[4],p[5],p[2],p[3],color);
        break; }
    }
}
void cloth_center(const ClothCollider &c, float out[3])
{
    const float *p = c.p;
    float l[3] = {0,0,0};
    switch (c.shape) {
    case 0: for (int j=0;j<3;++j) l[j]=(p[j]+p[3+j])*.5f; break;
    case 1: case 5: l[0]=(p[0]+p[1])*.5f; l[1]=(p[2]+p[3])*.5f; l[2]=(p[4]+p[5])*.5f; break;
    case 2: case 6: {
        int axis=(int)p[0];
        if (axis==0) { l[0]=(p[4]+p[5])*.5f; l[2]=p[1]; l[1]=p[2]; }
        else if (axis==1) { l[1]=(p[4]+p[5])*.5f; l[0]=p[1]; l[2]=p[2]; }
        else { l[2]=(p[4]+p[5])*.5f; l[0]=p[1]; l[1]=p[2]; }
        break; }
    case 7: l[0]=p[0]; l[1]=p[1]; l[2]=(p[4]+p[5])*.5f; break;
    default: l[0]=p[0]; l[1]=p[1]; l[2]=p[2]; break;
    }
    cloth_point(c,l,out);
}
void draw_cloth_colliders()
{
    static ClothCollider colliders[CLOTH_DEBUG_MAX];
    float matrix[16];
    int n = cloth_debug_snapshot(colliders, CLOTH_DEBUG_MAX, matrix);
    if (n <= 0) return;
    ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 0 || display.y <= 0) return;
    float aspect = video_display_aspect(video_get_aspect());
    float w = display.x, h = display.y;
    if (w/h > aspect) w=h*aspect; else h=w/aspect;
    View view = {matrix, ImGui::GetBackgroundDrawList(),
        std::floor((display.x-w)*.5f), std::floor((display.y-h)*.5f), w, h};
    view.draw->PushClipRect(ImVec2(view.x,view.y), ImVec2(view.x+w,view.y+h), true);
    int pick = s_cloth_pick < n ? s_cloth_pick : -1;
    if (pick < 0) {
        for (int i=0; i<n; ++i) cloth_shape(view, colliders[i]);
    } else {
        const ClothCollider &c = colliders[pick];
        cloth_shape(view, c, true);
        float center[3], p[4];
        cloth_center(c, center);
        if (combat_debug_project_line(matrix, center, center, p)) {
            char label[72];
            snprintf(label, sizeof label, "P%u #%d %s (%s %u%s)", c.player + 1u, pick,
                     c.shape < 8 ? kClothShape[c.shape] : "?", c.kind ? "grid" : "chain", c.index,
                     c.shared ? " and more" : "");
            ImVec2 at(view.x+(p[0]+1)*w*.5f + 6, view.y+(1-p[1])*h*.5f - 6);
            view.draw->AddText(ImVec2(at.x+1, at.y+1), IM_COL32(0,0,0,220), label);
            view.draw->AddText(at, IM_COL32(255,255,255,255), label);
        }
    }
    view.draw->PopClipRect();
}
/* ── DOA5/6-style Skill Info + Frame Meter HUD ───────────────────
 * Visual design & frame-meter layout ported with permission from
 * NoRain211/doa2u-re (overlay_hud_frame_data.cpp / overlay_hud_draw.cpp). */
constexpr ImU32 kHudWhite = IM_COL32(245, 248, 252, 255);
constexpr ImU32 kHudDim   = IM_COL32(150, 160, 174, 210);
constexpr ImU32 kHudAmber = IM_COL32(255, 198, 72, 255);
constexpr ImU32 kHudCyan  = IM_COL32(96, 222, 245, 255);
constexpr ImU32 kHudPlus  = IM_COL32(82, 184, 255, 255);
constexpr ImU32 kHudMinus = IM_COL32(255, 92, 104, 255);
constexpr ImU32 kHudGreen = IM_COL32(88, 222, 122, 255);
constexpr ImU32 kHudKnd  = IM_COL32(198, 138, 255, 255);
constexpr ImU32 kHudKeyBg = IM_COL32(255, 255, 255, 22);

float hudSafeClamp(float v, float lo, float hi)
{
    if (lo > hi) return hi;
    return v < lo ? lo : (v > hi ? hi : v);
}
void hudFillVGrad(ImDrawList *dl, float x0, float y0, float x1, float y1, ImU32 top, ImU32 bot)
{
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), top, top, bot, bot);
}
void hudFadedHLine(ImDrawList *dl, float x0, float x1, float y, float thick,
    ImU32 mid_col, ImU32 edge_col, float fade_frac)
{
    const float w = x1 - x0;
    if (w <= 0.0f) return;
    const float fw = w * hudSafeClamp(fade_frac, 0.0f, 0.45f);
    const float y1 = y + thick;
    if (fw > 0.5f) {
        dl->AddRectFilledMultiColor(ImVec2(x0, y), ImVec2(x0 + fw, y1), edge_col, mid_col, mid_col, edge_col);
        dl->AddRectFilled(ImVec2(x0 + fw, y), ImVec2(x1 - fw, y1), mid_col);
        dl->AddRectFilledMultiColor(ImVec2(x1 - fw, y), ImVec2(x1, y1), mid_col, edge_col, edge_col, mid_col);
    } else {
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y1), mid_col);
    }
}
void hudFadedVLine(ImDrawList *dl, float x, float y0, float y1, float thick,
    ImU32 mid_col, ImU32 edge_col)
{
    const float h = y1 - y0;
    if (h <= 0.0f) return;
    const float fh = h * 0.18f;
    const float x1 = x + thick;
    dl->AddRectFilledMultiColor(ImVec2(x, y0), ImVec2(x1, y0 + fh), edge_col, edge_col, mid_col, mid_col);
    dl->AddRectFilled(ImVec2(x, y0 + fh), ImVec2(x1, y1 - fh), mid_col);
    dl->AddRectFilledMultiColor(ImVec2(x, y1 - fh), ImVec2(x1, y1), mid_col, mid_col, edge_col, edge_col);
}
float hudFitFontSize(ImFont *font, float base_size, float min_ratio,
    float max_width, const char *text, ImVec2 *out_size)
{
    ImVec2 sz = font->CalcTextSizeA(base_size, FLT_MAX, 0.0f, text);
    float fit = base_size;
    if (sz.x > max_width && max_width > 0.0f) {
        fit = std::max(base_size * min_ratio, base_size * (max_width / sz.x));
        sz = font->CalcTextSizeA(fit, FLT_MAX, 0.0f, text);
    }
    if (out_size) *out_size = sz;
    return fit;
}
void hudShadowText(ImDrawList *dl, ImFont *font, float font_size, ImVec2 pos,
    ImU32 col, const char *text, float scale)
{
    const float off = std::max(1.0f, 1.2f * scale);
    const ImU32 shadow = IM_COL32(0, 0, 0, (col >> 24) * 190 / 255);
    dl->AddText(font, font_size, ImVec2(pos.x + off, pos.y + off), shadow, text);
    dl->AddText(font, font_size, pos, col, text);
}
void hudFittedText(ImDrawList *dl, ImFont *font, float font_size, float row_mid_y,
    float x, float max_width, ImU32 col, const char *text, float scale)
{
    if (!text || !*text || max_width <= 4.0f) return;
    ImVec2 sz{};
    const float fit = hudFitFontSize(font, font_size, 0.78f, max_width, text, &sz);
    if (sz.x <= max_width + 0.5f) {
        hudShadowText(dl, font, fit, ImVec2(x, row_mid_y - sz.y * 0.5f), col, text, scale);
        return;
    }
    const float min_sz = font_size * 0.78f;
    char buf[96];
    const size_t len = std::strlen(text);
    size_t keep = std::min(len, sizeof(buf) - 4u);
    while (keep > 0u) {
        std::memcpy(buf, text, keep);
        std::memcpy(buf + keep, "...", 4u);
        sz = font->CalcTextSizeA(min_sz, FLT_MAX, 0.0f, buf);
        if (sz.x <= max_width) break;
        --keep;
    }
    if (keep == 0u) {
        std::snprintf(buf, sizeof(buf), "...");
        sz = font->CalcTextSizeA(min_sz, FLT_MAX, 0.0f, buf);
    }
    hudShadowText(dl, font, min_sz, ImVec2(x, row_mid_y - sz.y * 0.5f), col, buf, scale);
}
void hudPill(ImDrawList *dl, ImFont *font, float font_size, ImVec2 pos,
    const char *label, float s, ImU32 bg_col, ImU32 border_col, ImU32 text_col,
    float pad_x, float pad_y, float rounding, float *out_width = nullptr)
{
    const ImVec2 sz = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, label);
    const float px = pad_x * s, py = pad_y * s;
    const float w = sz.x + px * 2.0f, h = sz.y + py * 2.0f, r = rounding * s;
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg_col, r);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), border_col, r, 0, std::max(1.0f, 1.0f * s));
    dl->AddText(font, font_size, ImVec2(pos.x + px, pos.y + py), text_col, label);
    if (out_width) *out_width = w;
}
void hudDrawLockIcon(ImDrawList *dl, ImVec2 center, float s, bool locked, ImU32 col)
{
    const float bw = 9.0f * s, bh = 7.0f * s;
    const float bx0 = center.x - bw * 0.5f, by0 = center.y - bh * 0.25f;
    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bw, by0 + bh), col, 1.5f * s);
    dl->AddCircleFilled(ImVec2(center.x, by0 + bh * 0.48f), std::max(1.0f, 1.3f * s), IM_COL32(18, 22, 28, 240));
    const float r = 3.1f * s, stroke = std::max(1.2f, 1.5f * s);
    const float sx = locked ? center.x : center.x - 1.2f * s;
    const float sy = by0 - (locked ? 0.5f * s : 2.2f * s);
    dl->PathClear();
    dl->PathArcTo(ImVec2(sx, sy - r * 0.4f), r, 3.1415926f, 6.2831852f, 10);
    dl->PathStroke(col, ImDrawFlags_None, stroke);
    dl->AddLine(ImVec2(sx - r, sy - r * 0.4f), ImVec2(sx - r, by0 + 0.5f * s), col, stroke);
    if (locked)
        dl->AddLine(ImVec2(sx + r, sy - r * 0.4f), ImVec2(sx + r, by0 + 0.5f * s), col, stroke);
}
const char *hudStatusName(unsigned char status)
{
    switch (status) {
    case COMBAT_STATUS_CROUCHING:     return "CROUCHING";
    case COMBAT_STATUS_AIRBORNE:      return "AIRBORNE";
    case COMBAT_STATUS_DOWNED:        return "DOWNED";
    case COMBAT_STATUS_GUARDING:      return "GUARDING";
    case COMBAT_STATUS_HIT_STUN:      return "HIT STUN";
    case COMBAT_STATUS_CRITICAL_STUN: return "CRITICAL STUN";
    case COMBAT_STATUS_THROWN:        return "BEING THROWN";
    case COMBAT_STATUS_HELD:          return "BEING HELD";
    case COMBAT_STATUS_THROW:         return "THROW";
    case COMBAT_STATUS_HOLD:          return "HOLD";
    default:                          return "STANDING";
    }
}
static void hudFormatSegments(const CombatMoveSegment *segs, unsigned count, char *buf, size_t size)
{
    size_t pos = 0u;
    buf[0] = 0;
    const unsigned n = count < COMBAT_MOVE_MAX_SEGMENTS ? count : COMBAT_MOVE_MAX_SEGMENTS;
    for (unsigned i = 0u; i < n && pos + 1u < size; ++i) {
        int written = 0;
        if (segs[i].kind == COMBAT_SEG_ACTIVE)
            written = std::snprintf(buf + pos, size - pos, "(%u)", segs[i].frames);
        else
            written = std::snprintf(buf + pos, size - pos, "%u", segs[i].frames);
        if (written > 0) pos += static_cast<size_t>(written);
    }
    if (pos == 0u) std::snprintf(buf, size, "--");
}
/* Whole string: every move chained without returning to neutral. */
void hudFormatFrameTriple(const CombatMoveInfo &info, char *buf, size_t size)
{
    if (!info.valid) {
        std::snprintf(buf, size, "--");
        return;
    }
    if (info.seg_count == 0u) {
        std::snprintf(buf, size, "%u(%u)%u", info.startup, info.active, info.recovery);
        return;
    }
    hudFormatSegments(info.segs, info.seg_count, buf, size);
}
/* The last/current move ID on its own. */
void hudFormatMoveFrames(const CombatMoveInfo &info, char *buf, size_t size)
{
    if (!info.valid || info.move_seg_count == 0u) {
        std::snprintf(buf, size, "--");
        return;
    }
    hudFormatSegments(info.move_segs, info.move_seg_count, buf, size);
}
void hudFormatMoveType(const CombatMoveInfo &info, char *buf, size_t size)
{
    if (!info.valid || info.move_kind == COMBAT_MOVE_KIND_NONE ||
        info.move_kind == COMBAT_MOVE_KIND_OTHER) {
        std::snprintf(buf, size, "--");
        return;
    }
    static const char *const kCats[8] = {
        "HIGH P", "HIGH K", "MID P", "MID K", "LOW P", "LOW K", "HIGH", "LOW"
    };
    const char *cat = info.move_category < 8u ? kCats[info.move_category] : nullptr;
    const char *kind = nullptr;
    switch (info.move_kind) {
    /* 2.1.0.84 (Matt): a jump attack keeps its hold level as the category
     * and says so in the type, as DOA5's Move Details ("HIGH K / JUMP
     * ATTACK"); 2.1.0.85: "JUMP STRIKE", the word used everywhere else */
    case COMBAT_MOVE_KIND_STRIKE:      kind = info.move_jump ? "JUMP STRIKE" : "STRIKE"; break;
    case COMBAT_MOVE_KIND_THROW:       kind = "THROW"; break;
    case COMBAT_MOVE_KIND_CATCH_THROW: kind = "CATCH THROW"; break;
    case COMBAT_MOVE_KIND_HOLD:        kind = "HOLD"; break;
    case COMBAT_MOVE_KIND_DOWN_ATTACK: kind = "DOWN ATK"; break;
    default: break;
    }
    size_t pos = 0u;
    auto append = [&](const char *part) {
        if (!part || pos + 1u >= size) return;
        int n = std::snprintf(buf + pos, size - pos, "%s%s", pos > 0u ? " / " : "", part);
        if (n > 0) pos += static_cast<size_t>(n);
    };
    append(cat);
    append(kind);
    if (pos == 0u) std::snprintf(buf, size, "--");
}
void hudFormatCriticalTag(const CombatMoveInfo &info, char *buf, size_t size)
{
    if (!info.has_cr_advantage) {
        std::snprintf(buf, size, "CR");
        return;
    }
    const int adv = static_cast<int>(info.advantage);
    if (adv == 0) std::snprintf(buf, size, "CR(\xC2\xB1" "0)");
    else std::snprintf(buf, size, "CR(%+d)", adv);
}
void hudFormatAdvantage(const CombatMoveInfo &info, bool compact, char *buf, size_t size, ImU32 &col)
{
    /* 2.1.0.54 (Matt): numbers only. No "(ON HIT)" / "(ON GUARD)" (the
     * player saw which it was), and no KND / CR without a value. */
    (void)compact;
    col = kHudWhite;
    const bool numeric = info.valid &&
        (info.outcome == COMBAT_OUTCOME_HIT || info.outcome == COMBAT_OUTCOME_GUARD ||
         (info.outcome == COMBAT_OUTCOME_CRITICAL && info.has_cr_advantage));
    if (!numeric) {
        std::snprintf(buf, size, "--");
        col = kHudDim;
        return;
    }
    /* 2.1.0.56 (Matt): no CH / HCH tag either; critical stuns keep CR(+N). */
    if (info.outcome == COMBAT_OUTCOME_CRITICAL) {
        hudFormatCriticalTag(info, buf, size);
        col = kHudAmber;
        return;
    }
    /* 2.1.0.59 (Matt): white, except "safe" on guard. Ending standing: -5
     * aqua, -4 to +-0 blue; ending crouching: -3 aqua, -2 to +-0 blue.
     * Above 0 green. */
    col = kHudWhite;
    if (info.outcome == COMBAT_OUTCOME_GUARD) {
        const int adv = static_cast<int>(info.advantage);
        const int edge = info.ends_crouching ? -3 : -5;
        if (adv > 0) col = kHudGreen;
        else if (adv > edge) col = kHudPlus;
        else if (adv == edge) col = kHudCyan;
    }
    if (info.advantage == 0) std::snprintf(buf, size, "\xC2\xB1" "0");
    else std::snprintf(buf, size, "%+d", static_cast<int>(info.advantage));
}
ImU32 hudMeterColor(unsigned char phase)
{
    switch (static_cast<CombatMeterPhase>(phase)) {
    case COMBAT_METER_STARTUP:    return IM_COL32(56, 212, 108, 245);
    case COMBAT_METER_ACTIVE:     return IM_COL32(242, 68, 76, 245);
    case COMBAT_METER_RECOVERY:   return IM_COL32(58, 156, 255, 245);
    case COMBAT_METER_HIT_STUN:       return IM_COL32(246, 200, 56, 245);
    case COMBAT_METER_UNHOLDABLE_STUN:return IM_COL32(236, 118, 24, 245);
    case COMBAT_METER_GUARD_STUN:     return IM_COL32(48, 212, 228, 245);
    case COMBAT_METER_KNOCKDOWN:  return IM_COL32(170, 102, 240, 245);
    case COMBAT_METER_KNOCKDOWN_GROUND: return IM_COL32(216, 184, 255, 245);
    case COMBAT_METER_GRAB:       return IM_COL32(214, 62, 162, 245);
    case COMBAT_METER_GRAB_WINDOW:
    case COMBAT_METER_GRAB_ESCAPE:return IM_COL32(255, 176, 228, 250);
    default:                      return IM_COL32(82, 92, 108, 140);
    }
}
void drawSkillInfoAndMeter(const View &view, const CombatSnapshot &snap, bool show_panel, bool show_meter)
{
    if (snap.hide_move_hud || free_camera_enabled()) return;

    /* Keyboard fallback controls (when menu is closed): F5 toggles Lock/Unlock,
     * Left/Right switches pages while unlocked, F4 (without Alt) cycles page. */
    ImGuiIO &io = ImGui::GetIO();
    if (kSkillInfoPages && show_panel && !io.WantCaptureKeyboard) {
        if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) CombatMoveHudToggleLock();
        if (!io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_F4, false)) CombatMoveHudStepPage(+1);
        if (s_hud_unlocked) {
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false)) CombatMoveHudStepPage(-1);
            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false)) CombatMoveHudStepPage(+1);
        }
    }

    ImFont *f_title = nullptr, *f_label = nullptr, *f_text = nullptr, *f_head = nullptr;
    pm::Fonts(&f_title, &f_label, &f_text, &f_head);
    ImFont *f_fallback = ImGui::GetFont();
    ImFont *f_header = f_title ? f_title : (f_head ? f_head : f_fallback);
    ImFont *f_body   = f_label ? f_label : (f_text ? f_text : f_fallback);
    ImFont *f_small  = f_text  ? f_text  : f_body;

    ImDrawList *dl = view.draw;
    const float pic_x0 = view.x, pic_y0 = view.y, pic_w = view.w, pic_h = view.h;
    const float max_hud_w = pic_h * (16.0f / 9.0f);
    const float hud_w = pic_w > max_hud_w + 1.0f ? max_hud_w : pic_w;
    const float hud_x0 = std::floor(pic_x0 + (pic_w - hud_w) * 0.5f);
    const float s = pic_h / 720.0f;

    const float skill_w = hudSafeClamp(hud_w * 0.78f,
        std::min(260.0f * s, hud_w - 8.0f), std::max(1.0f, hud_w - 12.0f * s));
    const float fs = std::min(s, skill_w / 920.0f);
    const float x0 = std::floor(hud_x0 + (hud_w - skill_w) * 0.5f);
    const float x1 = x0 + skill_w;
    /* Sized for 5 rows; the single-side pages use 4 and shrink from the top. */
    const float skill_h5 = std::min(pic_h * (82.0f / 480.0f),
        std::max(pic_h * (72.0f / 480.0f), 126.0f * fs));
    const int rows = s_hud_side == 2 ? 5 : 4;
    const bool blank_page = s_hud_page != 0;   /* pages 2/3 and 3/3: same size, empty for now */
    const float header_h  = skill_h5 * 0.19f;
    const float body_pad_y = skill_h5 * 0.025f;
    const float row_h = (skill_h5 - header_h - body_pad_y * 2.0f) / 5.0f;
    const float skill_h = header_h + body_pad_y * 2.0f + row_h * static_cast<float>(rows);
    const float skill_y1 = std::min(pic_y0 + pic_h - 4.0f * s, pic_y0 + pic_h * (422.0f / 480.0f));
    const float skill_y0 = std::max(pic_y0 + 4.0f * s, skill_y1 - skill_h);

    const float body_sz   = std::max(10.0f, 16.0f * fs);
    const float header_sz = std::max(11.0f, 17.0f * fs);
    const float small_sz  = std::max(8.0f, 11.0f * fs);

    if (show_panel) {
    /* ── Skill Info Panel (bottom-docked) ── */
    hudFillVGrad(dl, x0, skill_y0, x1, skill_y0 + header_h,
        IM_COL32(12, 15, 20, 224), IM_COL32(20, 24, 30, 228));
    hudFillVGrad(dl, x0, skill_y0 + header_h, x1, skill_y1,
        IM_COL32(26, 31, 39, 198), IM_COL32(16, 20, 26, 212));
    hudFadedHLine(dl, x0, x1, skill_y0, std::max(1.0f, 1.2f * s),
        IM_COL32(235, 242, 250, 75), IM_COL32(235, 242, 250, 12), 0.10f);
    hudFadedHLine(dl, x0, x1, skill_y0 + header_h - 1.0f, std::max(1.0f, 1.4f * s),
        IM_COL32(235, 242, 250, 145), IM_COL32(235, 242, 250, 18), 0.08f);
    hudFadedHLine(dl, x0, x1, skill_y1 - 1.0f, std::max(1.0f, 1.2f * s),
        IM_COL32(235, 242, 250, 70), IM_COL32(235, 242, 250, 10), 0.10f);

    const float hdr_mid_y = skill_y0 + header_h * 0.5f;
    const char *title = s_hud_side == 1 ? "SKILL INFO (RIGHT SIDE)"
        : s_hud_side == 2 ? "SKILL INFO (BOTH SIDES)" : "SKILL INFO (LEFT SIDE)";
    const ImVec2 title_sz = f_header->CalcTextSizeA(header_sz, FLT_MAX, 0.0f, title);
    const float title_x = x0 + (skill_w - title_sz.x) * 0.5f;
    hudShadowText(dl, f_header, header_sz,
        ImVec2(title_x, hdr_mid_y - title_sz.y * 0.50f), IM_COL32(246, 250, 255, 255), title, fs);
    if (kSkillInfoPages) {
    const bool locked = !s_hud_unlocked;
    const ImU32 lock_col = s_hud_unlocked ? kHudAmber : IM_COL32(228, 234, 242, 235);
    hudDrawLockIcon(dl, ImVec2(x0 + 13.0f * fs, hdr_mid_y), 0.84f * fs, locked, lock_col);
    float badge_w = 0.0f;
    const float key_sz = small_sz * 0.88f;
    hudPill(dl, f_small, key_sz,
        ImVec2(x0 + 22.0f * fs, hdr_mid_y - (key_sz + 2.4f * fs) * 0.5f),
        "R3", fs, kHudKeyBg,
        s_hud_unlocked ? IM_COL32(255, 200, 68, 175) : IM_COL32(215, 224, 236, 115),
        lock_col, 3.4f, 1.2f, 2.0f, &badge_w);

    const float lock_text_x = x0 + 27.0f * fs + badge_w;
    const float lock_avail = title_x - lock_text_x - 8.0f * fs;
    if (lock_avail > 18.0f * fs) {
        hudFittedText(dl, f_small, small_sz, hdr_mid_y, lock_text_x, lock_avail,
            lock_col, s_hud_unlocked ? "UNLOCKED  (< / > PAGE)" : "LOCKED", fs);
    }

    char page_buf[16];
    std::snprintf(page_buf, sizeof(page_buf), "%d / 3", s_hud_page + 1);
    const ImVec2 page_sz = f_header->CalcTextSizeA(header_sz * 0.92f, FLT_MAX, 0.0f, page_buf);
    const float page_x = x1 - 12.0f * fs - page_sz.x;
    hudShadowText(dl, f_header, header_sz * 0.92f,
        ImVec2(page_x, hdr_mid_y - page_sz.y * 0.50f),
        s_hud_unlocked ? kHudAmber : IM_COL32(242, 246, 252, 250), page_buf, fs);
    if (s_hud_unlocked) {
        const ImVec2 lr_sz = f_small->CalcTextSizeA(key_sz, FLT_MAX, 0.0f, "< / >");
        const float lr_x = page_x - lr_sz.x - 13.0f * fs;
        if (lr_x > title_x + title_sz.x + 8.0f * fs) {
            hudPill(dl, f_small, key_sz,
                ImVec2(lr_x, hdr_mid_y - (key_sz + 2.4f * fs) * 0.5f),
                "< / >", fs, kHudKeyBg, IM_COL32(255, 200, 68, 175), kHudAmber, 3.4f, 1.2f, 2.0f);
        }
    }
    }   /* kSkillInfoPages */

    const float body_y0 = skill_y0 + header_h + body_pad_y;
    const float mid_x = x0 + skill_w * 0.5f;
    const float col_pad = 10.0f * fs;
    const float half_w = skill_w * 0.5f;
    const float left_colon_x = x0 + half_w * 0.42f;
    const float right_colon_x = mid_x + half_w * 0.43f;
    const float val_gap = 5.0f * fs;

    if (!blank_page) {
    hudFadedVLine(dl, mid_x, body_y0 + 3.0f * s, body_y0 + row_h * static_cast<float>(rows) - 3.0f * s,
        std::max(1.0f, 1.2f * s), IM_COL32(215, 225, 238, 105), IM_COL32(215, 225, 238, 14));
    for (int r = 1; r < rows; ++r) {
        const float ly = body_y0 + row_h * static_cast<float>(r);
        hudFadedHLine(dl, x0 + 8.0f * s, mid_x - 8.0f * s, ly, std::max(1.0f, 1.0f * s),
            IM_COL32(210, 222, 235, 64), IM_COL32(210, 222, 235, 6), 0.20f);
        hudFadedHLine(dl, mid_x + 8.0f * s, x1 - 8.0f * s, ly, std::max(1.0f, 1.0f * s),
            IM_COL32(210, 222, 235, 64), IM_COL32(210, 222, 235, 6), 0.20f);
    }

    auto drawField = [&](bool right_col, int row, const char *label, const char *value, ImU32 val_col) {
        const float colon_x = right_col ? right_colon_x : left_colon_x;
        const float col_left = right_col ? (mid_x + col_pad) : (x0 + col_pad);
        const float col_right = right_col ? (x1 - col_pad) : (mid_x - col_pad);
        const float mid_y = body_y0 + row_h * (static_cast<float>(row) + 0.5f);
        ImVec2 lsz{};
        const float lbl_sz = hudFitFontSize(f_body, body_sz, 0.78f,
            std::max(4.0f, colon_x - col_left), label, &lsz);
        hudShadowText(dl, f_body, lbl_sz,
            ImVec2(std::max(col_left, colon_x - lsz.x), mid_y - lsz.y * 0.5f),
            IM_COL32(204, 212, 222, 235), label, fs);
        const float val_x = colon_x + val_gap;
        hudFittedText(dl, f_body, body_sz, mid_y, val_x,
            std::max(4.0f, col_right - val_x), val_col, value, fs);
    };

    if (s_hud_side == 2) {
        for (unsigned side = 0u; side < 2u; ++side) {
            const CombatMoveInfo &info = snap.move_info[side];
            const bool rc = (side == 1u);
            char frame_buf[48], adv_buf[48], dmg_buf[48], type_buf[64];
            ImU32 adv_col = kHudWhite;
            hudFormatFrameTriple(info, frame_buf, sizeof(frame_buf));
            hudFormatAdvantage(info, true, adv_buf, sizeof(adv_buf), adv_col);
            if (info.damage > 0u)
                std::snprintf(dmg_buf, sizeof(dmg_buf), "%u (%u%%)  /  C %u",
                    info.damage, info.damage_pct > 0u ? info.damage_pct : 100u, info.combo_damage);
            else
                std::snprintf(dmg_buf, sizeof(dmg_buf), "0  /  C %u", info.combo_damage);
            hudFormatMoveType(info, type_buf, sizeof(type_buf));

            drawField(rc, 0, side == 0u ? "P1 FRAME:" : "P2 FRAME:", frame_buf, info.valid ? kHudWhite : kHudDim);
            drawField(rc, 1, "ADVANTAGE:", adv_buf, adv_col);
            drawField(rc, 2, "DAMAGE:", dmg_buf, info.damage > 0u ? kHudWhite : kHudDim);
            drawField(rc, 3, "STATUS:", hudStatusName(info.status), kHudWhite);
            drawField(rc, 4, "TYPE:", type_buf,
                (info.valid && info.move_kind != COMBAT_MOVE_KIND_NONE && info.move_kind != COMBAT_MOVE_KIND_OTHER)
                    ? kHudWhite : kHudDim);
        }
    } else {
        const unsigned focused = (s_hud_side == 1) ? 1u : 0u;
        const CombatMoveInfo &info = snap.move_info[focused];
        char frame_buf[96], move_buf[96], total_buf[32], crit_buf[48], type_buf[64];
        char adv_buf[48];
        ImU32 adv_col = kHudWhite;

        const bool have_move = info.valid && info.move_seg_count > 0u;
        hudFormatFrameTriple(info, frame_buf, sizeof(frame_buf));
        hudFormatMoveFrames(info, move_buf, sizeof(move_buf));
        if (have_move && std::strcmp(move_buf, "--") != 0)
            std::snprintf(total_buf, sizeof(total_buf), "%uF", info.move_total_frames);
        else
            std::snprintf(total_buf, sizeof(total_buf), "--");
        std::snprintf(crit_buf, sizeof(crit_buf), "%u / %u", info.crit_damage, info.crit_limit);
        hudFormatMoveType(info, type_buf, sizeof(type_buf));
        hudFormatAdvantage(info, false, adv_buf, sizeof(adv_buf), adv_col);

        /*  MOVE FRAMES     | ADVANTAGE
         *  STRING FRAMES   | TOTAL FRAMES (current move)
         *  CRITICAL DAMAGE | STATUS
         *  TYPE            | FACING */
        drawField(false, 0, "MOVE FRAMES:", move_buf, info.valid ? kHudWhite : kHudDim);
        drawField(false, 1, "STRING FRAMES:", frame_buf, info.valid ? kHudWhite : kHudDim);
        drawField(false, 2, "CRITICAL DAMAGE:", crit_buf, info.crit_limit > 0u ? kHudAmber : kHudWhite);
        drawField(false, 3, "TYPE:", type_buf,
            (info.valid && info.move_kind != COMBAT_MOVE_KIND_NONE && info.move_kind != COMBAT_MOVE_KIND_OTHER)
                ? kHudWhite : kHudDim);

        drawField(true, 0, "ADVANTAGE:", adv_buf, adv_col);
        drawField(true, 1, "TOTAL FRAMES:", total_buf, have_move ? kHudWhite : kHudDim);
        drawField(true, 2, "STATUS:", hudStatusName(info.status), kHudWhite);
        drawField(true, 3, "FACING:", info.facing ? "BACK TURNED" : "FORWARD",
            info.facing ? kHudAmber : kHudWhite);
    }
    }   /* !blank_page */
    }

    /* ── 2-row Frame Meter (top-docked below DOA3 Sparring bar) ── */
    const CombatFrameMeter &meter = snap.meter;
    /* Drawn while the toggle is on, empty (grey cells) until there is
     * something to show: toggling it or closing the menu clears it. */
    if (!show_meter) return;

    /* Text sizes for the meter (larger than the old small_sz-based ones). */
    const float tag_sz = std::max(9.0f, 12.0f * fs);
    const float leg_sz = std::max(8.5f, 11.5f * fs);
    const float sum_sz = std::max(10.0f, 14.0f * fs);

    const float my0 = std::floor(pic_y0 + pic_h * (78.0f / 480.0f));
    const float meter_h = std::floor(std::min(pic_h * (34.0f / 480.0f),
        std::max(20.0f, skill_y0 - my0 - 8.0f * s)));
    if (my0 + meter_h > skill_y0 - 4.0f * s) return;
    const float my1 = my0 + meter_h;
    const float meter_pad_x = 8.0f * fs;
    const float meter_pad_y = std::floor(meter_h * 0.09f);
    /* 2.1.0.80 (Matt): taller rows (0.24, was 0.175) so the frame counts
     * read, as Street Fighter 6's taller-than-wide cells; the summary line
     * under them still fits. */
    const float cell_h = std::max(3.0f, std::floor(meter_h * 0.24f));
    const float row_gap = std::max(1.0f, std::floor(meter_h * 0.05f));

    hudFillVGrad(dl, x0, my0, x1, my1, IM_COL32(14, 18, 24, 210), IM_COL32(20, 24, 32, 218));
    hudFadedHLine(dl, x0, x1, my0, std::max(1.0f, 1.0f * s),
        IM_COL32(235, 242, 250, 72), IM_COL32(235, 242, 250, 10), 0.10f);
    hudFadedHLine(dl, x0, x1, my1 - 1.0f, std::max(1.0f, 1.0f * s),
        IM_COL32(235, 242, 250, 56), IM_COL32(235, 242, 250, 8), 0.10f);

    /* Whole-pixel cells: one integer step for every frame (a fractional step
     * rounded differently along the row and made the last cells uneven). */
    const float tag_w = std::ceil(f_small->CalcTextSizeA(tag_sz, FLT_MAX, 0.0f, "P2").x + 6.0f * fs);
    const float bars_area_x0 = x0 + meter_pad_x + tag_w;
    const float bars_area_w = std::max(20.0f, (x1 - meter_pad_x) - bars_area_x0);
    const float step = std::max(2.0f, std::floor(bars_area_w / static_cast<float>(COMBAT_METER_FRAMES)));
    const float cell_gap = step >= 5.0f ? 1.0f : 0.0f;
    const float cell_w = step - cell_gap;
    const float bars_w = step * static_cast<float>(COMBAT_METER_FRAMES) - cell_gap;
    const float bars_x0 = std::floor(bars_area_x0 + (bars_area_w - bars_w) * 0.5f);
    const float bars_y0 = my0 + meter_pad_y;

    auto tagText = [&](float row_y, ImU32 col, const char *t) {
        const ImVec2 tsz = f_small->CalcTextSizeA(tag_sz, FLT_MAX, 0.0f, t);
        hudShadowText(dl, f_small, tag_sz,
            ImVec2(x0 + meter_pad_x, row_y + (cell_h - tsz.y) * 0.5f), col, t, fs);
    };
    tagText(bars_y0, IM_COL32(96, 188, 255, 245), "P1");
    tagText(bars_y0 + cell_h + row_gap, IM_COL32(255, 110, 118, 245), "P2");

    for (unsigned side = 0u; side < 2u; ++side) {
        const float ry0 = bars_y0 + static_cast<float>(side) * (cell_h + row_gap);
        const float ry1 = ry0 + cell_h;
        for (unsigned i = 0u; i < COMBAT_METER_FRAMES; ++i) {
            const float cx0 = bars_x0 + static_cast<float>(i) * step;
            const ImU32 c = i < meter.length
                ? hudMeterColor(meter.phases[side][i])
                : IM_COL32(42, 48, 58, 96);
            dl->AddRectFilled(ImVec2(cx0, ry0), ImVec2(cx0 + cell_w, ry1), c);
        }
    }
    for (unsigned i = 10u; i < COMBAT_METER_FRAMES; i += 10u) {
        const float tx = bars_x0 + static_cast<float>(i) * step - cell_gap * 0.5f;
        dl->AddLine(ImVec2(tx, bars_y0 - 1.5f * s), ImVec2(tx, bars_y0 + cell_h * 2.0f + row_gap + 1.5f * s),
            IM_COL32(255, 255, 255, 42), std::max(1.0f, 1.0f * s));
    }

    /* 2.1.0.77 (Matt): each segment's frame count at its end, one digit per
     * cell, the last digit on the segment's last frame (10(2)13: "10" on
     * frames 9-10, "2" on 12, "13" on 24-25). A count never has more digits
     * than its segment has cells. Not on idle frames. 2.1.0.78 (Matt): a
     * segment partly scrolled off the left keeps its full count while its
     * digits still fit in the cells left (9 with 8 gone: "9" on its one
     * cell; 19 with 18 gone: nothing). Left out when the cells are too small
     * to read. 2.1.0.79 (Matt): white on every colour (was black or white
     * by the cell's brightness, which read as random). 2.1.0.80 (Matt): a
     * soft drop shadow instead of a black outline (which boxed the digits
     * in), and each digit stretched to the cell's height (tall, narrow
     * numerals: the cells are much narrower than they are tall). */
    const float dig_sz = std::floor(std::min(cell_h * 1.05f, cell_w / 0.62f));
    if (dig_sz >= 7.0f) {
        const float sh = std::max(1.0f, std::floor(dig_sz / 11.0f + 0.5f));   /* shadow radius, px */
        /* 2.1.0.81 (Matt): darker, plus a fainter second step further out.
         * 2.1.0.82 (Matt): centred (no offset): the shadow is drawn in a ring
         * of 8 directions around the digit, a darker ring at sh and a faint
         * one at 2*sh, so it spreads evenly on every side. The copies
         * overlap, so the alphas add up to near-black close to the digit. */
        const ImU32 sh_col = IM_COL32(0, 0, 0, 120), sh2_col = IM_COL32(0, 0, 0, 40),
            tc = IM_COL32(255, 255, 255, 255);
        static const float kRing[8][2] = {
            { 1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, -1.0f },
            { 0.7071f, 0.7071f }, { -0.7071f, 0.7071f }, { 0.7071f, -0.7071f }, { -0.7071f, -0.7071f }
        };
        /* One digit, its glyph quad stretched (vertically only) to fill
         * [y0, y1]: the vertices AddText just added, moved in place. */
        auto tallDigit = [&](float x, float y0, float y1, ImU32 col, const char *d) {
            const int v0 = dl->VtxBuffer.Size;
            dl->AddText(f_small, dig_sz, ImVec2(x, y0), col, d);
            const int v1 = dl->VtxBuffer.Size;
            if (v1 <= v0) return;
            float lo = FLT_MAX, hi = -FLT_MAX;
            for (int v = v0; v < v1; ++v) {
                lo = std::min(lo, dl->VtxBuffer[v].pos.y);
                hi = std::max(hi, dl->VtxBuffer[v].pos.y);
            }
            if (hi - lo < 1.0f) return;
            const float k = std::min(1.8f, std::max(0.8f, (y1 - y0) / (hi - lo)));
            const float mid = (y0 + y1) * 0.5f, old_mid = (lo + hi) * 0.5f;
            for (int v = v0; v < v1; ++v)
                dl->VtxBuffer[v].pos.y = mid + (dl->VtxBuffer[v].pos.y - old_mid) * k;
        };
        /* Pass 0 draws every shadow, pass 1 every digit, so a digit's shadow
         * never darkens its neighbour's white. */
        for (int pass = 0; pass < 2; ++pass)
        for (unsigned side = 0u; side < 2u; ++side) {
            const float ry0 = bars_y0 + static_cast<float>(side) * (cell_h + row_gap);
            for (unsigned i = 0u; i < meter.length;) {
                const unsigned char ph = meter.phases[side][i];
                unsigned j = i + 1u;
                while (j < meter.length && meter.phases[side][j] == ph) ++j;
                const unsigned gone = i == 0u ? meter.cut[side] : 0u;
                char num[12];
                const int nd = std::snprintf(num, sizeof(num), "%u", j - i + gone);
                /* 2.1.0.80 (Matt): only segments of kMinCount+ frames, as SF6
                 * (1-3 frames are easy to count by eye) */
                const unsigned kMinCount = 4u;
                if (ph != COMBAT_METER_IDLE && j - i + gone >= kMinCount &&
                    nd > 0 && static_cast<unsigned>(nd) <= j - i) {
                    for (int k = 0; k < nd; ++k) {
                        const char d[2] = { num[k], 0 };
                        const float cx0 = bars_x0 + static_cast<float>(j - static_cast<unsigned>(nd - k)) * step;
                        const ImVec2 tsz = f_small->CalcTextSizeA(dig_sz, FLT_MAX, 0.0f, d);
                        const float tx = std::floor(cx0 + (cell_w - tsz.x) * 0.5f);
                        const float ty0 = ry0 + cell_h * 0.08f, ty1 = ry0 + cell_h * 0.92f;   /* the digit's ink */
                        if (pass == 1) {
                            tallDigit(tx, ty0, ty1, tc, d);
                            continue;
                        }
                        for (const auto &o : kRing) {
                            const float ox = o[0] * sh * 2.0f, oy = o[1] * sh * 2.0f;
                            tallDigit(tx + ox, ty0 + oy, ty1 + oy, sh2_col, d);
                        }
                        for (const auto &o : kRing) {
                            const float ox = o[0] * sh, oy = o[1] * sh;
                            tallDigit(tx + ox, ty0 + oy, ty1 + oy, sh_col, d);
                        }
                    }
                }
                i = j;
            }
        }
    }

    const float sum_mid_y = (bars_y0 + cell_h * 2.0f + row_gap + my1) * 0.5f;
    static const struct { const char *name; CombatMeterPhase phase; } kLegend[] = {
        {"STR", COMBAT_METER_STARTUP}, {"ACT", COMBAT_METER_ACTIVE}, {"RCV", COMBAT_METER_RECOVERY},
        {"THR", COMBAT_METER_GRAB}, {"CMB", COMBAT_METER_GRAB_WINDOW},
        {"UNH", COMBAT_METER_UNHOLDABLE_STUN}, {"HIT", COMBAT_METER_HIT_STUN},
        {"GRD", COMBAT_METER_GUARD_STUN}, {"KND", COMBAT_METER_KNOCKDOWN},
        {"DWN", COMBAT_METER_KNOCKDOWN_GROUND},
    };
    float lx = x1 - meter_pad_x;
    const float swatch = std::floor(leg_sz * 0.55f);
    for (int i = static_cast<int>(sizeof(kLegend) / sizeof(kLegend[0])) - 1; i >= 0; --i) {
        const ImVec2 tw = f_small->CalcTextSizeA(leg_sz, FLT_MAX, 0.0f, kLegend[i].name);
        lx -= tw.x;
        hudShadowText(dl, f_small, leg_sz, ImVec2(lx, sum_mid_y - tw.y * 0.5f),
            IM_COL32(188, 198, 210, 215), kLegend[i].name, fs);
        lx -= swatch + 2.5f * fs;
        dl->AddRectFilled(ImVec2(lx, sum_mid_y - swatch * 0.5f),
            ImVec2(lx + swatch, sum_mid_y + swatch * 0.5f),
            hudMeterColor(static_cast<unsigned char>(kLegend[i].phase)));
        lx -= 7.0f * fs;
    }

    if (meter.summary_valid) {
        char sum_buf[96];
        int n = std::snprintf(sum_buf, sizeof(sum_buf), "P%u   STARTUP %uF",
            meter.attacker + 1u, meter.startup);
        if (meter.has_total && n > 0 && static_cast<size_t>(n) < sizeof(sum_buf))
            n += std::snprintf(sum_buf + n, sizeof(sum_buf) - static_cast<size_t>(n),
                "   |   TOTAL %uF", meter.total);
        if (meter.has_advantage && n > 0 && static_cast<size_t>(n) < sizeof(sum_buf))
            std::snprintf(sum_buf + n, sizeof(sum_buf) - static_cast<size_t>(n),
                meter.advantage > 0 ? "   |   ADVANTAGE +%dF"
                : meter.advantage == 0 ? "   |   ADVANTAGE \xC2\xB1%dF" : "   |   ADVANTAGE %dF",
                meter.advantage);
        ImU32 sum_col = kHudWhite;
        if (meter.has_advantage && meter.advantage != 0) {
            const bool p1_fav = (meter.advantage > 0) == (meter.attacker == 0u);
            sum_col = p1_fav ? kHudPlus : kHudMinus;
        }
        const float sum_max = std::max(20.0f, lx - (x0 + meter_pad_x) - 6.0f * fs);
        hudFittedText(dl, f_small, sum_sz, sum_mid_y,
            x0 + meter_pad_x, sum_max, sum_col, sum_buf, fs);
    }
}
}

void DrawCombatDebugOverlay()
{
    unsigned flags = combat_debug_flags();
    if (!flags) return;
    if (flags & COMBAT_CLOTH) draw_cloth_colliders();
    CombatSnapshot snapshot;
    if (!combat_debug_snapshot(&snapshot)) return;
    ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 0 || display.y <= 0) return;
    float aspect = video_display_aspect(video_get_aspect());
    float w = display.x, h = display.y;
    if (w/h > aspect) w=h*aspect; else h=w/aspect;
    View view = {snapshot.matrix, ImGui::GetBackgroundDrawList(),
        std::floor((display.x-w)*.5f), std::floor((display.y-h)*.5f), w, h};
    view.draw->PushClipRect(ImVec2(view.x,view.y), ImVec2(view.x+w,view.y+h), true);
    if ((flags & COMBAT_HAZARDS) && snapshot.hazards_truncated)
        view.draw->AddText(ImVec2(view.x+12,view.y+12), IM_COL32(255,190,80,255),
            "Stage hazard display limit reached");
    // Fill attacks first so body wireframes remain legible where they overlap.
    for (int attack=1; attack>=0; --attack) {
        int pick = s_vol_pick[attack], per = vol_slots(attack);
        for (unsigned i=0; i<snapshot.count; ++i) {
            const CombatVolume &v = snapshot.volumes[i];
            if (v.attack != attack || !(flags & (attack ? COMBAT_HITBOXES : COMBAT_HURTBOXES))) continue;
            if (pick < 0) { shape(view,v); continue; }
            if (v.side != pick / per || v.slot != pick % per) continue;
            /* rollback.414: the picked one in white, with its label */
            shape(view, v, IM_COL32(255,255,255,240));
            float c[3], p[4];
            for (int j=0; j<3; ++j) c[j] = (v.a[j]+v.b[j])*.5f;
            if (combat_debug_project_line(snapshot.matrix, c, c, p)) {
                char label[40];
                snprintf(label, sizeof label, "P%u #%u %s%s", v.side + 1u, (unsigned)v.slot,
                         attack ? "hit" : "hurt", v.cylinder ? " capsule" : " sphere");
                ImVec2 at(view.x+(p[0]+1)*w*.5f + 6, view.y+(1-p[1])*h*.5f - 6);
                view.draw->AddText(ImVec2(at.x+1, at.y+1), IM_COL32(0,0,0,220), label);
                view.draw->AddText(at, IM_COL32(255,255,255,255), label);
            }
        }
    }
    if (flags & (COMBAT_FRAMES | COMBAT_FRAME_METER))
        drawSkillInfoAndMeter(view, snapshot, (flags & COMBAT_FRAMES) != 0,
            (flags & COMBAT_FRAME_METER) != 0);
    view.draw->PopClipRect();
}
