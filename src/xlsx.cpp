#include "xlsx.hpp"

#include "miniz.h"
#include "util.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <map>
#include <sstream>

namespace {

std::string colName(int idx) {
    std::string s;
    int n = idx + 1;
    while (n > 0) {
        int rem = (n - 1) % 26;
        s.insert(s.begin(), static_cast<char>('A' + rem));
        n = (n - 1) / 26;
    }
    return s;
}

int colIndex(const std::string& ref) {
    int n = 0;
    for (char c : ref) {
        if (c >= 'A' && c <= 'Z') n = n * 26 + (c - 'A' + 1);
        else if (c >= 'a' && c <= 'z') n = n * 26 + (c - 'a' + 1);
        else break;
    }
    return n - 1;
}

std::string getAttr(const std::string& tag, const std::string& name) {
    size_t pos = 0;
    while ((pos = tag.find(name, pos)) != std::string::npos) {
        if (pos > 0 && !std::isspace(static_cast<unsigned char>(tag[pos - 1])) && tag[pos - 1] != '<') {
            pos += name.size();
            continue;
        }
        size_t after = pos + name.size();
        while (after < tag.size() && std::isspace(static_cast<unsigned char>(tag[after]))) ++after;
        if (after >= tag.size() || tag[after] != '=') {
            pos += name.size();
            continue;
        }
        size_t q = after + 1;
        while (q < tag.size() && std::isspace(static_cast<unsigned char>(tag[q]))) ++q;
        if (q >= tag.size() || (tag[q] != '"' && tag[q] != '\'')) {
            pos += name.size();
            continue;
        }
        char quote = tag[q];
        size_t end = tag.find(quote, q + 1);
        if (end == std::string::npos) return "";
        return util::xmlUnescape(tag.substr(q + 1, end - q - 1));
    }
    return "";
}

std::string collectTextTags(const std::string& xml) {
    std::string out;
    size_t pos = 0;
    while (true) {
        size_t t = xml.find("<t", pos);
        if (t == std::string::npos) break;
        if (t + 2 < xml.size() && !std::isspace(static_cast<unsigned char>(xml[t + 2])) && xml[t + 2] != '>' && xml[t + 2] != '/') {
            pos = t + 2;
            continue;
        }
        size_t gt = xml.find('>', t);
        if (gt == std::string::npos) break;
        if (gt > 0 && xml[gt - 1] == '/') {
            pos = gt + 1;
            continue;
        }
        size_t close = xml.find("</t>", gt);
        if (close == std::string::npos) break;
        out += util::xmlUnescape(xml.substr(gt + 1, close - gt - 1));
        pos = close + 4;
    }
    return out;
}

std::string buildSheetXml(const XlsxSheet& sheet) {
    size_t rowCount = sheet.rows.size();
    size_t colCount = 0;
    for (const auto& r : sheet.rows) colCount = std::max(colCount, r.size());
    if (colCount == 0) colCount = 1;
    if (rowCount == 0) rowCount = 1;

    std::vector<int> widths(colCount, 10);
    for (size_t c = 0; c < colCount; ++c) {
        size_t maxLen = 8;
        for (size_t r = 0; r < sheet.rows.size(); ++r) {
            if (c < sheet.rows[r].size()) maxLen = std::max(maxLen, sheet.rows[r][c].size());
        }
        widths[c] = static_cast<int>(std::min<size_t>(maxLen + 3, 48));
    }

    std::ostringstream xml;
    xml << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>";
    xml << "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">";
    xml << "<dimension ref=\"A1:" << colName(static_cast<int>(colCount) - 1) << rowCount << "\"/>";
    xml << "<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>";
    xml << "<sheetFormatPr defaultRowHeight=\"18\"/>";
    xml << "<cols>";
    for (size_t c = 0; c < colCount; ++c) {
        xml << "<col min=\"" << (c + 1) << "\" max=\"" << (c + 1) << "\" width=\"" << widths[c] << "\" customWidth=\"1\"/>";
    }
    xml << "</cols>";
    xml << "<sheetData>";
    for (size_t r = 0; r < sheet.rows.size(); ++r) {
        xml << "<row r=\"" << (r + 1) << "\"";
        if (r == 0) xml << " ht=\"24\" customHeight=\"1\"";
        xml << ">";
        for (size_t c = 0; c < sheet.rows[r].size(); ++c) {
            const std::string& val = sheet.rows[r][c];
            if (val.empty()) continue;
            xml << "<c r=\"" << colName(static_cast<int>(c)) << (r + 1) << "\" s=\"" << (r == 0 ? 1 : 2) << "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">"
                << util::xmlEscape(val) << "</t></is></c>";
        }
        xml << "</row>";
    }
    xml << "</sheetData>";
    xml << "<autoFilter ref=\"A1:" << colName(static_cast<int>(colCount) - 1) << rowCount << "\"/>";
    xml << "</worksheet>";
    return xml.str();
}

std::string sanitizeSheetName(const std::string& name) {
    std::string out;
    for (char c : name) {
        if (c == '[' || c == ']' || c == ':' || c == '*' || c == '?' || c == '/' || c == '\\') continue;
        out.push_back(c);
    }
    if (out.empty()) out = "Sheet";
    if (out.size() > 31) out.resize(31);
    return out;
}

std::string buildStylesXml() {
    return R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
<fonts count="2">
<font><sz val="11"/><color theme="1"/><name val="Calibri"/><family val="2"/></font>
<font><b/><sz val="11"/><color rgb="FFFFFFFF"/><name val="Calibri"/><family val="2"/></font>
</fonts>
<fills count="3">
<fill><patternFill patternType="none"/></fill>
<fill><patternFill patternType="gray125"/></fill>
<fill><patternFill patternType="solid"><fgColor rgb="FF0F172A"/><bgColor indexed="64"/></patternFill></fill>
</fills>
<borders count="2">
<border><left/><right/><top/><bottom/><diagonal/></border>
<border><left style="thin"><color rgb="FFE2E8F0"/></left><right style="thin"><color rgb="FFE2E8F0"/></right><top style="thin"><color rgb="FFE2E8F0"/></top><bottom style="thin"><color rgb="FFE2E8F0"/></bottom><diagonal/></border>
</borders>
<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>
<cellXfs count="3">
<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
<xf numFmtId="0" fontId="1" fillId="2" borderId="1" xfId="0" applyFont="1" applyFill="1" applyBorder="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>
<xf numFmtId="0" fontId="0" fillId="0" borderId="1" xfId="0" applyBorder="1" applyAlignment="1"><alignment vertical="center"/></xf>
</cellXfs>
<cellStyles count="1"><cellStyle name="Normal" xfId="0" builtinId="0"/></cellStyles>
</styleSheet>)";
}

