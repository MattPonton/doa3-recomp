/* Esc menu list engine (1.0.4). See pause_menu.h. */
#ifndef _WIN32
#include <windows.h>
#endif
#include "pause_menu.h"
#include "menu_fonts.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace pm {
namespace {

ImFont *g_title_font = nullptr;   /* Poppins Bold Italic: the title and the screen name */
ImFont *g_label_font = nullptr;   /* Poppins Bold: row labels and values */
ImFont *g_row_font   = nullptr;   /* Poppins Medium: help, notes, hints */
ImFont *g_head_font  = nullptr;   /* Poppins Medium Italic: group headings */

/* Colours. Black gradient over the game, blue selection like the game's own
 * menus. */
const ImU32 kBgLeft     = IM_COL32(0, 0, 0, 236);
const ImU32 kBgMid      = IM_COL32(0, 0, 0, 176);
const ImU32 kBgRight    = IM_COL32(0, 0, 0, 72);
const ImU32 kSelLeft    = IM_COL32(28, 104, 236, 240);
const ImU32 kSelRight   = IM_COL32(8, 30, 110, 40);
/* 1.0.4.29: a row asking to confirm (Quit) turns red */
const ImU32 kDangerLeft  = IM_COL32(214, 36, 48, 240);
const ImU32 kDangerRight = IM_COL32(110, 8, 16, 40);
const ImU32 kRuleLeft   = IM_COL32(52, 128, 255, 255);
const ImU32 kRuleRight  = IM_COL32(52, 128, 255, 0);
const ImU32 kSeparatorLeft  = IM_COL32(120, 150, 200, 150);
const ImU32 kSeparatorRight = IM_COL32(120, 150, 200, 0);
const ImU32 kTitle      = IM_COL32(255, 255, 255, 255);
const ImU32 kSection    = IM_COL32(196, 214, 244, 255);
const ImU32 kText       = IM_COL32(214, 220, 232, 255);
const ImU32 kTextSel    = IM_COL32(255, 255, 255, 255);
const ImU32 kValue      = IM_COL32(118, 170, 255, 255);
const ImU32 kValueSel   = IM_COL32(255, 255, 255, 255);
const ImU32 kDisabled   = IM_COL32(110, 116, 128, 255);
const ImU32 kHeading    = IM_COL32(120, 150, 200, 255);
const ImU32 kSubHeading = IM_COL32(156, 176, 208, 225);
const ImU32 kHelp       = IM_COL32(184, 192, 206, 255);
const ImU32 kHintKey    = IM_COL32(232, 236, 244, 255);
const ImU32 kHintAction = IM_COL32(128, 136, 152, 255);
const ImU32 kVersion    = IM_COL32(96, 104, 120, 255);
const ImU32 kStatus     = IM_COL32(150, 196, 255, 255);

struct Frame {
    State *st = nullptr;
    ImDrawList *dl = nullptr;
    ImFont *row = nullptr, *title = nullptr, *label = nullptr, *head = nullptr;
    bool  main = false;                 /* the top list's style */
    float W = 0, H = 0, x0 = 0, colW = 0;
    float rowSize = 0, textSize = 0, titleSize = 0, rowH = 0;
    float listTop = 0, listBottom = 0;
    float cy = 0;                       /* content y of the next row (list space) */
    int   index = 0;                    /* selectable rows so far */
    std::vector<float> rowY;            /* content y of each selectable row */
    std::vector<bool>  rowEnabled;
    const char *help = nullptr;         /* the selected row's help */
    bool up = false, down = false, left = false, right = false, activate = false, back = false;
    bool clear = false;                 /* Delete / X / right click */
    bool mouseMoved = false, clicked = false, rightClicked = false;
    const char *hintKey = nullptr, *hintAction = nullptr;   /* one extra button hint */
    ImVec2 mouse;
} F;

bool g_blocked = false;   /* SetBlocked: the screen is capturing input */
/* rollback.223: a Chars row is taking typed text (this frame / the last) */
bool g_text_now = false, g_text_last = false;
/* The pointer hides when the keyboard or a controller moves around the
 * list, and comes back once the mouse has moved for 0.2 s; while hidden,
 * it neither selects the row under it nor clicks. */
bool   g_mouse_hidden = false;
double g_move_streak = 0.0, g_move_last = -1.0;

bool Pressed(ImGuiKey a, ImGuiKey b = ImGuiKey_None, ImGuiKey c = ImGuiKey_None)
{
    return ImGui::IsKeyPressed(a, true) ||
           (b != ImGuiKey_None && ImGui::IsKeyPressed(b, true)) ||
           (c != ImGuiKey_None && ImGui::IsKeyPressed(c, true));
}

ImVec2 TextSize(ImFont *font, float size, const char *text, float wrap = 0.0f)
{
    return font->CalcTextSizeA(size, FLT_MAX, wrap, text);
}

/* A selectable row's frame: its screen rectangle, whether it is the selected
 * one, and the mouse. Returns false when the row is outside the list area
 * (it still counts and takes its place). */
struct Row {
    int   idx;
    bool  selected, enabled, hovered, visible;
    float y;           /* screen y of the top */
};

Row BeginRow(const char *help, bool enabled, ImU32 selLeft = kSelLeft, ImU32 selRight = kSelRight)
{
    Row r;
    r.idx = F.index++;
    r.enabled = enabled;
    F.rowY.push_back(F.cy);
    F.rowEnabled.push_back(enabled);
    r.y = F.listTop + F.cy - F.st->scroll;
    F.cy += F.rowH;
    r.visible = r.y + F.rowH > F.listTop && r.y < F.listBottom;
    r.hovered = r.visible && F.mouse.x >= F.x0 && F.mouse.x < F.x0 + F.colW &&
                F.mouse.y >= r.y && F.mouse.y < r.y + F.rowH &&
                F.mouse.y >= F.listTop && F.mouse.y < F.listBottom;
    if (r.hovered && F.mouseMoved && enabled) F.st->selected = r.idx;
    if (r.hovered && F.clicked && enabled) F.st->selected = r.idx;
    r.selected = F.st->selected == r.idx;
    if (r.selected) F.help = help;
    if (r.visible && r.selected) {
        F.dl->AddRectFilledMultiColor(ImVec2(F.x0, r.y), ImVec2(F.x0 + F.colW, r.y + F.rowH),
                                      selLeft, selRight, selRight, selLeft);
        /* rollback.65: newly selected, a light band sweeps once across the
         * highlight from left to right (in place of the label sliding) */
        if (enabled) {
            State &st = *F.st;
            double now = ImGui::GetTime();
            if (st.nudgeRow != r.idx) { st.nudgeRow = r.idx; st.nudgeStart = now; }
            const double dur = 0.45;
            double e = now - st.nudgeStart;
            if (e < dur) {
                float t = (float)(e / dur);
                t = 1.0f - (1.0f - t) * (1.0f - t);                   /* ease out */
                float band = F.colW * 0.35f;
                float cx = F.x0 - band + (F.colW + band * 2.0f) * t;
                int a = (int)(90.0f * (1.0f - t * 0.6f));
                ImU32 clear = IM_COL32(190, 220, 255, 0), light = IM_COL32(190, 220, 255, a);
                F.dl->PushClipRect(ImVec2(F.x0, r.y), ImVec2(F.x0 + F.colW, r.y + F.rowH), true);
                F.dl->AddRectFilledMultiColor(ImVec2(cx - band, r.y), ImVec2(cx, r.y + F.rowH),
                                              clear, light, light, clear);
                F.dl->AddRectFilledMultiColor(ImVec2(cx, r.y), ImVec2(cx + band, r.y + F.rowH),
                                              light, clear, clear, light);
                F.dl->PopClipRect();
            }
        }
    }
    return r;
}

/* Headings and the screen name are drawn in capitals (ASCII letters; the
 * fonts are Latin subsets). */
void Upper(char *t)
{
    for (; *t; ++t) if (*t >= 'a' && *t <= 'z') *t = (char)(*t - 'a' + 'A');
}

/* The label. One too long for the room left by the value is
 * cut at the edge; while its row is selected it scrolls left like a
 * ticker (a pause at each end) to show the rest. */
void DrawLabel(const Row &r, const char *label, float valueW, float indent = 0.0f)
{
    if (!r.visible) return;
    ImU32 col = !r.enabled ? kDisabled : r.selected ? kTextSel : kText;
    /* indent: room for a mark before the label (a toggle's circle) */
    float pad = F.rowSize * 0.6f + indent;
    float room = F.colW - F.rowSize * 0.6f - pad - (valueW > 0.0f ? valueW + F.rowSize * 0.6f : 0.0f);
    char text[200];
    _snprintf_s(text, sizeof text, _TRUNCATE, "%s", label);
    ImFont *font = F.label;
    if (F.main) { Upper(text); font = F.title; }   /* the top list: capitals, bold italic */
    float width = TextSize(font, F.rowSize, text).x;
    float x = F.x0 + pad, y = r.y + (F.rowH - F.rowSize) * 0.5f - F.rowSize * 0.04f;
    if (width <= room) {
        F.dl->AddText(font, F.rowSize, ImVec2(x, y), col, text);
        return;
    }
    float shift = 0.0f;
    if (r.selected) {
        State &st = *F.st;
        double now = ImGui::GetTime();
        if (st.tickerRow != r.idx) { st.tickerRow = r.idx; st.tickerStart = now; }
        const double hold = 1.2;                                   /* seconds at each end */
        float over = width - room, speed = F.rowSize * 3.0f;      /* pixels per second */
        double run = over / speed, cycle = hold + run + hold;
        double t = fmod(now - st.tickerStart, cycle);
        shift = t < hold ? 0.0f : t < hold + run ? (float)((t - hold) * speed) : over;
    }
    F.dl->PushClipRect(ImVec2(x, r.y), ImVec2(x + room, r.y + F.rowH), true);
    F.dl->AddText(font, F.rowSize, ImVec2(x - shift, y), col, text);
    F.dl->PopClipRect();
}

/* The value text as drawn ("<   value   >" with arrows). */
void ValueText(char *out, size_t n, const char *value, bool arrows)
{
    if (!value) { out[0] = 0; return; }
    if (arrows) _snprintf_s(out, n, _TRUNCATE, "<   %s   >", value);
    else _snprintf_s(out, n, _TRUNCATE, "%s", value);
}
float ValueWidth(const char *value, bool arrows)
{
    char text[160];
    if (!value) return 0.0f;
    ValueText(text, sizeof text, value, arrows);
    return TextSize(F.label, F.rowSize, text).x;
}

/* "<  value  >" at the right end. Returns -1 / +1 when its left / right
 * half was clicked, else 0. */
int DrawValue(const Row &r, const char *value, bool arrows)
{
    if (!r.visible || !value) return 0;
    ImU32 col = !r.enabled ? kDisabled : r.selected ? kValueSel : kValue;
    /* the arrows in the label's color, only the value in the value color */
    ImU32 acol = !r.enabled ? kDisabled : r.selected ? kTextSel : kText;
    char text[160];
    ValueText(text, sizeof text, value, arrows);
    ImVec2 sz = TextSize(F.label, F.rowSize, text);
    float pad = F.rowSize * 0.6f;
    float x = F.x0 + F.colW - pad - sz.x;
    float ty = r.y + (F.rowH - F.rowSize) * 0.5f - F.rowSize * 0.04f;
    if (arrows) {
        const char *open = "<   ", *close = "   >";
        float wo = TextSize(F.label, F.rowSize, open).x, wv = TextSize(F.label, F.rowSize, value).x;
        F.dl->AddText(F.label, F.rowSize, ImVec2(x, ty), acol, open);
        F.dl->AddText(F.label, F.rowSize, ImVec2(x + wo, ty), col, value);
        F.dl->AddText(F.label, F.rowSize, ImVec2(x + wo + wv, ty), acol, close);
    } else F.dl->AddText(F.label, F.rowSize, ImVec2(x, ty), col, text);
    if (arrows && r.enabled && F.clicked && r.hovered && F.mouse.x >= x - pad)
        return F.mouse.x < x + sz.x * 0.5f ? -1 : +1;
    return 0;
}

} /* namespace */

