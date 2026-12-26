#include "RtfCompare.h"
#include "RtfParser.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <type_traits>
#include <vector>

std::string gDefaultFontFamily;

namespace Rte {

static RtfColorEntry ResolveColorFromTable(int idx, const RtfDocument& doc, bool* hasValue) {
    const RtfColorEntry* col = ResolveColorEntry(idx, doc.colors);
    *hasValue = (col != nullptr);
    return col ? *col : RtfColorEntry{0, 0, 0};
}

struct TableGroup {
    size_t startIdx;
    size_t rowCount;
    const std::vector<int>& cellxPositions;
};

static std::vector<TableGroup> GroupTables(const RtfDocument& d) {
    std::vector<TableGroup> tables;
    for (size_t i = 0; i < d.elements.size(); ) {
        if (std::holds_alternative<RtfTableRowEntry>(d.elements[i])) {
            size_t start = i;
            const RtfTableRowEntry& firstRow = std::get<RtfTableRowEntry>(d.elements[i]);
            size_t count = 1;
            while (i + count < d.elements.size() &&
                   std::holds_alternative<RtfTableRowEntry>(d.elements[i + count])) {
                count++;
            }
            tables.push_back({start, count, firstRow.cellxPositions});
            i += count;
        } else {
            i++;
        }
    }
    return tables;
}

static std::string NormalizePntextFonts(const std::string& pntextRtf,
        const RtfDocument& doc) {
    std::string result = pntextRtf;
    size_t pos = 0;
    while ((pos = result.find("\\f", pos)) != std::string::npos) {
        size_t endNum = pos + 2;
        while (endNum < result.size() && std::isdigit(static_cast<unsigned char>(result[endNum])))
            endNum++;
        if (endNum > pos + 2) {
            int idx = std::stoi(result.substr(pos + 2, endNum - pos - 2));
            std::string family;
            if (idx >= 0 && idx < static_cast<int>(doc.fonts.size())) {
                family = doc.fonts[static_cast<size_t>(idx)].family;
            }
            if (family.empty()) family = gDefaultFontFamily;
            result.replace(pos, endNum - pos, "<font:" + family + ">");
            pos += result.find(">", pos) - pos + 1;
        } else {
            pos += 2;
        }
    }
    return result;
}

static size_t CountLogical(const RtfDocument& d, const std::vector<TableGroup>& tables) {
    size_t tableRows = 0;
    for (const TableGroup& t : tables) tableRows += t.rowCount;
    return tables.size() + d.elements.size() - tableRows;
}

template<typename T>
static bool CompareField(size_t paraIdx, size_t runIdx, const char* name,
                         const T& a, const T& b,
                         std::string& reason) {
    if (a != b) {
        reason = "Paragraph " + std::to_string(paraIdx) +
                 (runIdx == SIZE_MAX ? "" : " run " + std::to_string(runIdx) + " ") +
                 name + ": " + std::to_string(a) + " vs " + std::to_string(b);
        return true;
    }
    return false;
}

static std::string BuildRunLocation(const std::string& kind, size_t locIdx,
                                     size_t charPos, size_t runA, size_t runB) {
    return kind + " " + std::to_string(locIdx) +
           " char " + std::to_string(charPos) +
           " (runA " + std::to_string(runA) +
            ", runB " + std::to_string(runB) + ")";
}

static bool ReportIntDiff(const std::string& loc, const char* name, int a, int b,
                           std::string& reason) {
    if (a != b) {
        reason = loc + " " + name + ": " + std::to_string(a) + " vs " + std::to_string(b);
        return true;
    }
    return false;
}

template<typename T, typename V>
static bool ReportMemberDiff(const std::string& loc, const char* name,
                              const T& a, const T& b,
                              V T::*member, std::string& reason) {
    if ((a.*member) != (b.*member)) {
        reason = loc + " " + name + ": ";
        if constexpr (std::is_same_v<V, bool>) {
            reason += std::string(a.*member ? "true" : "false") + " vs " + (b.*member ? "true" : "false");
        } else {
            reason += std::to_string(a.*member) + " vs " + std::to_string(b.*member);
        }
        return true;
    }
    return false;
}

static bool ReportResolvedColorDiff(const std::string& loc, const char* name,
                                     int idxA, int idxB,
                                     const RtfDocument& docA, const RtfDocument& docB,
                                     std::string& reason) {
    bool hasA, hasB;
    RtfColorEntry resolvedA = ResolveColorFromTable(idxA, docA, &hasA);
    RtfColorEntry resolvedB = ResolveColorFromTable(idxB, docB, &hasB);
    if (resolvedA.red == resolvedB.red && resolvedA.green == resolvedB.green &&
        resolvedA.blue == resolvedB.blue) {
        return false;
    }
    std::string rgbA = "(" + std::to_string(resolvedA.red) + "," +
        std::to_string(resolvedA.green) + "," + std::to_string(resolvedA.blue) + ")";
    std::string rgbB = "(" + std::to_string(resolvedB.red) + "," +
        std::to_string(resolvedB.green) + "," + std::to_string(resolvedB.blue) + ")";
    std::string boundMsg;
    if (!hasA || !hasB) {
        boundMsg = " [out-of-bounds: A=" + std::to_string(idxA) + "/" +
            std::to_string(docA.colors.size()) + ", B=" + std::to_string(idxB) + "/" +
            std::to_string(docB.colors.size()) + "]";
    }
    reason = loc + " " + name + ": " + std::to_string(idxA) +
        " (" + rgbA + ") vs " + std::to_string(idxB) + " (" + rgbB + ")" + boundMsg;
    return true;
}

static bool CompareFormatSemantic(const RtfRunFormat& fmtA, const RtfRunFormat& fmtB,
    const RtfDocument& docA, const RtfDocument& docB,
    const std::string& loc, int& effFsA, int& effFsB, std::string& reason) {
    if (ReportMemberDiff(loc, "bold", fmtA, fmtB, &RtfRunFormat::bold, reason)) return false;
    if (ReportMemberDiff(loc, "italic", fmtA, fmtB, &RtfRunFormat::italic, reason)) return false;
    if (ReportMemberDiff(loc, "underline", fmtA, fmtB, &RtfRunFormat::underline, reason)) return false;

    // Font — resolve by family and charset; missing \fonttbl ≡ Qt default font
    // gDefaultFontFamily is set on the main thread before the worker is spawned.
    const std::string& defaultFamily = gDefaultFontFamily;
    std::string familyA, familyB;
    int charsetA = 0, charsetB = 0;
    bool hasFontA = fmtA.fontIndex >= 0 && fmtA.fontIndex < static_cast<int>(docA.fonts.size());
    bool hasFontB = fmtB.fontIndex >= 0 && fmtB.fontIndex < static_cast<int>(docB.fonts.size());
    if (hasFontA) {
        familyA = docA.fonts[static_cast<std::size_t>(fmtA.fontIndex)].family;
        charsetA = docA.fonts[static_cast<std::size_t>(fmtA.fontIndex)].fcharset;
    }
    if (hasFontB) {
        familyB = docB.fonts[static_cast<std::size_t>(fmtB.fontIndex)].family;
        charsetB = docB.fonts[static_cast<std::size_t>(fmtB.fontIndex)].fcharset;
    }
    if (familyA.empty()) familyA = defaultFamily;
    if (familyB.empty()) familyB = defaultFamily;
    if ((hasFontA || hasFontB) && familyA != familyB) {
        reason = loc + " fontIndex: " + std::to_string(fmtA.fontIndex) +
            " (" + familyA + ") vs " + std::to_string(fmtB.fontIndex) + " (" + familyB + ")";
        return false;
    }
    if ((hasFontA || hasFontB) && charsetA != charsetB) {
        reason = loc + " fcharset: " + std::to_string(charsetA) +
            " vs " + std::to_string(charsetB);
        return false;
    }

    int effA = fmtA.fontSize > 0 ? fmtA.fontSize : effFsA;
    int effB = fmtB.fontSize > 0 ? fmtB.fontSize : effFsB;
    if (ReportIntDiff(loc, "fontSize", effA, effB, reason)) return false;
    effFsA = effA;
    effFsB = effB;

    // Always resolve — equal indices may point at different colors
    // in different color tables
    if (ReportResolvedColorDiff(loc, "colorIndex", fmtA.colorIndex, fmtB.colorIndex, docA, docB, reason)) return false;
    if (ReportMemberDiff(loc, "superscript", fmtA, fmtB, &RtfRunFormat::superscript, reason)) return false;
    if (ReportMemberDiff(loc, "subscript", fmtA, fmtB, &RtfRunFormat::subscript, reason)) return false;
    if (ReportMemberDiff(loc, "strikeOut", fmtA, fmtB, &RtfRunFormat::strikeOut, reason)) return false;
    if (ReportResolvedColorDiff(loc, "bgColorIndex", fmtA.bgColorIndex, fmtB.bgColorIndex, docA, docB, reason)) return false;
    if (ReportIntDiff(loc, "underlineStyle", static_cast<int>(fmtA.underlineStyle),
                                   static_cast<int>(fmtB.underlineStyle), reason)) return false;
    if (ReportIntDiff(loc, "capitalization", static_cast<int>(fmtA.capitalization),
                                   static_cast<int>(fmtB.capitalization), reason)) return false;
    if (ReportMemberDiff(loc, "upOffset", fmtA, fmtB, &RtfRunFormat::upOffset, reason)) return false;
    if (ReportMemberDiff(loc, "dnOffset", fmtA, fmtB, &RtfRunFormat::dnOffset, reason)) return false;
    if (ReportMemberDiff(loc, "kerning", fmtA, fmtB, &RtfRunFormat::kerning, reason)) return false;
    if (ReportMemberDiff(loc, "expnd", fmtA, fmtB, &RtfRunFormat::expnd, reason)) return false;
    if (fmtA.ulColorIndex != 0 || fmtB.ulColorIndex != 0) {
        if (ReportResolvedColorDiff(loc, "ulColorIndex", fmtA.ulColorIndex, fmtB.ulColorIndex, docA, docB, reason)) return false;
    }
    if (fmtA.highlightIndex != 0 || fmtB.highlightIndex != 0) {
        if (ReportResolvedColorDiff(loc, "highlightIndex", fmtA.highlightIndex, fmtB.highlightIndex, docA, docB, reason)) return false;
    }
    if (ReportMemberDiff(loc, "langId", fmtA, fmtB, &RtfRunFormat::langId, reason)) return false;
    if (ReportMemberDiff(loc, "protected", fmtA, fmtB, &RtfRunFormat::protected_, reason)) return false;
    if (ReportMemberDiff(loc, "isAnchor", fmtA, fmtB, &RtfRunFormat::isAnchor, reason)) return false;
    if (ReportIntDiff(loc, "layoutDirection", static_cast<int>(fmtA.layoutDirection),
                                   static_cast<int>(fmtB.layoutDirection), reason)) return false;
    if (fmtA.anchorHref != fmtB.anchorHref) {
        reason = loc + " anchorHref: '" + fmtA.anchorHref + "' vs '" + fmtB.anchorHref + "'";
        return false;
    }
    return true;
}

static RtfCompareResult CompareRunsSemantic(const std::vector<RtfRun>& runsA,
    const std::vector<RtfRun>& runsB, const RtfDocument& docA, const RtfDocument& docB,
    const std::string& kind, size_t locIdx, int& effFsA, int& effFsB, std::string& reason) {
    // Compare total text
    std::string textA, textB;
    for (const RtfRun& run : runsA) textA += run.text;
    for (const RtfRun& run : runsB) textB += run.text;
    if (textA != textB) {
        reason = kind + " " + std::to_string(locIdx) +
            " text: '" + textA + "' vs '" + textB + "'";
        return RtfCompareResult::StructuralDiff;
    }

    // Walk both run lists, compare formats at each boundary
    size_t idxA = 0, idxB = 0;
    size_t charPos = 0;
    size_t endA = runsA.empty() ? 0 : runsA[0].text.length();
    size_t endB = runsB.empty() ? 0 : runsB[0].text.length();
    while (idxA < runsA.size() || idxB < runsB.size()) {
        size_t nextPos;
        if (idxA >= runsA.size()) nextPos = endB;
        else if (idxB >= runsB.size()) nextPos = endA;
        else nextPos = std::min(endA, endB);

        if (idxA < runsA.size() && idxB < runsB.size()) {
            std::string loc = BuildRunLocation(kind, locIdx, charPos, idxA, idxB);
            if (!CompareFormatSemantic(runsA[idxA].format, runsB[idxB].format,
                    docA, docB, loc, effFsA, effFsB, reason)) {
                return RtfCompareResult::StructuralDiff;
            }
        }

        if (endA == nextPos) {
            idxA++;
            if (idxA < runsA.size()) endA += runsA[idxA].text.length();
        }
        if (endB == nextPos) {
            idxB++;
            if (idxB < runsB.size()) endB += runsB[idxB].text.length();
        }
        charPos = nextPos;
    }
    return RtfCompareResult::Identical;
}

static RtfCompareResult DoCompareDocuments(const RtfDocument& a, const RtfDocument& b,
                                                std::string& reason) {
    // Check for unknown tags
    if (!a.unknownTags.empty()) {
        reason = "Unknown tag in input: " + a.unknownTags.back();
        return RtfCompareResult::UnknownTag;
    }
    if (!b.unknownTags.empty()) {
        reason = "Unknown tag in output: " + b.unknownTags.back();
        return RtfCompareResult::UnknownTag;
    }

    if (ReportIntDiff("Document", "defaultLangId", a.defaultLangId, b.defaultLangId, reason))
        return RtfCompareResult::StructuralDiff;
    if (ReportIntDiff("Document", "viewKind", a.viewKind, b.viewKind, reason))
        return RtfCompareResult::StructuralDiff;
    if (ReportIntDiff("Document", "ucByteCount", a.ucByteCount, b.ucByteCount, reason))
        return RtfCompareResult::StructuralDiff;
    if (ReportIntDiff("Document", "firstBidi", a.firstBidi ? 1 : 0, b.firstBidi ? 1 : 0, reason))
        return RtfCompareResult::StructuralDiff;
    if (ReportIntDiff("Document", "defaultFontIndex", a.defaultFontIndex, b.defaultFontIndex, reason))
        return RtfCompareResult::StructuralDiff;
    if (ReportIntDiff("Document", "defaultTabStopTwips", a.defaultTabStopTwips, b.defaultTabStopTwips, reason))
        return RtfCompareResult::StructuralDiff;
    if (a.oCodePage != b.oCodePage) {
        auto codePageText = [](const std::optional<int>& oPage) {
            return oPage.has_value() ? std::to_string(*oPage) : std::string("absent");
        };
        reason = "Document codePage: " + codePageText(a.oCodePage) +
                 " vs " + codePageText(b.oCodePage);
        return RtfCompareResult::StructuralDiff;
    }

    // Group consecutive table rows into tables for comparison
    const std::vector<TableGroup> tablesA = GroupTables(a);
    const std::vector<TableGroup> tablesB = GroupTables(b);

    // Count logical elements from table groups: tables + (totalElements - tableRowElements)
    if (CountLogical(a, tablesA) != CountLogical(b, tablesB)) {
        reason = "Total logical element count: " + std::to_string(CountLogical(a, tablesA)) +
                  " vs " + std::to_string(CountLogical(b, tablesB));
        return RtfCompareResult::StructuralDiff;
    }

    // Compare element by element
    size_t elemIdxA = 0, elemIdxB = 0;
    size_t tableIdxA = 0, tableIdxB = 0;
    size_t paraIdx = 0, imgIdx = 0;
    int effFontSizeA = 0, effFontSizeB = 0;

    while (elemIdxA < a.elements.size() || elemIdxB < b.elements.size()) {
        // Skip to next logical element (table, paragraph, or image)
        if (tableIdxA < tablesA.size() && tablesA[tableIdxA].startIdx == elemIdxA) {
            if (tableIdxB >= tablesB.size() || tablesB[tableIdxB].startIdx != elemIdxB) {
                reason = "Element type mismatch at position " + std::to_string(tableIdxA) +
                         ": table vs non-table";
                return RtfCompareResult::StructuralDiff;
            }

            // Compare table structure
            const std::vector<int>& cellxA = tablesA[tableIdxA].cellxPositions;
            const std::vector<int>& cellxB = tablesB[tableIdxB].cellxPositions;
            size_t rowCountA = tablesA[tableIdxA].rowCount;
            size_t rowCountB = tablesB[tableIdxB].rowCount;

            if (cellxA.size() != cellxB.size()) {
                reason = "Table " + std::to_string(tableIdxA) +
                         " column count: " + std::to_string(cellxA.size()) +
                         " vs " + std::to_string(cellxB.size());
                return RtfCompareResult::StructuralDiff;
            }
            for (size_t ci = 0; ci < cellxA.size(); ++ci) {
                if (cellxA[ci] != cellxB[ci]) {
                    reason = "Table " + std::to_string(tableIdxA) +
                             " cellx[" + std::to_string(ci) + "]: " +
                             std::to_string(cellxA[ci]) +
                             " vs " + std::to_string(cellxB[ci]);
                    return RtfCompareResult::StructuralDiff;
                }
            }

            if (rowCountA != rowCountB) {
                reason = "Table " + std::to_string(tableIdxA) +
                         " row count: " + std::to_string(rowCountA) +
                         " vs " + std::to_string(rowCountB);
                return RtfCompareResult::StructuralDiff;
            }

            // Compare table alignment
            {
                int alignA = rowCountA > 0 ?
                    static_cast<int>(std::get<RtfTableRowEntry>(a.elements[tablesA[tableIdxA].startIdx]).tableAlignment) : 0;
                int alignB = rowCountB > 0 ?
                    static_cast<int>(std::get<RtfTableRowEntry>(b.elements[tablesB[tableIdxB].startIdx]).tableAlignment) : 0;
                if (alignA != alignB) {
                    reason = "Table " + std::to_string(tableIdxA) +
                             " alignment: " + std::to_string(alignA) +
                             " vs " + std::to_string(alignB);
                    return RtfCompareResult::StructuralDiff;
                }
            }

            // Compare rows
            for (size_t ri = 0; ri < rowCountA; ++ri) {
                const RtfTableRowEntry& rowA = std::get<RtfTableRowEntry>(a.elements[tablesA[tableIdxA].startIdx + ri]);
                const RtfTableRowEntry& rowB = std::get<RtfTableRowEntry>(b.elements[tablesB[tableIdxB].startIdx + ri]);

                if (rowA.oTableLeftPosition != rowB.oTableLeftPosition ||
                    rowA.oTableWidth != rowB.oTableWidth ||
                    rowA.oRowGap != rowB.oRowGap ||
                    rowA.tablePreferredWidth != rowB.tablePreferredWidth) {
                    reason = "Table " + std::to_string(tableIdxA) +
                             " row " + std::to_string(ri) + " width/leftPosition/gap differs";
                    return RtfCompareResult::StructuralDiff;
                }

                if (rowA.cells.size() != rowB.cells.size()) {
                    reason = "Table " + std::to_string(tableIdxA) +
                             " row " + std::to_string(ri) +
                             " cell count: " + std::to_string(rowA.cells.size()) +
                             " vs " + std::to_string(rowB.cells.size());
                    return RtfCompareResult::StructuralDiff;
                }
                for (size_t ci = 0; ci < rowA.cells.size(); ++ci) {
                    const auto& [runsA, fmtA] = rowA.cells[ci];
                    const auto& [runsB, fmtB] = rowB.cells[ci];

                    std::string cellKind = "Table " + std::to_string(tableIdxA) +
                        " row " + std::to_string(ri) + " cell " + std::to_string(ci);
                    int cellEffFsA = 0, cellEffFsB = 0;
                    if (CompareRunsSemantic(runsA, runsB, a, b, cellKind, 0,
                            cellEffFsA, cellEffFsB, reason) != RtfCompareResult::Identical) {
                        return RtfCompareResult::StructuralDiff;
                    }

                    if (fmtA.vertAlign != fmtB.vertAlign) {
                        reason = "Table " + std::to_string(tableIdxA) +
                                 " row " + std::to_string(ri) +
                                 " cell " + std::to_string(ci) +
                                 " vertAlign: " + std::to_string(fmtA.vertAlign) +
                                 " vs " + std::to_string(fmtB.vertAlign);
                        return RtfCompareResult::StructuralDiff;
                    }

                    // Normalize borders: merge row borders into cell borders for comparison.
                    // Width/style compared directly; colors compared after resolving
                    // through each document's color table.
                    {
                        TableCellBorders normA = NormalizeCellBorders(fmtA.borders, rowA.rowBorders);
                        TableCellBorders normB = NormalizeCellBorders(fmtB.borders, rowB.rowBorders);
                        static const char* kSideNames[4] = {"left", "top", "right", "bottom"};
                        bool borderDiff = false;
                        for (TableSide side : kTableSides) {
                            const TableCellBorderMember& m = kBorderMembers.at(side);
                            std::string sideLoc = cellKind + " " + kSideNames[static_cast<int>(side)] + " border";
                            if (normA.*(m.width) != normB.*(m.width)) {
                                reason = sideLoc + " width: " + std::to_string(normA.*(m.width)) +
                                    " vs " + std::to_string(normB.*(m.width));
                                borderDiff = true;
                                break;
                            }
                            if (normA.*(m.style) != normB.*(m.style)) {
                                reason = sideLoc + " style: " + std::to_string(static_cast<int>(normA.*(m.style))) +
                                    " vs " + std::to_string(static_cast<int>(normB.*(m.style)));
                                borderDiff = true;
                                break;
                            }
                            // Always resolve — equal indices may point at different
                            // colors in different color tables
                            if (ReportResolvedColorDiff(sideLoc, "color",
                                normA.*(m.color), normB.*(m.color), a, b, reason)) {
                                borderDiff = true;
                                break;
                            }
                        }
                        if (borderDiff) return RtfCompareResult::StructuralDiff;
                    }

                    // Compare effective padding
                    {
                        bool padDiff = false;
                        for (TableSide side : kTableSides) {
                            int effA = EffectiveCellPadding(fmtA.padding[side], rowA.rowPadding[side]);
                            int effB = EffectiveCellPadding(fmtB.padding[side], rowB.rowPadding[side]);
                            if (effA != effB) { padDiff = true; break; }
                        }
                        if (padDiff) {
                            reason = "Table " + std::to_string(tableIdxA) +
                                      " row " + std::to_string(ri) +
                                      " cell " + std::to_string(ci) + " padding differs";
                            return RtfCompareResult::StructuralDiff;
                        }
                    }

                    if (ReportResolvedColorDiff(cellKind, "shadingColor",
                            fmtA.shadingColor, fmtB.shadingColor, a, b, reason)) {
                        return RtfCompareResult::StructuralDiff;
                    }

                    if (fmtA.preferredWidth != fmtB.preferredWidth) {
                        reason = cellKind + " preferredWidth: " +
                                 std::to_string(fmtA.preferredWidth.value) + "/" +
                                 std::to_string(fmtA.preferredWidth.type) + " vs " +
                                 std::to_string(fmtB.preferredWidth.value) + "/" +
                                 std::to_string(fmtB.preferredWidth.type);
                        return RtfCompareResult::StructuralDiff;
                    }
                }
            }

            tableIdxA++;
            tableIdxB++;
            elemIdxA += rowCountA;
            elemIdxB += rowCountB;
        } else {
            // Non-table element
            bool isParaA = elemIdxA < a.elements.size() && std::holds_alternative<RtfParagraph>(a.elements[elemIdxA]);
            bool isParaB = elemIdxB < b.elements.size() && std::holds_alternative<RtfParagraph>(b.elements[elemIdxB]);
            bool isImgA = elemIdxA < a.elements.size() && std::holds_alternative<RtfImage>(a.elements[elemIdxA]);
            bool isImgB = elemIdxB < b.elements.size() && std::holds_alternative<RtfImage>(b.elements[elemIdxB]);

            if (isParaA != isParaB || isImgA != isImgB) {
                reason = "Element type mismatch at position " + std::to_string(elemIdxA);
                return RtfCompareResult::StructuralDiff;
            }

            if (isImgA && isImgB) {
                const RtfImage& imgA = std::get<RtfImage>(a.elements[elemIdxA]);
                const RtfImage& imgB = std::get<RtfImage>(b.elements[elemIdxB]);
                if (CompareImage(imgIdx, imgA, imgB, reason)) return RtfCompareResult::StructuralDiff;
                imgIdx++;
                elemIdxA++;
                elemIdxB++;
            } else if (isParaA && isParaB) {
                const RtfParagraph& paraA = std::get<RtfParagraph>(a.elements[elemIdxA]);
                const RtfParagraph& paraB = std::get<RtfParagraph>(b.elements[elemIdxB]);

                if (CompareField(paraIdx, SIZE_MAX, "alignment",
                                  paraA.format.alignment, paraB.format.alignment, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "leftIndent",
                                  paraA.format.leftIndent, paraB.format.leftIndent, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "firstLineIndent",
                                  paraA.format.firstLineIndent, paraB.format.firstLineIndent, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "rightIndent",
                                  paraA.format.rightIndent, paraB.format.rightIndent, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "spaceBefore",
                                  paraA.format.spaceBefore, paraB.format.spaceBefore, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "spaceAfter",
                                  paraA.format.spaceAfter, paraB.format.spaceAfter, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "lineHeight",
                                  paraA.format.lineHeight, paraB.format.lineHeight, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "slMult",
                                   paraA.format.slMult, paraB.format.slMult, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "keep",
                                   paraA.format.keep, paraB.format.keep, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "keepNext",
                                   paraA.format.keepNext, paraB.format.keepNext, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "noWidCtlPar",
                                   paraA.format.noWidCtlPar, paraB.format.noWidCtlPar, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "noLine",
                                   paraA.format.noLine, paraB.format.noLine, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "layoutDirection",
                                   static_cast<int>(paraA.format.layoutDirection),
                                   static_cast<int>(paraB.format.layoutDirection), reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "borderBetween",
                                   paraA.format.borderBetween, paraB.format.borderBetween, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "shading",
                                   paraA.format.shading, paraB.format.shading, reason)) return RtfCompareResult::StructuralDiff;
                // Always resolve — equal indices may point at different colors
                // in different color tables
                if (ReportResolvedColorDiff("Paragraph " + std::to_string(paraIdx), "fillColorIndex",
                        paraA.format.fillColorIndex, paraB.format.fillColorIndex, a, b, reason)) return RtfCompareResult::StructuralDiff;
                if (ReportResolvedColorDiff("Paragraph " + std::to_string(paraIdx), "backColorIndex",
                        paraA.format.backColorIndex, paraB.format.backColorIndex, a, b, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "shadingPattern",
                                   static_cast<int>(paraA.format.shadingPattern),
                                   static_cast<int>(paraB.format.shadingPattern), reason)) return RtfCompareResult::StructuralDiff;
                {
                    const char* sideNames[4] = {"left", "top", "right", "bottom"};
                    for (size_t s = 0; s < 4; ++s) {
                        const std::string loc = "Paragraph " + std::to_string(paraIdx) +
                                                " border " + sideNames[s];
                        if (ReportIntDiff(loc, "style",
                                static_cast<int>(paraA.format.borders[s].style),
                                static_cast<int>(paraB.format.borders[s].style), reason)) return RtfCompareResult::StructuralDiff;
                        if (ReportIntDiff(loc, "width", paraA.format.borders[s].width,
                                paraB.format.borders[s].width, reason)) return RtfCompareResult::StructuralDiff;
                        if (ReportResolvedColorDiff(loc, "colorIndex", paraA.format.borders[s].colorIndex,
                                paraB.format.borders[s].colorIndex, a, b, reason)) return RtfCompareResult::StructuralDiff;
                        if (ReportIntDiff(loc, "spacing", paraA.format.borders[s].spacing,
                                paraB.format.borders[s].spacing, reason)) return RtfCompareResult::StructuralDiff;
                    }
                }
                if (CompareField(paraIdx, SIZE_MAX, "listId",
                                  paraA.listId, paraB.listId, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "listLevel",
                                  paraA.listLevel, paraB.listLevel, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "listStyle",
                                   static_cast<int>(paraA.listStyle), static_cast<int>(paraB.listStyle), reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "defaultFontIndex",
                                     paraA.defaultFontIndex, paraB.defaultFontIndex, reason)) return RtfCompareResult::StructuralDiff;
                if (CompareField(paraIdx, SIZE_MAX, "defaultTabStopTwips",
                                     paraA.defaultTabStopTwips, paraB.defaultTabStopTwips, reason)) return RtfCompareResult::StructuralDiff;
                if (paraA.format.tabStops.size() != paraB.format.tabStops.size()) {
                    reason = "Paragraph " + std::to_string(paraIdx) +
                             " tabStops count: " + std::to_string(paraA.format.tabStops.size()) +
                             " vs " + std::to_string(paraB.format.tabStops.size());
                    return RtfCompareResult::StructuralDiff;
                }
                for (size_t t = 0; t < paraA.format.tabStops.size(); ++t) {
                    if (paraA.format.tabStops[t] != paraB.format.tabStops[t]) {
                        reason = "Paragraph " + std::to_string(paraIdx) +
                                 " tabStops[" + std::to_string(t) +
                                 "]: position(" + std::to_string(paraA.format.tabStops[t].position) +
                                 "/" + std::to_string(paraB.format.tabStops[t].position) +
                                 ") align(" + std::to_string(paraA.format.tabStops[t].alignment) +
                                 "/" + std::to_string(paraB.format.tabStops[t].alignment) +
                                 ") leader(" + std::to_string(static_cast<int>(paraA.format.tabStops[t].leader)) +
                                 "/" + std::to_string(static_cast<int>(paraB.format.tabStops[t].leader)) + ")";
                        return RtfCompareResult::StructuralDiff;
                    }
                }

                // Compare pntext structural metadata (font-index-independent)
                {
                    std::string normA = NormalizePntextFonts(paraA.pntextRtf, a);
                    std::string normB = NormalizePntextFonts(paraB.pntextRtf, b);
                    if (normA != normB) {
                        if (!paraA.pntextRtf.empty() && paraB.pntextRtf.empty()) {
                            reason = "Paragraph " + std::to_string(paraIdx) +
                                     " \\pntext present in A but missing in B";
                            return RtfCompareResult::StructuralDiff;
                        }
                        if (paraA.pntextRtf.empty() && !paraB.pntextRtf.empty()) {
                            reason = "Paragraph " + std::to_string(paraIdx) +
                                     " \\pntext missing in A but present in B";
                            return RtfCompareResult::StructuralDiff;
                        }
                        reason = "Paragraph " + std::to_string(paraIdx) +
                                 " \\pntext content differs: '" + normA +
                                 "' vs '" + normB + "'";
                        return RtfCompareResult::StructuralDiff;
                    }
                }

                if (CompareRunsSemantic(paraA.runs, paraB.runs, a, b,
                        "Paragraph", paraIdx, effFontSizeA, effFontSizeB,
                        reason) != RtfCompareResult::Identical) {
                    return RtfCompareResult::StructuralDiff;
                }

                paraIdx++;
                elemIdxA++;
                elemIdxB++;
            } else {
                break;
            }
        }
    }

    return RtfCompareResult::Identical;
}

static std::pair<RtfCompareResult, std::string> DoCompareParse(
        const std::string& rtfA, const std::string& rtfB) {
    std::string localReason;
    RtfDocument docA = RtfParser{}.Parse(rtfA);
    RtfDocument docB = RtfParser{}.Parse(rtfB);
    RtfCompareResult result = DoCompareDocuments(docA, docB, localReason);
    return {result, std::move(localReason)};
}

RtfCompareResult CompareRtf(const std::string& rtfA, const std::string& rtfB,
                               std::string& reason) {
    auto [compareResult, localReason] = DoCompareParse(rtfA, rtfB);
    reason = std::move(localReason);
    return compareResult;
}

static const char* ImageFormatName(RtfImageFormat fmt) {
    switch (fmt) {
        case RtfImageFormat::Jpeg:    return "jpeg";
        case RtfImageFormat::Png:     return "png";
        case RtfImageFormat::Bmp:     return "bmp";
        case RtfImageFormat::Unknown:
        default:                      return "unknown";
    }
}

bool CompareImage(size_t idx, const RtfImage& a, const RtfImage& b,
                   std::string& reason) {
    if (a.format != b.format) {
        reason = "Image " + std::to_string(idx) +
                 " format: " + ImageFormatName(a.format) + " vs " + ImageFormatName(b.format);
        return true;
    }
    // Compare hex-encoded RTF data (semantic comparison — ignores dimension/scale changes)
    // This enables byte-identical roundtrip for the image binary content.
    if (a.rtfPictHex != b.rtfPictHex) {
        reason = "Image " + std::to_string(idx) + " hex data mismatch";
        return true;
    }
    // Dimensions and scale are intentionally NOT compared — they may change during
    // document editing (resize, paste/drop re-encode) but the image content is identical.
    return false;
}

} // namespace Rte
