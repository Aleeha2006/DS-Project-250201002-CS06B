// UI.h - dashboard drawing and keyboard helpers (graphics.h), styled like the LYNK web dashboard
#pragma once
#include <graphics.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
using namespace std;

const int W = 1100, H = 700; // window size

// Colours of the LYNK web dashboard
const int BG = COLOR(10, 14, 26);       // page background
const int BG2 = COLOR(17, 24, 39);      // cards and top bar
const int BG3 = COLOR(26, 34, 53);      // input boxes, inner boxes
const int EDGE = COLOR(40, 48, 66);     // thin borders
const int ACCENT = COLOR(0, 212, 170);  // teal  (main colour, hip)
const int ACCENT2 = COLOR(0, 136, 255); // blue  (knee)
const int WARN = COLOR(255, 107, 53);   // orange (ankle, warnings)
const int REDC = COLOR(240, 85, 85);
const int TEXT1 = COLOR(232, 234, 240); // normal text
const int TEXT2 = COLOR(136, 146, 164); // grey labels
const int TEAL_DIM = COLOR(0, 52, 46);  // dark fills behind coloured text
const int BLUE_DIM = COLOR(0, 38, 72);
const int WARN_DIM = COLOR(70, 32, 18);
const int RED_DIM = COLOR(70, 20, 24);

// ---------------- mouse: clickable areas ----------------
// Every button / tab drawn on the screen is remembered as a "hotspot" with the key it stands for.
// A mouse click inside a hotspot works exactly like pressing that key.
struct Hotspot {
    int x1, y1, x2, y2, key;
};
Hotspot hot[60];
int hotCount = 0;

void clearHot() {
    hotCount = 0;
}

void addHot(int x1, int y1, int x2, int y2, int key) {
    if (hotCount < 60) {
        hot[hotCount].x1 = x1;
        hot[hotCount].y1 = y1;
        hot[hotCount].x2 = x2;
        hot[hotCount].y2 = y2;
        hot[hotCount].key = key;
        hotCount++;
    }
}

// "[A] Approve" -> 'a',  "[Enter] Login" -> 13,  "[Esc] Logout" -> 27,  "[3] Session" -> '3'
int keyOf(const string& label) {
    if (label.size() < 3 || label[0] != '[')
        return 0;
    if (label.substr(0, 7) == "[Enter]")
        return 13;
    if (label.substr(0, 5) == "[Esc]")
        return 27;
    char c = label[1];
    if (c >= 'A' && c <= 'Z')
        c = c - 'A' + 'a';
    return c;
}

// Waits for a key OR a mouse click on a hotspot. Arrow keys come back as 1000 + code (72 up, 80 down).
int waitKey() {
    while (true) {
        if (kbhit()) {
            int c = getch();
            if (c == 0 || c == 224)
                return 1000 + getch();
            if (c >= 'A' && c <= 'Z')
                c = c - 'A' + 'a';
            return c;
        }
        if (ismouseclick(WM_LBUTTONDOWN)) {
            int x, y;
            getmouseclick(WM_LBUTTONDOWN, x, y);
            for (int i = hotCount - 1; i >= 0; i--)
                if (x >= hot[i].x1 && x <= hot[i].x2 && y >= hot[i].y1 && y <= hot[i].y2)
                    return hot[i].key;
        }
        delay(15);
    }
}

// "Press any key or click to continue"
void waitAny() {
    clearmouseclick(WM_LBUTTONDOWN);
    while (true) {
        if (kbhit()) {
            if (getch() == 0)
                getch();
            return;
        }
        if (ismouseclick(WM_LBUTTONDOWN)) {
            clearmouseclick(WM_LBUTTONDOWN);
            return;
        }
        delay(15);
    }
}

string upper(string s) {
    for (int i = 0; i < (int)s.size(); i++)
        if (s[i] >= 'a' && s[i] <= 'z')
            s[i] = s[i] - 'a' + 'A';
    return s;
}

void box(int x1, int y1, int x2, int y2, int fill, int edge) {
    setfillstyle(SOLID_FILL, fill);
    bar(x1, y1, x2, y2);
    if (edge >= 0) {
        setcolor(edge);
        rectangle(x1, y1, x2, y2);
    }
}

void text(int x, int y, const string& s, int size, int color, int bg) {
    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, size);
    setbkcolor(bg);
    setcolor(color);
    outtextxy(x, y, (char*)s.c_str());
}

int textW(const string& s, int size) {
    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, size);
    return textwidth((char*)s.c_str());
}

void textCenter(int cx, int y, const string& s, int size, int color, int bg) {
    text(cx - textW(s, size) / 2, y, s, size, color, bg);
}

// A card: dark panel with a thin border and a small uppercase title
void card(int x1, int y1, int x2, int y2, const string& title) {
    box(x1, y1, x2, y2, BG2, EDGE);
    if (title != "")
        text(x1 + 16, y1 + 12, upper(title), 1, TEXT2, BG2);
}

// A small coloured label. Returns its width.
int badge(int x, int y, const string& label, int fg, int bg) {
    int w = textW(label, 1) + 16;
    box(x, y, x + w, y + 20, bg, -1);
    text(x + 8, y + 2, label, 1, fg, bg);
    return w;
}

