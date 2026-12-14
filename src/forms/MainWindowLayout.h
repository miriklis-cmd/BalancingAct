// MainWindowLayout.h - control helpers, layout and tab switching of the main window
// (forms layer). v0.10.9 (main.cpp split stage 6b): these used to live in main.cpp.
// MakeControl is declared in MainWindowApi.h (the popups use it too).
#pragma once

#include "../PlatformWin.h"

void AddColumn(HWND lv, int idx, LPCWSTR text, int width);
void InitFonts();
void AddButtonGlyphIcon(HWND btn, wchar_t glyph, COLORREF color);
void SetListRowHeight(HWND lv, int heightPx);
void LayoutAll(HWND hwnd);
void ShowTab(int idx);
void FixComboBoxFirstPaint();

// v0.25.29: opt-in paint log (run FishBalanceManager.exe with /paintlog). Writes paintlog.txt in the data folder: which paint /
// erase / size messages the list, the combo boxes, the tab and the main window receive, with timestamps, plus markers from the
// app's own refresh/layout code. Does nothing at all unless /paintlog is on the command line.
void PaintLogInit(HWND mainWnd);

// v0.25.30: the colour of the tab control's page (sampled from the tab itself, so it follows the Windows theme) as a brush.
// Labels (STATIC controls) on the main window return it from WM_CTLCOLORSTATIC so they have no grey bar behind them.
// Returns nullptr until the tab has painted once; the caller then keeps the default look.
HBRUSH TabPageBrush();
HBRUSH TabPageBrushFor(HWND tab);    // v0.25.41: same, for any tab control (the Settings window)
void ForgetTabPageBrush(HWND tab);
void RepaintLabels(); // v0.25.32: invalidate every label so it redraws with the current page colour
void PaintLogNote(const wchar_t* text);