void AddFonts(ImFontAtlas *atlas)
{
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;   /* static arrays */
    _snprintf_s(cfg.Name, sizeof cfg.Name, _TRUNCATE, "Poppins Medium");
    g_row_font = atlas->AddFontFromMemoryTTF((void *)k_font_poppins_medium, (int)sizeof k_font_poppins_medium,
                                             24.0f, &cfg);
    _snprintf_s(cfg.Name, sizeof cfg.Name, _TRUNCATE, "Poppins Bold");
    g_label_font = atlas->AddFontFromMemoryTTF((void *)k_font_poppins_bold, (int)sizeof k_font_poppins_bold,
                                               24.0f, &cfg);
    _snprintf_s(cfg.Name, sizeof cfg.Name, _TRUNCATE, "Poppins Medium Italic");
    g_head_font = atlas->AddFontFromMemoryTTF((void *)k_font_poppins_medium_italic,
                                              (int)sizeof k_font_poppins_medium_italic, 24.0f, &cfg);
    _snprintf_s(cfg.Name, sizeof cfg.Name, _TRUNCATE, "Poppins Bold Italic");
    g_title_font = atlas->AddFontFromMemoryTTF((void *)k_font_poppins_bold_italic,
                                               (int)sizeof k_font_poppins_bold_italic, 48.0f, &cfg);
}