int statusBadge(int x, int y, int status) {
    if (status == 0)
        return badge(x, y, "Available", ACCENT, TEAL_DIM);
    if (status == 1)
        return badge(x, y, "Booked", ACCENT2, BLUE_DIM);
    if (status == 2)
        return badge(x, y, "Completed", TEXT1, EDGE);
    return badge(x, y, "Cancelled", REDC, RED_DIM);
}

// primary = teal filled button, otherwise outlined. Returns its width.
// key = what a click on it means (if left out, it comes from the label, e.g. "[A] ..." -> 'a').
int button(int x, int y, const string& label, bool primary, int key = -1) {
    int w = textW(label, 1) + 28;
    addHot(x, y, x + w, y + 30, key >= 0 ? key : keyOf(label)); // clickable
    if (primary) {
        box(x, y, x + w, y + 30, ACCENT, -1);
        text(x + 14, y + 7, label, 1, BLACK, ACCENT);
    } else {
        box(x, y, x + w, y + 30, BG2, ACCENT);
        text(x + 14, y + 7, label, 1, ACCENT, BG2);
    }
    return w;
}

// Top bar: LYNK logo on the left, role badge + name + logout on the right
void topbar(const string& role, const string& name) {
    box(0, 0, W, 56, BG2, -1);
    setcolor(EDGE);
    line(0, 56, W, 56);
    settextstyle(BOLD_FONT, HORIZ_DIR, 3);
    setbkcolor(BG2);
    setcolor(ACCENT);
    outtextxy(24, 12, (char*)"LYNK");
    if (role == "")
        return;
    int x = W - 24 - (textW("[Esc] Logout", 1) + 20);
    box(x, 16, W - 24, 40, BG2, EDGE);
    text(x + 10, 20, "[Esc] Logout", 1, TEXT2, BG2);
    addHot(x, 16, W - 24, 40, 27);
    x -= textW(name, 1) + 16;
    text(x, 20, name, 1, TEXT2, BG2);
    if (role == "Doctor") {
        x -= textW("DOCTOR", 1) + 28;
        badge(x, 18, "DOCTOR", WARN, WARN_DIM);
    } else if (role == "Admin") {
        x -= textW("ADMIN", 1) + 28;
        badge(x, 18, "ADMIN", ACCENT2, BLUE_DIM);
    } else {
        x -= textW("PATIENT", 1) + 28;
        badge(x, 18, "PATIENT", ACCENT, TEAL_DIM);
    }
}

// Navigation tabs under the top bar; the active one is highlighted
void tabs(const char* names[], int n, int active) {
    box(0, 57, W, 100, BG2, -1);
    setcolor(EDGE);
    line(0, 100, W, 100);
    int x = 20;
    for (int i = 0; i < n; i++) {
        char label[40];
        sprintf(label, "[%d] %s", i + 1, names[i]);
        int w = textW(label, 1) + 28;
        if (i == active) {
            box(x, 64, x + w, 92, TEAL_DIM, -1);
            text(x + 14, 70, label, 1, ACCENT, TEAL_DIM);
        } else
            text(x + 14, 70, label, 1, TEXT2, BG2);
        addHot(x, 64, x + w, 92, '1' + i);
        x += w + 6;
    }
}

// The whole dashboard frame: background + top bar + tabs
void page(const string& role, const string& name, const char* tabNames[], int n, int active) {
    clearHot();
    setbkcolor(BG);
    cleardevice();
    topbar(role, name);
    tabs(tabNames, n, active);
}

void hint(const string& s) {
    box(0, H - 38, W, H, BG, -1); // clear the old hint first
    textCenter(W / 2, H - 28, s, 1, TEXT2, BG);
}

// Cuts a long text so it fits in a panel (adds "...")
string fit(const string& s, int maxChars) {
    if ((int)s.size() <= maxChars)
        return s;
    return s.substr(0, maxChars - 3) + "...";
}

// ---------------- keyboard input ----------------

// A labelled input box (like a web form). Type, Backspace to delete, Enter when done.
// hidden = true shows * (passwords). bg = colour behind the label (the card colour).
string field(const string& label, int x, int y, int w, bool digitsOnly, int maxLen, bool hidden, int bg) {
    string s;
    clearmouseclick(WM_LBUTTONDOWN); // typing now: ignore old clicks
    text(x, y, upper(label), 1, TEXT2, bg);
    while (true) {
        box(x, y + 20, x + w, y + 54, BG3, ACCENT); // teal border = typing here
        string shown = hidden ? string(s.size(), '*') : s;
        text(x + 10, y + 26, shown + "_", 2, TEXT1, BG3);
        int c = getch();
        if (c == 27) { // Esc = cancel (returns "")
            s = "";
            break;
        }
        if (c == 13 && s != "")
            break;    // Enter
        if (c == 8) { // Backspace
            if (s != "")
                s.erase(s.size() - 1);
        } else if (c == 0 || c == 224)
            getch(); // ignore arrow keys
        else if (c >= 32 && c < 127 && c != '|' && (int)s.size() < maxLen &&
                 (!digitsOnly || (c >= '0' && c <= '9')))
            s += (char)c;
    }
    clearmouseclick(WM_LBUTTONDOWN);
    box(x, y + 20, x + w, y + 54, BG3, EDGE); // done: normal border
    text(x + 10, y + 26, hidden ? string(s.size(), '*') : s, 2, TEXT1, BG3);
    return s;
}