bool zipReadEntry(mz_zip_archive& zip, const std::string& name, std::string& out) {
    int idx = mz_zip_reader_locate_file(&zip, name.c_str(), nullptr, 0);
    if (idx < 0) return false;
    size_t size = 0;
    void* p = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(idx), &size, 0);
    if (!p) return false;
    out.assign(static_cast<const char*>(p), size);
    mz_free(p);
    return true;
}

std::vector<std::vector<std::string>> parseWorksheet(const std::string& xml, const std::vector<std::string>& shared) {
    std::vector<std::vector<std::string>> rows;
    size_t sd = xml.find("<sheetData");
    if (sd == std::string::npos) return rows;
    size_t sdEnd = xml.find("</sheetData>", sd);
    if (sdEnd == std::string::npos) sdEnd = xml.size();
    size_t pos = sd;
    while (true) {
        size_t rowStart = xml.find("<row", pos);
        if (rowStart == std::string::npos || rowStart >= sdEnd) break;
        size_t rowTagEnd = xml.find('>', rowStart);
        if (rowTagEnd == std::string::npos) break;
        if (rowTagEnd > 0 && xml[rowTagEnd - 1] == '/') {
            pos = rowTagEnd + 1;
            continue;
        }
        size_t rowEnd = xml.find("</row>", rowTagEnd);
        if (rowEnd == std::string::npos || rowEnd > sdEnd) rowEnd = sdEnd;
        std::vector<std::string> row;
        int nextCol = 0;
        size_t p = rowTagEnd + 1;
        while (p < rowEnd) {
            size_t cStart = xml.find("<c", p);
            if (cStart == std::string::npos || cStart >= rowEnd) break;
            if (cStart + 2 >= xml.size() || (!std::isspace(static_cast<unsigned char>(xml[cStart + 2])) && xml[cStart + 2] != '>' && xml[cStart + 2] != '/')) {
                p = cStart + 2;
                continue;
            }
            size_t cTagEnd = xml.find('>', cStart);
            if (cTagEnd == std::string::npos || cTagEnd > rowEnd) break;
            std::string tag = xml.substr(cStart, cTagEnd - cStart + 1);
            bool selfClose = tag.size() >= 2 && tag[tag.size() - 2] == '/';
            size_t contentEnd = selfClose ? cTagEnd + 1 : xml.find("</c>", cTagEnd);
            if (contentEnd == std::string::npos || contentEnd > rowEnd) contentEnd = rowEnd;
            std::string content = selfClose ? "" : xml.substr(cTagEnd + 1, contentEnd - cTagEnd - 1);

            int col = nextCol;
            std::string ref = getAttr(tag, "r");
            if (!ref.empty()) {
                int ci = colIndex(ref);
                if (ci >= 0) col = ci;
            }
            nextCol = col + 1;

            std::string type = getAttr(tag, "t");
            std::string value;
            if (type == "inlineStr") {
                value = collectTextTags(content);
            } else {
                size_t vStart = content.find("<v");
                if (vStart != std::string::npos) {
                    size_t vGt = content.find('>', vStart);
                    if (vGt != std::string::npos) {
                        if (vGt > 0 && content[vGt - 1] == '/') {
                            value = "";
                        } else {
                            size_t vEnd = content.find("</v>", vGt);
                            if (vEnd != std::string::npos) value = util::xmlUnescape(content.substr(vGt + 1, vEnd - vGt - 1));
                        }
                    }
                }
                if (type == "s") {
                    int idx = util::parseInt(value, -1);
                    if (idx >= 0 && idx < static_cast<int>(shared.size())) value = shared[idx];
                    else value.clear();
                }
            }
            if (static_cast<int>(row.size()) <= col) row.resize(col + 1);
            row[col] = value;
            p = selfClose ? cTagEnd + 1 : contentEnd + 4;
        }
        bool any = false;
        for (const auto& c : row) if (!c.empty()) { any = true; break; }
        if (any) rows.push_back(row);
        pos = rowEnd + 6;
    }
    return rows;
}

}  // namespace