void Begin(State &st, const char *title, const char *section, bool main)
{
    ImGuiIO &io = ImGui::GetIO();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##pause_menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                 ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    if (!ImGui::IsWindowFocused()) ImGui::SetWindowFocus();

    g_text_last = g_text_now;
    g_text_now = false;
    F = Frame();
    F.st = &st;
    F.dl = ImGui::GetWindowDrawList();
    F.row = g_row_font ? g_row_font : ImGui::GetFont();
    F.title = g_title_font ? g_title_font : F.row;
    F.label = g_label_font ? g_label_font : F.row;
    F.main = main;
    F.head = g_head_font ? g_head_font : F.row;
    F.W = vp->Size.x; F.H = vp->Size.y;
    ImVec2 o = vp->Pos;

    F.rowSize = F.H * 0.028f;
    if (F.rowSize < 15.0f) F.rowSize = 15.0f;
    if (F.rowSize > 40.0f) F.rowSize = 40.0f;
    F.textSize  = F.rowSize * 0.8f;
    F.titleSize = F.rowSize * 2.3f;
    F.rowH = F.rowSize * 1.7f;
    /* The layout uses a centered 16:9 area at most, so on a 21:9 or 32:9
     * window the list stays near the middle of the screen. */
    float lw = F.W < F.H * (16.0f / 9.0f) ? F.W : F.H * (16.0f / 9.0f);
    float lx = o.x + (F.W - lw) * 0.5f;
    F.x0 = lx + lw * 0.07f;
    F.colW = lw * 0.50f;
    if (F.colW < F.rowSize * 20.0f) F.colW = F.rowSize * 20.0f;
    if (F.colW > lw - lw * 0.14f) F.colW = lw - lw * 0.14f;

    /* Background: black, opaque on the left and fading toward the right so
     * the game shows through. Left of the 16:9 area it is opaque; right of
     * it, as clear as the gradient's end. */
    float mid = lx + lw * 0.55f;
    if (lx > o.x) F.dl->AddRectFilled(o, ImVec2(lx, o.y + F.H), kBgLeft);
    F.dl->AddRectFilledMultiColor(ImVec2(lx, o.y), ImVec2(mid, o.y + F.H), kBgLeft, kBgMid, kBgMid, kBgLeft);
    F.dl->AddRectFilledMultiColor(ImVec2(mid, o.y), ImVec2(lx + lw, o.y + F.H), kBgMid, kBgRight, kBgRight, kBgMid);
    if (lx + lw < o.x + F.W) F.dl->AddRectFilled(ImVec2(lx + lw, o.y), ImVec2(o.x + F.W, o.y + F.H), kBgRight);

    /* Title, its rule, and the section under it. */
    float y = o.y + F.H * 0.07f;
    F.dl->AddText(F.title, F.titleSize, ImVec2(F.x0, y), kTitle, title);
    y += F.titleSize * 1.12f;
    float rule = F.rowSize * 0.12f; if (rule < 2.0f) rule = 2.0f;
    F.dl->AddRectFilledMultiColor(ImVec2(F.x0, y), ImVec2(F.x0 + F.colW, y + rule),
                                  kRuleLeft, kRuleRight, kRuleRight, kRuleLeft);
    y += rule + F.textSize * 0.4f;
    if (section && section[0]) {
        /* the screen's name: capitals, bold italic, a little larger than
         * the rows */
        char name[64];
        _snprintf_s(name, sizeof name, _TRUNCATE, "%s", section);
        Upper(name);
        float size = F.rowSize * 1.2f;
        y += F.textSize * 0.2f;
        F.dl->AddText(F.title, size, ImVec2(F.x0, y), kSection, name);
        y += size * 1.45f;
    } else y += F.textSize * 0.4f;
    F.listTop = y;
    F.listBottom = o.y + F.H * 0.72f;
    /* a whole number of rows, so none shows cut in half at the bottom */
    if (F.listBottom - F.listTop > F.rowH)
        F.listBottom = F.listTop + floorf((F.listBottom - F.listTop) / F.rowH) * F.rowH;
    F.dl->PushClipRect(ImVec2(o.x, F.listTop), ImVec2(o.x + F.W, F.listBottom), true);

    /* Input. */
    const double now_in = ImGui::GetTime();
    bool kb_up    = ImGui::IsKeyPressed(ImGuiKey_UpArrow, true);
    bool kb_down  = ImGui::IsKeyPressed(ImGuiKey_DownArrow, true);
    bool kb_left  = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true);
    bool kb_right = ImGui::IsKeyPressed(ImGuiKey_RightArrow, true);
    bool kb_act   = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
                    ImGui::IsKeyPressed(ImGuiKey_Space, false);
    bool kb_back  = ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
    bool kb_clear = ImGui::IsKeyPressed(ImGuiKey_Delete, false);

    bool gp_up    = Pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp);
    bool gp_down  = Pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown);
    bool gp_left  = Pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft);
    bool gp_right = Pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight);
    bool gp_act   = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false);
    bool gp_back  = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    bool gp_clear = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft, false);

    /* Deduplicate per-action cross-source duplicates (e.g. Steam Input Desktop
     * layout on Linux / Steam Deck emitting synthetic keyboard keys alongside
     * native SDL3 gamepad state across adjacent frames). */
    static double g_gp_act_t[7] = { -1, -1, -1, -1, -1, -1, -1 };
    static double g_kb_act_t[7] = { -1, -1, -1, -1, -1, -1, -1 };
    if (!g_text_last) {
        auto dedup = [&](int slot, bool &kb, bool &gp, bool gp_held) {
            if (gp || gp_held) {
                if (gp && g_kb_act_t[slot] >= 0.0 && now_in - g_kb_act_t[slot] < 0.15)
                    gp = false;
                g_gp_act_t[slot] = now_in;
                kb = false;
            } else if (kb) {
                if (g_gp_act_t[slot] >= 0.0 && now_in - g_gp_act_t[slot] < 0.20)
                    kb = false;
                else
                    g_kb_act_t[slot] = now_in;
            }
        };
        dedup(0, kb_up,    gp_up,    ImGui::IsKeyDown(ImGuiKey_GamepadDpadUp)    || ImGui::IsKeyDown(ImGuiKey_GamepadLStickUp));
        dedup(1, kb_down,  gp_down,  ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown)  || ImGui::IsKeyDown(ImGuiKey_GamepadLStickDown));
        dedup(2, kb_left,  gp_left,  ImGui::IsKeyDown(ImGuiKey_GamepadDpadLeft)  || ImGui::IsKeyDown(ImGuiKey_GamepadLStickLeft));
        dedup(3, kb_right, gp_right, ImGui::IsKeyDown(ImGuiKey_GamepadDpadRight) || ImGui::IsKeyDown(ImGuiKey_GamepadLStickRight));
        dedup(4, kb_act,   gp_act,   ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown));
        dedup(5, kb_back,  gp_back,  ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight));
        dedup(6, kb_clear, gp_clear, ImGui::IsKeyDown(ImGuiKey_GamepadFaceLeft));
    }

    F.up       = kb_up || gp_up;
    F.down     = kb_down || gp_down;
    F.left     = kb_left || gp_left;
    F.right    = kb_right || gp_right;
    F.activate = kb_act || gp_act;
    F.back     = kb_back || gp_back;
    F.clear    = kb_clear || gp_clear;
    F.mouse = io.MousePos;
    F.mouseMoved = io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f;
    F.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    F.rightClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    {
        double now = ImGui::GetTime();
        if (F.up || F.down || F.left || F.right || F.activate || F.back || F.clear) g_mouse_hidden = true;
        if (F.mouseMoved) {
            if (g_move_last < 0.0 || now - g_move_last > 0.1) g_move_streak = now;   /* a new movement */
            g_move_last = now;
            if (g_mouse_hidden && now - g_move_streak >= 0.2) g_mouse_hidden = false;
        }
        if (g_mouse_hidden) {
            F.mouseMoved = F.clicked = F.rightClicked = false;
            F.mouse = ImVec2(-FLT_MAX, -FLT_MAX);
            ImGui::SetMouseCursor(ImGuiMouseCursor_None);
        }
    }
    if (g_blocked) {
        F.up = F.down = F.left = F.right = F.activate = F.back = F.clear = false;
        F.mouseMoved = F.clicked = F.rightClicked = false;
    } else if (io.MouseWheel != 0.0f && F.mouse.x < F.x0 + F.colW + F.rowSize)
        st.scroll -= io.MouseWheel * F.rowH * 2.0f;
}

