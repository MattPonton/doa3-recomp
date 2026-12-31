/* Esc menu list engine (1.0.4): a full-screen black gradient over the game
 * and one column of rows on the left, driven by the arrow keys / d-pad,
 * Left / Right, Enter / A and Esc / B, or the mouse. Immediate mode: each
 * frame a screen calls Begin, one function per row, then End.
 *
 * Rows that can be selected: Action, Toggle, Choice, Step. Heading and Note
 * are text between them. The selected row's help text is shown under the
 * list. Up / Down move the selection (applied at End); Left / Right change
 * the selected row's value; Enter / A / a click activates it (a click on the
 * value's left or right half steps it down or up). */
#pragma once
#include "imgui.h"

namespace pm {

/* Add the menu's fonts to the atlas (after the default font, which the
 * other ImGui windows keep using). Call whenever the atlas is rebuilt. */
void AddFonts(ImFontAtlas *atlas);

struct State {
    int    selected = 0;
    float  scroll   = 0.0f;
    int    tickerRow = -1;      /* the selected row the ticker is timing */
    double tickerStart = 0.0;   /* when it was selected */
    int    nudgeRow = -1;       /* the selected row whose highlight shines (rollback.65) */
    double nudgeStart = 0.0;
    void  Reset() { selected = 0; scroll = 0.0f; tickerRow = -1; nudgeRow = -1; }
};

/* title: large heading ("MENU"); section: the line under it ("Display"). */
/* main: the top list's style (labels in capitals, bold italic) rather
 * than a settings screen's (normal case, bold). */
void Begin(State &st, const char *title, const char *section, bool main = false);
bool Action(const char *label, const char *help, bool enabled = true, const char *value = nullptr);
bool Toggle(const char *label, bool &on, const char *help, bool enabled = true);
/* A row that asks before it acts (1.0.4.29): armed is 0, or 1 / 2 while the
 * question shows (in place of the label) with NO / YES. Returns true once
 * YES is selected. */
bool Confirm(const char *label, const char *question, int &armed, const char *help);
bool Choice(const char *label, int &index, const char *const *names, int count,
            const char *help, bool enabled = true);
/* A Choice row whose confirmIndex option (e.g. "REMOVE") asks a red NO/YES
 * question when activated via Enter/A or click. Returns true once YES is
 * confirmed; sets *changed (when non-null) when index stepped. */
bool ChoiceConfirm(const char *label, int &index, const char *const *names, int count,
                   int confirmIndex, const char *question, int &armed,
                   const char *help, bool enabled = true, bool *changed = nullptr,
                   bool *focused = nullptr);
bool Step(const char *label, int &value, int lo, int hi, int step, const char *fmt,
          const char *help, bool enabled = true);
/* rollback.64: as Step, drawn as a bar that fills (with the number before
 * it); a click or drag on the bar sets the value. */
bool Slider(const char *label, int &value, int lo, int hi, int step, const char *fmt,
            const char *help, bool enabled = true);
/* A control's binding: the value is drawn without arrows (in the status
 * color while listening). Returns true when activated; clear is set when
 * Delete / X is pressed on it or it is right-clicked. */
bool Binding(const char *label, const char *value, bool listening, const char *help, bool &clear);
/* While on (a binding is being captured), the list ignores the keyboard,
 * controller and mouse. Call before Begin; it stays until turned off. */
void SetBlocked(bool on);
/* rollback.220: characters entered one by one (a name, a room code, a PIN).
 * buf holds n characters (' ' for empty) and a NUL. Choosing the row starts
 * editing (editing > 0, the cursor at editing - 1): typed characters from
 * the alphabet fill in (lower case is raised when the alphabet has none),
 * Left / Right move, Up / Down step through the alphabet, Backspace
 * deletes; Enter / A ends with true, B or moving off ends with false
 * (the caller keeps or restores the text). mask: show '*' for characters
 * (a PIN being entered), except at the cursor. */
/* rollback.223: a Chars row is editing: the keyboard types (the window
 * procedure and the keyboard's menu keys leave its letters alone). */
bool TextEntryActive();
/* rollback.224: the menu's fonts, for screens that draw themselves (the
 * Online screen): titles (bold italic), labels (bold), text (medium),
 * headings (medium italic). Any may be null before the atlas is built. */
void Fonts(ImFont **title, ImFont **label, ImFont **text, ImFont **head);
bool Chars(const char *label, char *buf, int n, const char *alphabet, int &editing, const char *help,
           bool mask = false, bool enabled = true);
/* One more button hint after the usual ones, for this frame (after Begin). */
void Hint(const char *key, const char *action);
void Heading(const char *text);
void SubHeading(const char *text);
/* A thin rule between groups of rows (e.g. before Reset to defaults). */
void Separator();
void Note(const char *text, ImU32 color = 0);
/* B / Backspace was pressed this frame (Esc is handled by the window
 * procedure). */
bool BackPressed();
/* status: a short message over the button hints (or null); version: the
 * small line at the bottom. */
void End(const char *status, const char *version);

} /* namespace pm */