std::string buildXlsxMemory(const std::vector<XlsxSheet>& sheetsIn, std::string& err) {
    err.clear();
    if (sheetsIn.empty()) {
        err = "Workbook tidak memiliki sheet";
        return "";
    }
    std::vector<XlsxSheet> sheets = sheetsIn;
    for (auto& s : sheets) s.name = sanitizeSheetName(s.name);

    std::ostringstream ct;
    ct << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
       << "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
       << "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
       << "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
       << "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
       << "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
       << "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>";
    for (size_t i = 0; i < sheets.size(); ++i) {
        ct << "<Override PartName=\"/xl/worksheets/sheet" << (i + 1) << ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>";
    }
    ct << "</Types>";

    std::ostringstream wb;
    wb << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
       << "<sheets>";
    for (size_t i = 0; i < sheets.size(); ++i) {
        wb << "<sheet name=\"" << util::xmlEscape(sheets[i].name) << "\" sheetId=\"" << (i + 1) << "\" r:id=\"rId" << (i + 1) << "\"/>";
    }
    wb << "</sheets></workbook>";

    std::ostringstream rels;
    rels << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         << "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    for (size_t i = 0; i < sheets.size(); ++i) {
        rels << "<Relationship Id=\"rId" << (i + 1) << "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet" << (i + 1) << ".xml\"/>";
    }
    rels << "<Relationship Id=\"rId" << (sheets.size() + 1) << "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
         << "</Relationships>";

    std::string rootRels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>