void SetBlocked(bool on) { g_blocked = on; }
bool TextEntryActive() { return g_text_now || g_text_last; }
void Fonts(ImFont **title, ImFont **label, ImFont **text, ImFont **head)
{
    if (title) *title = g_title_font;
    if (label) *label = g_label_font;
    if (text) *text = g_row_font;
    if (head) *head = g_head_font;
}

void Hint(const char *key, const char *action) { F.hintKey = key; F.hintAction = action; }

bool Binding(const char *label, const char *value, bool listening, const char *help, bool &clear)
{
    Row r = BeginRow(help, true);
    DrawLabel(r, label, ValueWidth(value, false));
    if (listening && r.visible) {
        /* the value in the status color while it waits for an input */
        ImVec2 sz = TextSize(F.label, F.rowSize, value);
        float pad = F.rowSize * 0.6f;
        F.dl->AddText(F.label, F.rowSize, ImVec2(F.x0 + F.colW - pad - sz.x,
                      r.y + (F.rowH - F.rowSize) * 0.5f - F.rowSize * 0.04f), kStatus, value);
    } else DrawValue(r, value, false);
    clear = (r.selected && F.clear) || (r.hovered && F.rightClicked);
    if (r.hovered && F.clicked) return true;
    return r.selected && F.activate;
}

