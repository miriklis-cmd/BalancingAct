// ReportSheets.h - the sheets of the Excel export (v0.26.4): one sheet per report, built from the same calculations the
// screens and the printout use. Pure code (no Windows calls), unit tested.
#pragma once

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "FishBalanceCore.h"
#include "XlsxWriter.h"

inline std::vector<xlsx::Sheet> BuildReportSheets(const std::vector<Entry>& entries) {
    using namespace xlsx;
    std::vector<Sheet> sheets;
    const bool B = true, S = true;

    // ---- Entries: every line as entered
    {
        Sheet sh; sh.name = L"Entries";
        sh.colWidths = { 12, 24, 24, 10, 10, 12, 36 };
        sh.rows.push_back({ Text(L"Date", B, S), Text(L"Supplier", B, S), Text(L"Species", B, S), Text(L"Kgs", B, S),
                            Text(L"Price", B, S), Text(L"Total", B, S), Text(L"Notes", B, S) });
        for (const Entry& e : entries)
            sh.rows.push_back({ Text(e.date), Text(e.supplier), Text(e.product), Num(e.kgs, Fmt::Kg), Num(e.price, Fmt::Money),
                                Num(e.Total(), Fmt::Money), Text(e.notes) });
        sheets.push_back(sh);
    }

    const std::vector<Entry> reportEntries = WithCanonicalNames(entries); // lyons / Lyons are one group in the reports

    // ---- Overview by Supplier
    {
        Sheet sh; sh.name = L"Overview by Supplier";
        sh.colWidths = { 28, 12, 14 };
        sh.rows.push_back({ Text(L"Supplier", B, S), Text(L"Kgs", B, S), Text(L"Total", B, S) });
        std::vector<std::wstring> keys;
        std::map<std::wstring, double> kgsSum, amtSum;
        for (const Entry& e : reportEntries) {
            if (kgsSum.find(e.supplier) == kgsSum.end()) { kgsSum[e.supplier] = 0; amtSum[e.supplier] = 0; keys.push_back(e.supplier); }
            kgsSum[e.supplier] += e.kgs;
            amtSum[e.supplier] += e.Total();
        }
        std::sort(keys.begin(), keys.end());
        double gk = 0, ga = 0;
        for (const std::wstring& k : keys) {
            sh.rows.push_back({ Text(k), Num(kgsSum[k], Fmt::Kg), Num(amtSum[k], Fmt::Money) });
            gk += kgsSum[k]; ga += amtSum[k];
        }
        sh.rows.push_back({ Text(L"GRAND TOTAL", B, S), Num(gk, Fmt::Kg, B, S), Num(ga, Fmt::Money, B, S) });
        sheets.push_back(sh);
    }

    // ---- By Species (all suppliers)
    {
        Sheet sh; sh.name = L"By Species";
        sh.colWidths = { 28, 12, 14, 12, 18, 14, 14 };
        sh.rows.push_back({ Text(L"Species", B, S), Text(L"Kgs", B, S), Text(L"Total", B, S), Text(L"Avg Price", B, S),
                            Text(L"Weighted Avg Price", B, S), Text(L"Highest Price", B, S), Text(L"Lowest Price", B, S) });
        const SpeciesStatsResult stats = ComputeSpeciesStats(reportEntries);
        for (const SpeciesStat& r : stats.rows)
            sh.rows.push_back({ Text(r.species), Num(r.kgs, Fmt::Kg), Num(r.amt, Fmt::Money), Num(r.avgPrice, Fmt::Money),
                                Num(r.wtdAvgPrice, Fmt::Money), Num(r.maxPrice, Fmt::Money), Num(r.minPrice, Fmt::Money) });
        sh.rows.push_back({ Text(L"GRAND TOTAL", B, S), Num(stats.grandKgs, Fmt::Kg, B, S), Num(stats.grandAmt, Fmt::Money, B, S),
                            Text(L"", B, S), Text(L"", B, S), Text(L"", B, S), Text(L"", B, S) });
        sheets.push_back(sh);
    }

    // ---- Breakdown (Supplier > Species > Price): supplier totals are the major lines (bold, shaded), species totals minor
    {
        Sheet sh; sh.name = L"Breakdown";
        sh.colWidths = { 28, 30, 12, 12, 14 };
        sh.rows.push_back({ Text(L"Supplier", B, S), Text(L"Species", B, S), Text(L"Price", B, S), Text(L"Kgs", B, S), Text(L"Total", B, S) });
        const auto data = BuildBreakdownData(entries);
        double grandKgs = 0, grandAmt = 0;
        for (const auto& sg : data) {
            for (const auto& pg : sg.products) {
                for (const auto& pl : pg.prices)
                    sh.rows.push_back({ Text(sg.supplier), Text(pg.species), Num(pl.price, Fmt::Money), Num(pl.kgs, Fmt::Kg), Num(pl.amt, Fmt::Money) });
                sh.rows.push_back({ Text(sg.supplier), Text(pg.species + L" Total"), Text(L""), Num(pg.totalKgs, Fmt::Kg), Num(pg.totalAmt, Fmt::Money) });
            }
            sh.rows.push_back({ Text(sg.supplier, B, S), Text(L"SUPPLIER TOTAL", B, S), Text(L"", B, S), Num(sg.totalKgs, Fmt::Kg, B, S), Num(sg.totalAmt, Fmt::Money, B, S) });
            grandKgs += sg.totalKgs;
            grandAmt += sg.totalAmt;
        }
        sh.rows.push_back({ Text(L"", B, S), Text(L"GRAND TOTAL", B, S), Text(L"", B, S), Num(grandKgs, Fmt::Kg, B, S), Num(grandAmt, Fmt::Money, B, S) });
        sheets.push_back(sh);
    }
    return sheets;
}