<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>
<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties" Target="docProps/app.xml"/>
</Relationships>)";

    std::string nowIso = util::formatTime(std::time(nullptr), "%Y-%m-%dT%H:%M:%SZ");
    std::string core = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                       "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
                       "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
                       "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
                       "<dc:title>AbsenRFID Data</dc:title><dc:creator>AbsenRFID</dc:creator>"
                       "<dcterms:created xsi:type=\"dcterms:W3CDTF\">" + nowIso + "</dcterms:created>"
                       "<dcterms:modified xsi:type=\"dcterms:W3CDTF\">" + nowIso + "</dcterms:modified>"
                       "</cp:coreProperties>";
    std::string app = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Properties xmlns="http://schemas.openxmlformats.org/officeDocument/2006/extended-properties" xmlns:vt="http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes">
<Application>AbsenRFID</Application>
</Properties>)";

    mz_zip_archive zip;
    std::memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) {
        err = "Gagal membuat arsip XLSX";
        return "";
    }
    auto add = [&](const std::string& name, const std::string& data) -> bool {
        return mz_zip_writer_add_mem(&zip, name.c_str(), data.data(), data.size(), MZ_DEFAULT_COMPRESSION) != MZ_FALSE;
    };
    bool ok = true;
    ok = ok && add("[Content_Types].xml", ct.str());
    ok = ok && add("_rels/.rels", rootRels);
    ok = ok && add("docProps/core.xml", core);
    ok = ok && add("docProps/app.xml", app);
    ok = ok && add("xl/workbook.xml", wb.str());
    ok = ok && add("xl/_rels/workbook.xml.rels", rels.str());
    ok = ok && add("xl/styles.xml", buildStylesXml());
    for (size_t i = 0; i < sheets.size() && ok; ++i) {
        ok = add("xl/worksheets/sheet" + std::to_string(i + 1) + ".xml", buildSheetXml(sheets[i]));
    }
    if (!ok) {
        mz_zip_writer_end(&zip);
        err = "Gagal menulis komponen XLSX";
        return "";
    }
    void* buf = nullptr;
    size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&zip, &buf, &size)) {
        mz_zip_writer_end(&zip);
        err = "Gagal finalisasi arsip XLSX";
        return "";
    }
    std::string out(static_cast<const char*>(buf), size);
    mz_zip_writer_end(&zip);
    mz_free(buf);
    return out;
}

bool writeXlsxFile(const std::string& path, const std::vector<XlsxSheet>& sheets, std::string& err) {
    std::string data = buildXlsxMemory(sheets, err);
    if (data.empty()) return false;
    std::string tmp = path + ".tmp";
    if (!util::writeFile(tmp, data)) {
        err = "Tidak dapat menulis file sementara: " + tmp;
        return false;
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        // fallback: direct write
        if (!util::writeFile(path, data)) {
            err = "Tidak dapat menyimpan file XLSX: " + path;
            return false;
        }
        std::filesystem::remove(tmp, ec);
    }
    return true;
}