bool Action(const char *label, const char *help, bool enabled, const char *value)
{
    Row r = BeginRow(help, enabled);
    DrawLabel(r, label, ValueWidth(value, false));
    DrawValue(r, value, false);
    if (!enabled) return false;
    if (r.hovered && F.clicked) return true;
    return r.selected && F.activate;
}

bool Confirm(const char *label, const char *question, int &armed, const char *help)
{
    /* Selecting the row arms it: red, the question in place of the label,
     * and "<  NO  >"
     * that Left / Right turn to YES. Selecting again with YES returns true;
     * with NO, or Back, Up, Down or moving off the row, it disarms. */
    Row r = BeginRow(help, true, armed ? kDangerLeft : kSelLeft, armed ? kDangerRight : kSelRight);
    if (armed && !r.selected) armed = 0;
    const char *value = armed == 2 ? "YES" : armed == 1 ? "NO" : nullptr;
    char text[200];
    _snprintf_s(text, sizeof text, _TRUNCATE, "%s", armed ? question : label);
    DrawLabel(r, text, ValueWidth(value, true));
    int click = DrawValue(r, value, true);
    if (!r.selected) return false;
    if (armed) {
        if (F.back || F.up || F.down) {
            armed = 0;
            F.back = false;        /* used here: the screen does not go back too */
            return false;
        }
        if (click || F.left || F.right) { armed = armed == 1 ? 2 : 1; return false; }
        if (F.activate || (r.hovered && F.clicked)) {
            if (armed == 2) return true;
            armed = 0;
        }
        return false;
    }
    if (F.activate || (r.hovered && F.clicked)) armed = 1;
    return false;
}

bool Toggle(const char *label, bool &on, const char *help, bool enabled)
{
    /* rollback.65: a circle before the label, filled when on and empty when
     * off, in place of "<  On  >" / "<  Off  >", which read too alike */
    Row r = BeginRow(help, enabled);
    float d = F.rowSize * 0.62f;
    DrawLabel(r, label, 0.0f, d + F.rowSize * 0.45f);
    if (r.visible) {
        ImU32 ring = !r.enabled ? kDisabled : r.selected ? kTextSel : kText;
        ImU32 dot = !r.enabled ? kDisabled : r.selected ? kValueSel : kValue;
        ImVec2 c(F.x0 + F.rowSize * 0.6f + d * 0.5f, r.y + F.rowH * 0.5f);
        float thick = F.rowSize * 0.09f; if (thick < 1.5f) thick = 1.5f;
        F.dl->AddCircle(c, d * 0.5f, ring, 24, thick);
        if (on) F.dl->AddCircleFilled(c, d * 0.5f - thick * 1.9f, dot, 24);
    }
    if (!enabled) return false;
    bool flip = (r.hovered && F.clicked) ||
                (r.selected && (F.left || F.right || F.activate));
    if (flip) on = !on;
    return flip;
}

