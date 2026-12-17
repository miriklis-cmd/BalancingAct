// CsvExport.cpp - moved unchanged out of main.cpp in v0.10.4 (split stage 4a).
#include "CsvExport.h"

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <initializer_list>
#include <iomanip>
#include <map>
#include <sstream>
#include <vector>

#include "../data/FishBalanceWin32IO.h"
#include "../core/ReportSheets.h" // v0.26.4: Excel workbook export

// CsvField() lives in FishBalanceCore.h (unchanged logic).

bool ExportToCsv(const std::wstring& path, const std::vector<Entry>& entries, std::wstring* outError) {
    std::string content;
    unsigned char bom[3] = { 0xEF, 0xBB, 0xBF }; // UTF-8 BOM, so Excel reads accents/symbols correctly
    content.append(reinterpret_cast<char*>(bom), 3);

    auto writeLine = [&](const std::wstring& line) {
        content += WToUtf8(line) + "\r\n";
    };
    auto csvRow = [&](std::initializer_list<std::wstring> fields) {
        std::wstring line;
        bool first = true;
        for (auto& fld : fields) {
            if (!first) line += L",";
            line += CsvField(fld);
            first = false;
        }
        writeLine(line);
    };

    writeLine(L"Fish Balance Manager Export");
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::wstringstream ss;
    ss << L"Generated " << std::setfill(L'0')
       << std::setw(4) << st.wYear << L"-" << std::setw(2) << st.wMonth << L"-" << std::setw(2) << st.wDay
       << L" " << std::setw(2) << st.wHour << L":" << std::setw(2) << st.wMinute;
    writeLine(ss.str());
    writeLine(L"");

    writeLine(L"Entries");
    csvRow({ L"Date", L"Supplier", L"Species", L"Kgs", L"Price", L"Total", L"Notes" });
    for (auto& e : entries)
        csvRow({ e.date, e.supplier, e.product, FormatKg(e.kgs), FormatNum(e.price), FormatNum(e.Total()), e.notes });
    writeLine(L"");

    const std::vector<Entry> reportEntries = WithCanonicalNames(entries); // v0.17.0: lyons / Lyons are one group in the reports
    writeLine(L"Overview by Supplier");
    csvRow({ L"Supplier", L"Kgs", L"Total" });
    {
        std::vector<std::wstring> keys;
        std::map<std::wstring, double> kgsSum, amtSum;
        for (auto& e : reportEntries) {
            if (kgsSum.find(e.supplier) == kgsSum.end()) { kgsSum[e.supplier] = 0; amtSum[e.supplier] = 0; keys.push_back(e.supplier); }
            kgsSum[e.supplier] += e.kgs;
            amtSum[e.supplier] += e.Total();
        }
        std::sort(keys.begin(), keys.end());
        double gk = 0, ga = 0;
        for (auto& k : keys) { csvRow({ k, FormatKg(kgsSum[k]), FormatNum(amtSum[k]) }); gk += kgsSum[k]; ga += amtSum[k]; }
        csvRow({ L"GRAND TOTAL", FormatKg(gk), FormatNum(ga) });
    }
    writeLine(L"");

    writeLine(L"By Species (all suppliers)");
    csvRow({ L"Species", L"Kgs", L"Total", L"Avg Price", L"Weighted Avg Price", L"Highest Price", L"Lowest Price" });
    {
        // v0.25.21: the same calculation as the By Species screens (one place, so they cannot drift apart).
        const SpeciesStatsResult stats = ComputeSpeciesStats(reportEntries);
        for (const SpeciesStat& row : stats.rows)
            csvRow({ row.species, FormatKg(row.kgs), FormatNum(row.amt), FormatNum(row.avgPrice), FormatNum(row.wtdAvgPrice),
                     FormatNum(row.maxPrice), FormatNum(row.minPrice) });
        csvRow({ L"GRAND TOTAL", FormatKg(stats.grandKgs), FormatNum(stats.grandAmt), L"", L"", L"", L"" });
    }
    writeLine(L"");

    writeLine(L"Breakdown (Supplier > Species > Price)");
    csvRow({ L"Supplier", L"Species", L"Price", L"Kgs", L"Total" });
    {
        auto data = BuildBreakdownData(entries);
        double grandKgs = 0, grandAmt = 0;
        for (auto& sg : data) {
            for (auto& pg : sg.products) {
                for (auto& pl : pg.prices)
                    csvRow({ sg.supplier, pg.species, FormatNum(pl.price), FormatKg(pl.kgs), FormatNum(pl.amt) });
                csvRow({ sg.supplier, pg.species + L" Total", L"", FormatKg(pg.totalKgs), FormatNum(pg.totalAmt) });
            }
            csvRow({ sg.supplier, L"SUPPLIER TOTAL", L"", FormatKg(sg.totalKgs), FormatNum(sg.totalAmt) });
            grandKgs += sg.totalKgs;
            grandAmt += sg.totalAmt;
        }
        csvRow({ L"", L"GRAND TOTAL", L"", FormatKg(grandKgs), FormatNum(grandAmt) });
    }

    return WriteFileAtomicUtf8(path, content, outError);
}

// v0.26.4: one workbook, one sheet per report (built and unit tested in src/core/ReportSheets.h).
bool ExportToXlsx(const std::wstring& path, const std::vector<Entry>& entries, std::wstring* outError) {
    return WriteFileAtomicUtf8(path, xlsx::BuildWorkbook(BuildReportSheets(entries)), outError);
}

static bool EndsWithNoCase(const std::wstring& s, const wchar_t* tail) {
    const size_t n = wcslen(tail);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; i++)
        if (towlower(s[s.size() - n + i]) != towlower(tail[i])) return false;
    return true;
}

bool ExportReports(const std::wstring& path, const std::vector<Entry>& entries, std::wstring* outError) {
    return EndsWithNoCase(path, L".csv") ? ExportToCsv(path, entries, outError) : ExportToXlsx(path, entries, outError);
}

std::wstring ExportPathWithExtension(const std::wstring& path, unsigned filterIndex) {
    const size_t slash = path.find_last_of(L"\\/");
    const size_t dot = path.find_last_of(L'.');
    if (dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash)) return path; // the user typed an extension
    return path + (filterIndex == 2 ? L".csv" : L".xlsx");
}