// Returns lo - 1 if the user pressed Esc
int numberField(const string& label, int x, int y, int w, int lo, int hi, int bg) {
    while (true) {
        string typed = field(label, x, y, w, true, 5, false, bg);
        if (typed == "")
            return lo - 1;
        int v = atoi(typed.c_str());
        int right = x + (w > 260 ? w : 260); // error text area
        if (right > W - 22)
            right = W - 22;                    // stay inside the card
        box(x, y + 57, right, y + 74, bg, -1); // clear old error
        if (v >= lo && v <= hi)
            return v;
        char err[60];
        sprintf(err, "Enter a number from %d to %d", lo, hi);
        text(x, y + 58, err, 1, REDC, bg);
    }
}

bool askYesNo(const string& label, int x, int y, int bg) {
    text(x, y, upper(label), 1, TEXT2, bg);
    int saved = hotCount;
    button(x, y + 22, "[Y] Yes", false);
    button(x + 110, y + 22, "[N] No", false);
    while (true) {
        int c = waitKey();
        if (c == 'y') {
            hotCount = saved;
            button(x, y + 22, "[Y] Yes", true);
            hotCount = saved;
            return true;
        }
        if (c == 'n') {
            hotCount = saved;
            button(x + 110, y + 22, "[N] No", true);
            hotCount = saved;
            return false;
        }
    }
}

int wordCount(const string& s) {
    int n = 0;
    bool inWord = false;
    for (int i = 0; i < (int)s.size(); i++) {
        if (s[i] != ' ') {
            if (!inWord)
                n++;
            inWord = true;
        } else
            inWord = false;
    }
    return n;
}

// ---------------- dialogs (a box in the middle of the screen) ----------------
int dlgX, dlgY; // top-left corner of the open dialog

void dialog(const string& title, int height) {
    clearHot(); // only the dialog's buttons work now
    dlgX = W / 2 - 280;
    dlgY = H / 2 - height / 2;
    box(dlgX + 6, dlgY + 6, dlgX + 566, dlgY + height + 6, BLACK, -1); // shadow
    box(dlgX, dlgY, dlgX + 560, dlgY + height, BG2, ACCENT);
    text(dlgX + 20, dlgY + 16, upper(title), 1, ACCENT, BG2);
}

// Yes / No question in a dialog
bool confirm(const string& title, const string& question) {
    dialog(title, 150);
    text(dlgX + 20, dlgY + 50, question, 1, TEXT1, BG2);
    button(dlgX + 20, dlgY + 95, "[Y] Yes", true);
    button(dlgX + 130, dlgY + 95, "[N] No", false);
    while (true) {
        int c = waitKey();
        if (c == 'y')
            return true;
        if (c == 'n' || c == 27)
            return false;
    }
}

// Asks for text in a dialog. Returns "" if the user pressed Esc.
string askText(const string& title, const string& label, int minLen, int maxLen) {
    dialog(title, 175);
    text(dlgX + 20, dlgY + 135, "Enter = OK     Esc = cancel", 1, TEXT2, BG2);
    while (true) {
        string s = field(label, dlgX + 20, dlgY + 45, 520, false, maxLen, false, BG2);
        if (s == "" || (int)s.size() >= minLen)
            return s;
        box(dlgX + 20, dlgY + 105, dlgX + 540, dlgY + 125, BG2, -1);
        char msg[60];
        sprintf(msg, "Please write at least %d characters.", minLen);
        text(dlgX + 20, dlgY + 105, msg, 1, REDC, BG2);
    }
}

// Shows a message in a dialog until a key or click
void message(const string& title, const string& line1, const string& line2, bool good) {
    dialog(title, 150);
    text(dlgX + 20, dlgY + 50, line1, 2, good ? ACCENT : REDC, BG2);
    text(dlgX + 20, dlgY + 85, line2, 1, TEXT1, BG2);
    text(dlgX + 20, dlgY + 120, "Press any key or click", 1, TEXT2, BG2);
    waitAny();
}

// Draws 5 stars; "filled" of them in orange
void stars(int x, int y, int filled) {
    for (int i = 0; i < 5; i++) {
        int cx = x + i * 22, cy = y + 8;
        int pts[20];
        for (int k = 0; k < 10; k++) {
            double r = (k % 2 == 0) ? 9 : 4;
            double a = -1.5708 + k * 0.6283;
            pts[2 * k] = cx + (int)(r * cos(a));
            pts[2 * k + 1] = cy + (int)(r * sin(a));
        }
        setcolor(i < filled ? WARN : EDGE);
        setfillstyle(SOLID_FILL, i < filled ? WARN : BG3);
        fillpoly(10, pts);
    }
}