bool Choice(const char *label, int &index, const char *const *names, int count,
            const char *help, bool enabled)
{
    Row r = BeginRow(help, enabled);
    if (count <= 0) { DrawLabel(r, label, 0.0f); return false; }
    if (index < 0 || index >= count) index = 0;
    DrawLabel(r, label, ValueWidth(names[index], true));
    int click = DrawValue(r, names[index], true);
    if (!enabled) return false;
    int d = click;
    if (!d && r.hovered && F.clicked) d = +1;
    if (!d && r.selected) d = F.left ? -1 : (F.right || F.activate) ? +1 : 0;
    if (!d) return false;
    index = (index + d + count) % count;
    return true;
}

bool ChoiceConfirm(const char *label, int &index, const char *const *names, int count,
                   int confirmIndex, const char *question, int &armed,
                   const char *help, bool enabled, bool *changed, bool *focused)
{
    if (changed) *changed = false;
    if (armed && !enabled) armed = 0;
    Row r = BeginRow(help, enabled, armed ? kDangerLeft : kSelLeft, armed ? kDangerRight : kSelRight);
    if (focused) *focused = r.selected;
    if (armed && !r.selected) armed = 0;
    if (count <= 0) { DrawLabel(r, label, 0.0f); return false; }
    if (index < 0 || index >= count) index = 0;
    if (armed) {
        const char *value = armed == 2 ? "YES" : "NO";
        char text[200];
        _snprintf_s(text, sizeof text, _TRUNCATE, "%s", question);
        DrawLabel(r, text, ValueWidth(value, true));
        int click = DrawValue(r, value, true);
        if (!r.selected || !enabled) return false;
        if (F.back || F.up || F.down) {
            armed = 0;
            F.back = false;
            return false;
        }
        if (click || F.left || F.right) { armed = armed == 1 ? 2 : 1; return false; }
        if (F.activate || (r.hovered && F.clicked)) {
            if (armed == 2) return true;
            armed = 0;
        }
        return false;
    }
    DrawLabel(r, label, ValueWidth(names[index], true));
    int click = DrawValue(r, names[index], true);
    if (!enabled) return false;
    if (index == confirmIndex && ((r.selected && F.activate) || (r.hovered && F.clicked && !click))) {
        armed = 1;
        return false;
    }
    int d = click;
    if (!d && r.hovered && F.clicked) d = +1;
    if (!d && r.selected) d = F.left ? -1 : (F.right || F.activate) ? +1 : 0;
    if (!d) return false;
    index = (index + d + count) % count;
    if (changed) *changed = true;
    return false;
}

bool Step(const char *label, int &value, int lo, int hi, int step, const char *fmt,
          const char *help, bool enabled)
{
    Row r = BeginRow(help, enabled);
    char text[64];
    _snprintf_s(text, sizeof text, _TRUNCATE, fmt ? fmt : "%d", value);
    DrawLabel(r, label, ValueWidth(text, true));
    int click = DrawValue(r, text, true);
    if (!enabled) return false;
    int d = click;
    if (!d && r.selected) d = F.left ? -1 : F.right ? +1 : 0;
    if (!d) return false;
    int v = value + d * step;
    /* land on the step grid (a value saved off it rounds the first time) */
    if (step > 1) v = (v - lo + (d < 0 ? step - 1 : 0)) / step * step + lo;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    if (v == value) return false;
    value = v;
    return true;
}

bool Slider(const char *label, int &value, int lo, int hi, int step, const char *fmt,
            const char *help, bool enabled)
{
    /* rollback.64: the value as a bar that fills from the left, with the
     * number before it; Left / Right step, a click or drag on the bar sets
     * it. */
    Row r = BeginRow(help, enabled);
    if (value < lo) value = lo;
    if (value > hi) value = hi;
    char text[32];
    _snprintf_s(text, sizeof text, _TRUNCATE, fmt ? fmt : "%d", value);
    float pad = F.rowSize * 0.6f;
    float barW = F.rowSize * 7.0f, barH = F.rowSize * 0.42f;
    float numW = TextSize(F.label, F.rowSize, "100%").x;
    float gap = F.rowSize * 0.5f;
    DrawLabel(r, label, numW + gap + barW);
    float bx1 = F.x0 + F.colW - pad, bx0 = bx1 - barW;
    float by0 = r.y + (F.rowH - barH) * 0.5f, by1 = by0 + barH;
    if (r.visible) {
        ImU32 numCol = !r.enabled ? kDisabled : r.selected ? kValueSel : kValue;
        ImU32 track = !r.enabled ? IM_COL32(60, 64, 72, 200) : IM_COL32(40, 46, 60, 220);
        ImU32 fill = !r.enabled ? kDisabled : r.selected ? kValueSel : kValue;
        ImU32 edge = !r.enabled ? kDisabled : r.selected ? kTextSel : kText;
        ImVec2 ns = TextSize(F.label, F.rowSize, text);
        float ty = r.y + (F.rowH - F.rowSize) * 0.5f - F.rowSize * 0.04f;
        F.dl->AddText(F.label, F.rowSize, ImVec2(bx0 - gap - ns.x, ty), numCol, text);
        float t = hi > lo ? (float)(value - lo) / (float)(hi - lo) : 0.0f;
        float round = barH * 0.5f;
        F.dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by1), track, round);
        if (t > 0.0f)
            F.dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + (bx1 - bx0) * t, by1), fill, round);
        F.dl->AddRect(ImVec2(bx0, by0), ImVec2(bx1, by1), edge, round, 0, 1.0f);
    }
    if (!enabled) return false;
    int v = value;
    if (r.selected) v += F.left ? -step : F.right ? step : 0;
    /* the mouse: click or drag on (or just around) the bar */
    if (r.visible && F.mouse.x >= bx0 - pad * 0.5f && F.mouse.x <= bx1 + pad * 0.5f &&
        F.mouse.y >= r.y && F.mouse.y < r.y + F.rowH && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
        F.mouse.x > -FLT_MAX && !g_blocked) {
        float t = (F.mouse.x - bx0) / (bx1 - bx0);
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        v = lo + (int)floorf(t * (float)(hi - lo) + 0.5f);
        if (step > 1) v = (v - lo + step / 2) / step * step + lo;
        F.st->selected = r.idx;
    }
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    if (v == value) return false;
    value = v;
    return true;
}