bool readXlsxMemory(const std::string& bytes, std::vector<XlsxSheet>& sheets, std::string& err) {
    err.clear();
    sheets.clear();
    if (bytes.size() < 4 || bytes[0] != 'P' || bytes[1] != 'K') {
        err = "File bukan workbook XLSX yang valid";
        return false;
    }
    mz_zip_archive zip;
    std::memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_mem(&zip, bytes.data(), bytes.size(), 0)) {
        err = "Gagal membuka arsip XLSX";
        return false;
    }

    std::vector<std::string> shared;
    std::string ssXml;
    if (zipReadEntry(zip, "xl/sharedStrings.xml", ssXml)) {
        size_t pos = 0;
        while (true) {
            size_t a = ssXml.find("<si", pos);
            if (a == std::string::npos) break;
            size_t gt = ssXml.find('>', a);
            if (gt == std::string::npos) break;
            if (gt > 0 && ssXml[gt - 1] == '/') {
                shared.push_back("");
                pos = gt + 1;
                continue;
            }
            size_t b = ssXml.find("</si>", gt);
            if (b == std::string::npos) break;
            shared.push_back(collectTextTags(ssXml.substr(gt + 1, b - gt - 1)));
            pos = b + 5;
        }
    }

    struct SheetRef { std::string name; std::string target; };
    std::vector<SheetRef> refs;
    std::string wbXml, relsXml;
    if (zipReadEntry(zip, "xl/workbook.xml", wbXml) && zipReadEntry(zip, "xl/_rels/workbook.xml.rels", relsXml)) {
        std::map<std::string, std::string> relMap;
        size_t p = 0;
        while ((p = relsXml.find("<Relationship", p)) != std::string::npos) {
            size_t gt = relsXml.find('>', p);
            if (gt == std::string::npos) break;
            std::string tag = relsXml.substr(p, gt - p + 1);
            std::string id = getAttr(tag, "Id");
            std::string target = getAttr(tag, "Target");
            if (!id.empty() && !target.empty()) relMap[id] = target;
            p = gt + 1;
        }
        p = 0;
        while ((p = wbXml.find("<sheet", p)) != std::string::npos) {
            if (p + 6 < wbXml.size() && !std::isspace(static_cast<unsigned char>(wbXml[p + 6])) && wbXml[p + 6] != '>' && wbXml[p + 6] != '/') {
                p += 6;
                continue;
            }
            size_t gt = wbXml.find('>', p);
            if (gt == std::string::npos) break;
            std::string tag = wbXml.substr(p, gt - p + 1);
            std::string name = getAttr(tag, "name");
            std::string rid = getAttr(tag, "r:id");
            if (rid.empty()) rid = getAttr(tag, "id");
            auto it = relMap.find(rid);
            if (!name.empty() && it != relMap.end()) {
                std::string target = it->second;
                if (!target.empty() && target[0] == '/') target = target.substr(1);
                else if (!util::startsWith(target, "xl/")) target = "xl/" + target;
                refs.push_back({name, target});
            }
            p = gt + 1;
        }
    }
    if (refs.empty()) {
        for (int i = 1; i <= 20; ++i) {
            std::string target = "xl/worksheets/sheet" + std::to_string(i) + ".xml";
            std::string probe;
            if (zipReadEntry(zip, target, probe)) refs.push_back({"Sheet" + std::to_string(i), target});
            else if (i > 1) break;
        }
    }
    if (refs.empty()) {
        mz_zip_reader_end(&zip);
        err = "Tidak menemukan worksheet di dalam XLSX";
        return false;
    }
    for (const auto& ref : refs) {
        std::string xml;
        if (!zipReadEntry(zip, ref.target, xml)) continue;
        XlsxSheet sheet;
        sheet.name = ref.name;
        sheet.rows = parseWorksheet(xml, shared);
        sheets.push_back(std::move(sheet));
    }
    mz_zip_reader_end(&zip);
    if (sheets.empty()) {
        err = "Worksheet kosong atau rusak";
        return false;
    }
    return true;
}

bool readXlsxFile(const std::string& path, std::vector<XlsxSheet>& sheets, std::string& err) {
    std::string bytes;
    if (!util::readFile(path, bytes)) {
        err = "File tidak ditemukan: " + path;
        return false;
    }
    return readXlsxMemory(bytes, sheets, err);
}
