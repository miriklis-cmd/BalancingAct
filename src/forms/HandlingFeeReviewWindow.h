// HandlingFeeReviewWindow.h - "Handling fees?" tick list shown by the Win32 Finalize Day popup (forms layer), v0.25.17.
// Lists the priced entries from the holder suppliers (default Inlet Co) so the handling fees can be ticked. Same design as the
// WinUI Finalize review: ticked = handling fee, unticked = sale; rows whose kg match the day's $0 rows come pre-ticked.
#pragma once
#include "../PlatformWin.h" // HWND (this header names it; the Email notes header does not)
#include "../core/FishBalanceCore.h"
#include <set>
#include <string>
#include <vector>

// Modal over `owner` (the Finalize popup): `owner` is disabled while it is open and re-enabled on every way out; the main window
// is never touched. `rows` = indexes into `entries` to list; `suggested` = the subset to tick first. Returns true on Finalize
// (`ticked` holds the indexes left ticked), false on Cancel / close / if the window could not be opened (nothing is changed).
bool ShowHandlingFeeReview(HWND owner, const std::vector<Entry>& entries, const std::vector<size_t>& rows,
                           const std::set<size_t>& suggested, const std::wstring& holderNames, std::set<size_t>& ticked);