bool Chars(const char *label, char *buf, int n, const char *alphabet, int &editing, const char *help,
           bool mask, bool enabled)
{
    Row r = BeginRow(help, enabled);
    if (editing && (!r.selected || !enabled)) editing = 0;
    int len = (int)strlen(alphabet);
    bool upper_only = true;
    for (const char *a = alphabet; *a; ++a) if (*a >= 'a' && *a <= 'z') upper_only = false;
    bool done = false;
    if (editing && r.selected) {
        g_text_now = true;
        int cur = editing - 1;
        if (cur < 0) cur = 0;
        if (cur >= n) cur = n - 1;
        ImGuiIO &io = ImGui::GetIO();
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            unsigned c = io.InputQueueCharacters[i];
            if (c >= 'a' && c <= 'z' && upper_only) c = c - 'a' + 'A';
            if (c < 0x20 || c > 0x7E || !strchr(alphabet, (int)c)) continue;
            buf[cur] = (char)c;
            if (cur < n - 1) ++cur;
        }
        io.InputQueueCharacters.resize(0);
        if (F.left && cur > 0) --cur;
        if (F.right && cur < n - 1) ++cur;
        if (F.up || F.down) {
            const char *p = strchr(alphabet, buf[cur]);
            int at = p && buf[cur] ? (int)(p - alphabet) : -1;
            at = at < 0 ? (F.up ? 0 : len - 1) : (at + (F.up ? 1 : -1) + len) % len;
            buf[cur] = alphabet[at];
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Backspace, true)) {
            if (buf[cur] == ' ' && cur > 0) --cur;
            buf[cur] = ' ';
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, true)) buf[cur] = ' ';
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
            ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false)) { editing = 0; done = true; }
        else if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) editing = 0;
        else editing = cur + 1;
        /* the row keeps these: the list does not move, the screen does not go back */
        F.up = F.down = F.left = F.right = F.activate = F.back = F.clear = false;
        Hint("Up / Down", "letter");
    } else if (enabled && ((r.selected && F.activate) || (r.hovered && F.clicked))) {
        int cur = 0;
        while (cur < n - 1 && buf[cur] != ' ' && buf[cur]) ++cur;
        editing = cur + 1;
        F.activate = false;
        ImGui::GetIO().InputQueueCharacters.resize(0);
    }
    /* the value: one cell per character, the cursor's lit */
    float cell = TextSize(F.label, F.rowSize, "W").x * 1.05f;
    float pad = F.rowSize * 0.6f;
    float w = cell * (float)n;
    DrawLabel(r, label, w);
    if (r.visible) {
        float x = F.x0 + F.colW - pad - w;
        float ty = r.y + (F.rowH - F.rowSize) * 0.5f - F.rowSize * 0.04f;
        for (int i = 0; i < n; ++i) {
            char ch[2] = { buf[i] && buf[i] != ' ' ? buf[i] : '_', 0 };
            bool at = editing && i == editing - 1;
            if (mask && ch[0] != '_' && !at) ch[0] = '*';
            ImU32 col = !r.enabled ? kDisabled : at ? kStatus : r.selected ? kValueSel : kValue;
            float cw = TextSize(F.label, F.rowSize, ch).x;
            F.dl->AddText(F.label, F.rowSize, ImVec2(x + i * cell + (cell - cw) * 0.5f, ty), col, ch);
            if (at) {
                float uy = r.y + F.rowH * 0.82f;
                F.dl->AddRectFilled(ImVec2(x + i * cell + cell * 0.1f, uy),
                                    ImVec2(x + (i + 1) * cell - cell * 0.1f, uy + F.rowSize * 0.08f), kStatus);
            }
        }
    }
    return done;
}

void Heading(const char *text)
{
    /* capitals, medium italic, between the rows and the screen name in size */
    char t[96];
    _snprintf_s(t, sizeof t, _TRUNCATE, "%s", text);
    Upper(t);
    float size = F.rowSize * 1.1f;
    float h = F.rowH * 1.05f;
    float y = F.listTop + F.cy - F.st->scroll;
    if (y + h > F.listTop && y < F.listBottom)
        F.dl->AddText(F.head, size, ImVec2(F.x0, y + h - size * 1.3f), kHeading, t);
    F.cy += h;
}

