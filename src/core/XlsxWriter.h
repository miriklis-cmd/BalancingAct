// XlsxWriter.h - a small, dependency-free writer for Excel (.xlsx) workbooks (v0.26.4).
// An .xlsx file is a zip of XML files. This writes the zip "stored" (no compression - these workbooks are small) with the
// few parts Excel needs: sheets, a style table (bold, shading, number formats) and the workbook list. Text is always written
// as a plain string, never as a formula, so a supplier or note starting with "=" cannot run anything in Excel.
// Pure code (no Windows calls), unit tested; the file itself is written by the caller.
#pragma once

#include <cstdint>
#include <cstdio>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace xlsx {

enum class Fmt { General = 0, Money = 1, Kg = 2 }; // Money = 0.00, Kg = 0.0

struct Cell {
    bool isNumber = false;
    std::wstring text;   // when !isNumber
    double number = 0;   // when isNumber
    bool bold = false;
    bool shaded = false; // light grey-blue background
    Fmt fmt = Fmt::General;
};

inline Cell Text(const std::wstring& t, bool bold = false, bool shaded = false) {
    Cell c; c.text = t; c.bold = bold; c.shaded = shaded; return c;
}
inline Cell Num(double v, Fmt f, bool bold = false, bool shaded = false) {
    Cell c; c.isNumber = true; c.number = v; c.fmt = f; c.bold = bold; c.shaded = shaded; return c;
}

struct Sheet {
    std::wstring name;
    std::vector<std::vector<Cell>> rows;
    std::vector<double> colWidths; // in characters; may be shorter than the widest row
    bool freezeTopRow = true;
};

// ---- text helpers -----------------------------------------------------------------------------------------------

inline std::string Utf8(const std::wstring& w) {
    std::string o;
    for (size_t i = 0; i < w.size(); ++i) {
        uint32_t c = static_cast<uint32_t>(w[i]);
        if (sizeof(wchar_t) == 2 && c >= 0xD800 && c <= 0xDBFF && i + 1 < w.size()) { // UTF-16 surrogate pair
            const uint32_t lo = static_cast<uint32_t>(w[i + 1]);
            if (lo >= 0xDC00 && lo <= 0xDFFF) { c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00); ++i; }
        }
        if (c < 0x80) o += static_cast<char>(c);
        else if (c < 0x800) { o += static_cast<char>(0xC0 | (c >> 6)); o += static_cast<char>(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += static_cast<char>(0xE0 | (c >> 12)); o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); o += static_cast<char>(0x80 | (c & 0x3F)); }
        else { o += static_cast<char>(0xF0 | (c >> 18)); o += static_cast<char>(0x80 | ((c >> 12) & 0x3F)); o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); o += static_cast<char>(0x80 | (c & 0x3F)); }
    }
    return o;
}

// Escapes for XML and drops characters XML 1.0 cannot hold (control characters other than tab / newline / return).
inline std::wstring XmlText(const std::wstring& s) {
    std::wstring o;
    for (wchar_t ch : s) {
        const uint32_t c = static_cast<uint32_t>(ch);
        if (c < 0x20 && c != 9 && c != 10 && c != 13) continue;
        if (c == 0xFFFE || c == 0xFFFF) continue;
        switch (ch) {
            case L'&': o += L"&amp;"; break;
            case L'<': o += L"&lt;"; break;
            case L'>': o += L"&gt;"; break;
            case L'"': o += L"&quot;"; break;
            default: o += ch;
        }
    }
    return o;
}

// A legal Excel sheet name: at most 31 characters, none of  [ ] : * ? / \ , not empty.
inline std::wstring SheetName(const std::wstring& in, size_t index) {
    std::wstring o;
    for (wchar_t c : in) {
        if (c == L'[' || c == L']' || c == L':' || c == L'*' || c == L'?' || c == L'/' || c == L'\\') c = L' ';
        if (static_cast<uint32_t>(c) < 0x20) continue;
        o += c;
    }
    while (!o.empty() && (o.front() == L' ' || o.front() == L'\'')) o.erase(o.begin());
    while (!o.empty() && (o.back() == L' ' || o.back() == L'\'')) o.pop_back();
    if (o.size() > 31) o.resize(31);
    if (o.empty()) o = L"Sheet" + std::to_wstring(index + 1);
    return o;
}

inline std::string ColumnLetters(size_t zeroBased) { // 0 -> A, 25 -> Z, 26 -> AA
    std::string s;
    size_t n = zeroBased + 1;
    while (n > 0) { const size_t r = (n - 1) % 26; s.insert(s.begin(), static_cast<char>('A' + r)); n = (n - 1) / 26; }
    return s;
}

inline std::string NumberText(double v) {
    std::ostringstream os;
    os.imbue(std::locale::classic()); // always a "." decimal point, whatever the PC's regional settings
    os.precision(15);
    os << v;
    return os.str();
}

// ---- style table --------------------------------------------------------------------------------------------------
// cellXfs index = fmt * 4 + (shaded ? 2 : 0) + (bold ? 1 : 0)   (3 formats x 4 = 12 styles)
inline int StyleIndex(const Cell& c) { return static_cast<int>(c.fmt) * 4 + (c.shaded ? 2 : 0) + (c.bold ? 1 : 0); }

inline std::string StylesXml() {
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"0.0\"/></numFmts>"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFE3E8F1\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"12\">";
    const int numFmtIds[3] = { 0, 2, 164 };
    for (int f = 0; f < 3; ++f)
        for (int s = 0; s < 4; ++s) {
            const bool bold = (s & 1) != 0, shaded = (s & 2) != 0;
            x += "<xf numFmtId=\"" + std::to_string(numFmtIds[f]) + "\" fontId=\"" + (bold ? "1" : "0") + "\" fillId=\"" + (shaded ? "2" : "0") +
                 "\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFont=\"1\" applyFill=\"1\"/>";
        }
    x += "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
    return x;
}

