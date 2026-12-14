// SettingsWindow.h - the modal Tools > Settings window (forms layer), v0.22.0.
// Three tabs: Email (method, Gmail account/sign-in, wording), Backups & prices (backup rhythm, price-flag
// sensitivity), Data folder & about. OK saves everything to settings.txt; Cancel changes nothing.
#pragma once
#include "../PlatformWin.h"

// Opens the window (disables the main window until it closes). Does nothing if it is already open.
void OpenSettingsWindow();

// The open Settings window, or nullptr (v0.25.46: the message loop uses it so Enter clicks OK).
HWND SettingsWindowHandle();