void SubHeading(const char *text)
{
    /* smaller indented sub-group header under a Heading (normal case, medium italic) */
    float size = F.rowSize * 0.88f;
    float h = F.rowH * 0.85f;
    float y = F.listTop + F.cy - F.st->scroll;
    float x = F.x0 + F.rowSize * 0.45f;
    if (y + h > F.listTop && y < F.listBottom) {
        float ty = y + h - size * 1.25f;
        F.dl->AddText(F.head, size, ImVec2(x, ty), kSubHeading, text);
        float ry = y + h - F.rowSize * 0.14f;
        F.dl->AddRectFilledMultiColor(ImVec2(x, ry), ImVec2(F.x0 + F.colW, ry + 1.0f),
                                      kSeparatorLeft, kSeparatorRight, kSeparatorRight, kSeparatorLeft);
    }
    F.cy += h;
}

void Separator()
{
    /* a thin rule across the column, with some space around it */
    float h = F.rowH * 0.7f;
    float y = F.listTop + F.cy - F.st->scroll + h * 0.5f;
    if (y > F.listTop && y < F.listBottom)
        F.dl->AddRectFilledMultiColor(ImVec2(F.x0, y), ImVec2(F.x0 + F.colW, y + 1.0f),
                                      kSeparatorLeft, kSeparatorRight, kSeparatorRight, kSeparatorLeft);
    F.cy += h;
}

void Note(const char *text, ImU32 color)
{
    float wrap = F.colW - F.rowSize * 1.2f;
    ImVec2 sz = TextSize(F.row, F.textSize, text, wrap);
    float y = F.listTop + F.cy - F.st->scroll;
    if (y + sz.y > F.listTop && y < F.listBottom)
        F.dl->AddText(F.row, F.textSize, ImVec2(F.x0 + F.rowSize * 0.6f, y + F.textSize * 0.2f),
                      color ? color : kHelp, text, nullptr, wrap);
    F.cy += sz.y + F.textSize * 0.6f;
}

bool BackPressed() { return F.back; }

void End(const char *status, const char *version)
{
    State &st = *F.st;
    int n = F.index;
    F.dl->PopClipRect();

    /* Move the selection (wrapping, past disabled rows); keep it on an
     * enabled row. */
    if (n > 0) {
        int dir = F.down ? +1 : F.up ? -1 : 0;
        int s = st.selected;
        if (s < 0 || s >= n) s = 0;
        if (dir) {
            for (int k = 0; k < n; ++k) {
                s = (s + dir + n) % n;
                if (F.rowEnabled[s]) break;
            }
        } else if (!F.rowEnabled[s]) {
            for (int k = 0; k < n && !F.rowEnabled[s]; ++k) s = (s + 1) % n;
        }
        st.selected = s;

        /* Scroll so the selected row is in view (with a row of margin when
         * there is room), never past the content. */
        float view = F.listBottom - F.listTop;
        float total = F.cy;
        float y = F.rowY[s];
        if (dir || st.scroll < 0.0f || st.scroll > total) {
            if (y - F.rowH < st.scroll) st.scroll = y - F.rowH;
            if (y + F.rowH * 2.0f > st.scroll + view) st.scroll = y + F.rowH * 2.0f - view;
        }
        if (st.scroll > total - view) st.scroll = total - view;
        if (st.scroll < 0.0f) st.scroll = 0.0f;
        /* an ellipsis when more is above or below */
        if (st.scroll > 0.5f)
            F.dl->AddText(F.row, F.textSize, ImVec2(F.x0 + F.colW - F.rowSize, F.listTop - F.textSize * 1.2f),
                          kHeading, "...");
        if (total - st.scroll > view + 0.5f)
            F.dl->AddText(F.row, F.textSize, ImVec2(F.x0 + F.colW - F.rowSize, F.listBottom), kHeading, "...");
    }

    /* The selected row's explanation. */
    float y = F.listTop + F.cy - st.scroll;
    if (y > F.listBottom) y = F.listBottom;
    y += F.textSize * 0.9f;
    if (F.help && F.help[0]) {
        F.dl->AddText(F.row, F.textSize, ImVec2(F.x0, y), kHelp, F.help, nullptr, F.colW);
        y += TextSize(F.row, F.textSize, F.help, F.colW).y;
    }

    /* Status, button hints and the version, from the bottom up. */
    float by = F.H * 0.955f;
    if (version && version[0]) {
        float s = F.textSize * 0.82f;
        F.dl->AddText(F.row, s, ImVec2(F.x0, by - s), kVersion, version);
        by -= s * 1.5f;
    }
    {
        static const char *const hints[][2] = {
            { "Arrows / D-pad", "choose" }, { "Left / Right", "change" },
            { "Enter / A", "select" }, { "Esc / B", "back" },
        };
        float x = F.x0, s = F.textSize * 0.9f;
        auto hint = [&](const char *key, const char *action) {
            F.dl->AddText(F.row, s, ImVec2(x, by - s), kHintKey, key);
            x += TextSize(F.row, s, key).x + s * 0.35f;
            F.dl->AddText(F.row, s, ImVec2(x, by - s), kHintAction, action);
            x += TextSize(F.row, s, action).x + s * 1.2f;
        };
        for (const auto &h : hints) hint(h[0], h[1]);
        if (F.hintKey) hint(F.hintKey, F.hintAction);
        by -= s * 1.7f;
    }
    if (status && status[0] && by - F.textSize > y)
        F.dl->AddText(F.row, F.textSize, ImVec2(F.x0, by - F.textSize), kStatus, status);

    ImGui::End();
}

} /* namespace pm */