inline std::string SheetXml(const Sheet& sh) {
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">";
    if (sh.freezeTopRow)
        x += "<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/>"
             "<selection pane=\"bottomLeft\"/></sheetView></sheetViews>";
    x += "<sheetFormatPr defaultRowHeight=\"15\"/>";
    if (!sh.colWidths.empty()) {
        x += "<cols>";
        for (size_t i = 0; i < sh.colWidths.size(); ++i)
            x += "<col min=\"" + std::to_string(i + 1) + "\" max=\"" + std::to_string(i + 1) + "\" width=\"" + NumberText(sh.colWidths[i]) + "\" customWidth=\"1\"/>";
        x += "</cols>";
    }
    x += "<sheetData>";
    for (size_t r = 0; r < sh.rows.size(); ++r) {
        x += "<row r=\"" + std::to_string(r + 1) + "\">";
        for (size_t c = 0; c < sh.rows[r].size(); ++c) {
            const Cell& cell = sh.rows[r][c];
            const std::string ref = ColumnLetters(c) + std::to_string(r + 1);
            const std::string style = " s=\"" + std::to_string(StyleIndex(cell)) + "\"";
            if (cell.isNumber) {
                x += "<c r=\"" + ref + "\"" + style + "><v>" + NumberText(cell.number) + "</v></c>";
            } else if (cell.text.empty()) {
                x += "<c r=\"" + ref + "\"" + style + "/>";
            } else {
                x += "<c r=\"" + ref + "\"" + style + " t=\"inlineStr\"><is><t xml:space=\"preserve\">" + Utf8(XmlText(cell.text)) + "</t></is></c>";
            }
        }
        x += "</row>";
    }
    x += "</sheetData></worksheet>";
    return x;
}

// ---- zip (stored) -------------------------------------------------------------------------------------------------

inline uint32_t Crc32(const std::string& data) {
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        made = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : data) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

struct ZipFile { std::string name; std::string data; };

inline void Put16(std::string& o, uint32_t v) { o += static_cast<char>(v & 0xFF); o += static_cast<char>((v >> 8) & 0xFF); }
inline void Put32(std::string& o, uint32_t v) { Put16(o, v & 0xFFFF); Put16(o, (v >> 16) & 0xFFFF); }

inline std::string BuildZip(const std::vector<ZipFile>& files) {
    std::string out, central;
    for (const ZipFile& f : files) {
        const uint32_t crc = Crc32(f.data);
        const uint32_t offset = static_cast<uint32_t>(out.size());
        const uint32_t size = static_cast<uint32_t>(f.data.size());
        const uint32_t dosTime = 0, dosDate = 0x0021; // 1980-01-01 00:00
        Put32(out, 0x04034b50); Put16(out, 20); Put16(out, 0); Put16(out, 0); Put16(out, dosTime); Put16(out, dosDate);
        Put32(out, crc); Put32(out, size); Put32(out, size); Put16(out, static_cast<uint32_t>(f.name.size())); Put16(out, 0);
        out += f.name; out += f.data;
        Put32(central, 0x02014b50); Put16(central, 20); Put16(central, 20); Put16(central, 0); Put16(central, 0);
        Put16(central, dosTime); Put16(central, dosDate); Put32(central, crc); Put32(central, size); Put32(central, size);
        Put16(central, static_cast<uint32_t>(f.name.size())); Put16(central, 0); Put16(central, 0); Put16(central, 0); Put16(central, 0);
        Put32(central, 0); Put32(central, offset);
        central += f.name;
    }
    const uint32_t cdOffset = static_cast<uint32_t>(out.size());
    out += central;
    Put32(out, 0x06054b50); Put16(out, 0); Put16(out, 0);
    Put16(out, static_cast<uint32_t>(files.size())); Put16(out, static_cast<uint32_t>(files.size()));
    Put32(out, static_cast<uint32_t>(central.size())); Put32(out, cdOffset); Put16(out, 0);
    return out;
}

// ---- the workbook -------------------------------------------------------------------------------------------------

inline std::string BuildWorkbook(const std::vector<Sheet>& sheets) {
    std::vector<ZipFile> files;
    std::string types = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
    for (size_t i = 0; i < sheets.size(); ++i)
        types += "<Override PartName=\"/xl/worksheets/sheet" + std::to_string(i + 1) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>";
    types += "</Types>";
    files.push_back({ "[Content_Types].xml", types });

    files.push_back({ "_rels/.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>" });

    std::string wb = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    std::string rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    for (size_t i = 0; i < sheets.size(); ++i) {
        const std::string n = std::to_string(i + 1);
        wb += "<sheet name=\"" + Utf8(XmlText(SheetName(sheets[i].name, i))) + "\" sheetId=\"" + n + "\" r:id=\"rId" + n + "\"/>";
        rels += "<Relationship Id=\"rId" + n + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet" + n + ".xml\"/>";
        files.push_back({ "xl/worksheets/sheet" + n + ".xml", SheetXml(sheets[i]) });
    }
    wb += "</sheets></workbook>";
    rels += "<Relationship Id=\"rId" + std::to_string(sheets.size() + 1) + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/></Relationships>";
    files.push_back({ "xl/workbook.xml", wb });
    files.push_back({ "xl/_rels/workbook.xml.rels", rels });
    files.push_back({ "xl/styles.xml", StylesXml() });
    return BuildZip(files);
}

} // namespace xlsx
