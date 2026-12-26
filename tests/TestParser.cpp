#include <QApplication>
#include <QtTest>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "RtfInputReader.h"
#include "RtfParser.h"

using namespace Rte;

namespace {

template<typename Exception, typename F>
static bool Throws(F&& fn) {
    try {
        fn();
    } catch (const Exception&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

// QVERIFY cannot be used in a value-returning helper, so a violated
// precondition throws; QTest reports the exception as a test failure.
const RtfParagraph& OnlyParagraph(const RtfDocument& doc) {
    if (doc.elements.size() != 1 || !std::holds_alternative<RtfParagraph>(doc.elements[0]))
        throw std::runtime_error("expected exactly one paragraph");
    return std::get<RtfParagraph>(doc.elements[0]);
}

const RtfTableRowEntry& OnlyTableRow(const RtfDocument& doc) {
    if (doc.elements.size() != 1 || !std::holds_alternative<RtfTableRowEntry>(doc.elements[0]))
        throw std::runtime_error("expected exactly one table row");
    return std::get<RtfTableRowEntry>(doc.elements[0]);
}

} // namespace

class TestParser : public QObject {
    Q_OBJECT

private slots:
    void ConsecutiveUlColorIndex();
    void ConsecutiveUlColorIndexWithText();
    void ConsecutiveLangId();
    void ConsecutiveLangIdWithText();
    void ConsecutiveHighlightIndex();
    void ConsecutiveHighlightIndexWithText();
    void EscapedBackslash();
    void EscapedBackslashWithBraces();
    void EmptyParagraphsPreserved();
    void WhitespaceAfterToggleOff();
    void UlNone();
    void UcSkipChars();
    void UcSkipCharsGroupScoped();
    void StarGroupSkippedSilently();
    void NegativeArgNoSpace();
    void NegativeArgUnicode();
    void SurrogatePairWithFallbackBetween();
    void SurrogatePairNegativeForm();
    void SurrogatePairUc2Fallback();
    void TableWithLeadingEmptyCell();
    void TableWithMiddleEmptyCell();
    void TableSingleIntblMultipleCells();
    void TableSingleIntblEmptyTrailingCell();
    void TableOrderingParagraphTableParagraph();
    void TableOrderingPTPTP();
    void HyperlinkExternalUrl();
    void HyperlinkInternalBookmark();
    void HyperlinkWithBold();
    void NegativeFirstLineIndent();
    void FontSizeZeroParse();
    void NegativeExpndParse();
    void ExpndQuarterPointsNormalized();
    void NegativeFontSizeRejected();
    void AsciiHelpersLocaleIndependent();
    void HexEscapeControlCharPresent();
    void ListnameQuotedStringSkipped();
    void PaginationFlagsParseAndReset();
    void ParagraphDirectionParseAndReset();
    void CharDirectionParse();
    void NoSuperSubClearsSuperAndSub();
    void WordUnderlineParse();
    void ParaBorderBottomDoubleParse();
    void ParaBorderMultipleSidesParse();
    void ParaBorderResetByPard();
    void ParaBorderBoxParse();
    void ParaBorderExoticStyleParse();
    void ParaBorderBetweenParse();
    void ParaShadingSolidParse();
    void ParaShadingPartialParse();
    void ParaShadingCbpatOnlyParse();
    void ParaShadingPatternParse();
    void TabLeaderDotsParse();
    void TabLeaderOtherParse();
    void DefaultDeftabTwips();
    void DeepNestingThrows();
    void IntegerOverflowThrows();
    void MalformedInputThrows();
    void ColortblMissingTrailingSemicolon();
    void NestedTableThrows();
    void RaggedTableParses();
    void OnlyParagraphThrowsOnMismatch();
};

void TestParser::ConsecutiveUlColorIndex() {
    // \ulc0\ulc1 — no intervening text — the format should be ulColorIndex=1
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\ul\ulc0\ulc1 Underlined}\ul0\ulc0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    // Only one run with text "Underlined" and ulColorIndex=1
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.ulColorIndex, 1);
        }
    }
}

void TestParser::ConsecutiveUlColorIndexWithText() {
    // \ulc0 A\ulc1 B — two separate runs with different underline colors
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\ul\ulc0 A \ulc1 B}\ul0\ulc0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    // Find runs with correct ulColorIndex
    bool foundColor0 = false, foundColor1 = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find('A') != std::string::npos && run.text.find('B') == std::string::npos) {
            QCOMPARE(run.format.ulColorIndex, 0);
            foundColor0 = true;
        }
        if (run.text.find('B') != std::string::npos) {
            QCOMPARE(run.format.ulColorIndex, 1);
            foundColor1 = true;
        }
    }
    QVERIFY(foundColor0);
    QVERIFY(foundColor1);
}

void TestParser::ConsecutiveLangId() {
    // \lang1033\lang2057 — no intervening text — the format should be langId=2057
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\lang1033\lang2057 English}\lang0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.langId, 2057);
        }
    }
}

void TestParser::ConsecutiveLangIdWithText() {
    // \lang1033 A\lang2057 B — two separate runs with different language IDs
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\lang1033 US \lang2057 UK}\lang0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    bool found1033 = false, found2057 = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("US") != std::string::npos && run.text.find("UK") == std::string::npos) {
            QCOMPARE(run.format.langId, 1033);
            found1033 = true;
        }
        if (run.text.find("UK") != std::string::npos) {
            QCOMPARE(run.format.langId, 2057);
            found2057 = true;
        }
    }
    QVERIFY(found1033);
    QVERIFY(found2057);
}

void TestParser::ConsecutiveHighlightIndex() {
    // \highlight0\highlight2 — no intervening text — the format should be highlightIndex=2
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\highlight0\highlight2 Highlighted}\highlight0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.highlightIndex, 2);
        }
    }
}

void TestParser::ConsecutiveHighlightIndexWithText() {
    // \highlight1 A\highlight2 B — two separate runs with different highlight colors
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\highlight1 First \highlight2 Second}\highlight0\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    bool foundH1 = false, foundH2 = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("First") != std::string::npos && run.text.find("Second") == std::string::npos) {
            QCOMPARE(run.format.highlightIndex, 1);
            foundH1 = true;
        }
        if (run.text.find("Second") != std::string::npos) {
            QCOMPARE(run.format.highlightIndex, 2);
            foundH2 = true;
        }
    }
    QVERIFY(foundH1);
    QVERIFY(foundH2);
}

void TestParser::EscapedBackslash() {
    // \\ produces a literal backslash character
    std::string rtfA = R"({\rtf1\ansi\deff0 Path: C:\\Users\\test\par})";
    RtfDocument doc = RtfParser{}.Parse(rtfA);
    const RtfParagraph& para = OnlyParagraph(doc);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("C:\\Users\\test") != std::string::npos) {
            found = true;
            break;
        }
    }
    QVERIFY(found);
}

void TestParser::EscapedBackslashWithBraces() {
    // \\{ and \\} produce literal \{ and \} (not backslash + group delimiter)
    std::string rtfA = R"({\rtf1\ansi\deff0 Set: K[x]\\{0\\}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtfA);
    const RtfParagraph& para = OnlyParagraph(doc);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("K[x]\\{0\\}") != std::string::npos) {
            found = true;
            break;
        }
    }
    QVERIFY(found);
}

void TestParser::EmptyParagraphsPreserved() {
    // RTF with an empty paragraph between two content paragraphs.
    // The parser must preserve the empty paragraph; both \par tokens
    // produce distinct paragraphs in the element list.
    std::string rtf = R"({\rtf1\ansi\deff0 Para1\par\par Para3\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 3u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
    const auto& para2 = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(para2.runs.empty());
}

void TestParser::WhitespaceAfterToggleOff() {
    // Whitespace after a toggle-OFF (e.g. \b0) must be preserved
    // as content, not trimmed away. After \b0, one trailing space
    // is consumed as the RTF delimiter (per spec), so one space
    // remains as content.
    std::string rtf = R"({\rtf1\ansi\deff0 Test \b bold\b0  regular\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(para.runs.size() >= 3);

    // Find the "regular" run — it should start with a space
    bool foundRegularWithSpace = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("regular") != std::string::npos) {
            QVERIFY(!run.text.empty());
            QVERIFY(run.text[0] == ' ');
            foundRegularWithSpace = true;
        }
    }
    QVERIFY(foundRegularWithSpace);
}

void TestParser::UlNone() {
    // \ulnone must turn off underline, not turn it on
    std::string rtf = R"({\rtf1\ansi\deff0 Text {\ul underlined\ulnone} normal\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(para.runs.size() >= 3);

    bool foundUnderlined = false;
    bool foundNormal = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("underlined") != std::string::npos) {
            QVERIFY(run.format.underline);
            foundUnderlined = true;
        }
        if (run.text.find("normal") != std::string::npos) {
            QVERIFY(!run.format.underline);
            foundNormal = true;
        }
    }
    QVERIFY(foundUnderlined);
    QVERIFY(foundNormal);
}

void TestParser::UcSkipChars() {
    // \uc2\u252 ?? — the two fallback bytes after \u252 should be skipped
    // without being treated as content. \u252 is ì (Latin small i with grave).
    // The fallback "???" here is 2 bytes that should be consumed.
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\uc2\u252 AB\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    // The fallback bytes "AB" should have been skipped — no content after the char
    // Only the Unicode char should be in the text, no "AB"
    for (const RtfRun& run : para.runs) {
        QVERIFY(run.text.find("AB") == std::string::npos);
    }
}

void TestParser::UcSkipCharsGroupScoped() {
    // \uc is group-persistent: inner group \uc1 overrides outer \uc2
    // \u252 AB — \uc2 skips "AB" (2 bytes)
    // \u33C — \uc1 skips "C" (1 byte)
    std::string rtfA = R"({\rtf1\ansi\deff0\uc2\u252 AB {\uc1\u33C}\par})";
    RtfDocument docA = RtfParser{}.Parse(rtfA);
    // "AB" should be skipped (2 bytes), "C" should be skipped (1 byte)
    // Only the two Unicode chars should appear
    QCOMPARE(docA.elements.size(), 1u);
    const RtfParagraph& para = std::get<RtfParagraph>(docA.elements[0]);
    for (const RtfRun& run : para.runs) {
        QVERIFY(run.text.find("AB") == std::string::npos);
        QVERIFY(run.text.find("C") == std::string::npos);
    }
}

void TestParser::StarGroupSkippedSilently() {
    // Unknown star-prefixed groups like {\*\unknownword ...} should be
    // silently skipped — not recorded as unknown tags
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\*\unknownword garbage} Text\par})");
    QVERIFY(doc.unknownTags.empty());
    const RtfParagraph& para = OnlyParagraph(doc);
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Text") != std::string::npos) return;
    }
    QFAIL("Text content not found");
}

void TestParser::NegativeArgNoSpace() {
    // \li-500 should be parsed as negative indent (-500 twips)
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\li-500 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.leftIndent, -500);
}

void TestParser::NegativeArgUnicode() {
    // \u-500 should normalize to 65036 (0xFE0C) via 65536-500
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\uc0\u-500 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    // \uc0 means no fallback bytes to skip, so "Text" is content
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Text") != std::string::npos) found = true;
    }
    QVERIFY(found);
}

void TestParser::SurrogatePairWithFallbackBetween() {
    // \u56256?\u56400? — high/low surrogate pair with the \uc1 fallback byte
    // between the escapes (as in Lexikon 4772.rtf). Combines to U+100050.
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\uc1\u56256?\u56400?\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(!para.runs.empty());
    QCOMPARE(para.runs.front().text, std::string("\xF4\x80\x81\x90"));
}

void TestParser::SurrogatePairNegativeForm() {
    // \u-10187?\u-9138? — the RTF 1.9.1 math example: negative signed
    // 16-bit forms of the surrogate halves, combining to U+1D44E.
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\u-10187?\u-9138?\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(!para.runs.empty());
    QCOMPARE(para.runs.front().text, std::string("\xF0\x9D\x91\x8E"));
}

void TestParser::SurrogatePairUc2Fallback() {
    // \uc2 — two fallback bytes after each \u, including between the
    // surrogate halves. Combines to U+100050.
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\uc2\u56256??\u56400??\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(!para.runs.empty());
    QCOMPARE(para.runs.front().text, std::string("\xF4\x80\x81\x90"));
}

void TestParser::TableWithLeadingEmptyCell() {
    // Per the RTF grammar a cell is "<textpar>+ \cell", so a canonical empty
    // cell is "\intbl \cell". This pins the 2-cell [empty, B] result.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl \cell \intbl B\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfTableRowEntry& row = OnlyTableRow(doc);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 0u);
    QCOMPARE(row.cells[1].first.size(), 1u);
    QCOMPARE(row.cells[1].first[0].text, std::string("B"));
}

void TestParser::TableWithMiddleEmptyCell() {
    // Canonical middle empty cell: [A, empty, C]
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx1000 \cellx2000 \cellx3000 \intbl A\cell \intbl \cell \intbl C\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfTableRowEntry& row = OnlyTableRow(doc);
    QCOMPARE(row.cells.size(), 3u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 0u);
    QCOMPARE(row.cells[2].first.size(), 1u);
    QCOMPARE(row.cells[2].first[0].text, std::string("C"));
}

void TestParser::TableSingleIntblMultipleCells() {
    // \intbl is written once per row, not once per cell: content after the
    // first \cell belongs to the next cell, not to a paragraph.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell B\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfTableRowEntry& row = OnlyTableRow(doc);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 1u);
    QCOMPARE(row.cells[1].first[0].text, std::string("B"));
}

void TestParser::TableSingleIntblEmptyTrailingCell() {
    // A second \cell with no \intbl in between closes an empty trailing cell.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \cell\row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfTableRowEntry& row = OnlyTableRow(doc);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 0u);
}

void TestParser::TableOrderingParagraphTableParagraph() {
    std::string rtf = R"({\rtf1\ansi\deff0 Para A\par{\trowd \cellx2000 \intbl T\cell \row}Para B\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 3u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
}

void TestParser::TableOrderingPTPTP() {
    std::string rtf = R"({\rtf1\ansi\deff0 P1\par{\trowd \cellx2000 \intbl T1\cell \row}P2\par{\trowd \cellx3000 \intbl T2\cell \row}P3\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 5u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[3]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[4]));
}

void TestParser::HyperlinkExternalUrl() {
    // Parse a field group with HYPERLINK instruction
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt Click here}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(para.runs.size() >= 1);
    // Find the run with "Click here" text and verify it has anchor format
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Click here") != std::string::npos) {
            QVERIFY(run.format.isAnchor);
            QCOMPARE(run.format.anchorHref, "https://example.com");
            found = true;
        }
    }
    QVERIFY(found);
}

void TestParser::HyperlinkInternalBookmark() {
    // Parse a field group with internal bookmark link
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "#MyBookmark"}{\*\fldrslt Go to section}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Go to section") != std::string::npos) {
            QVERIFY(run.format.isAnchor);
            QCOMPARE(run.format.anchorHref, "#MyBookmark");
            found = true;
        }
    }
    QVERIFY(found);
}

void TestParser::HyperlinkWithBold() {
    // Hyperlink with bold formatting inside fldrslt
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt{\b Bold link}}}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Bold link") != std::string::npos) {
            QVERIFY(run.format.isAnchor);
            QVERIFY(run.format.bold);
            QCOMPARE(run.format.anchorHref, "https://example.com");
            found = true;
        }
    }
    QVERIFY(found);
}

void TestParser::NegativeFirstLineIndent() {
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\fi-200 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.firstLineIndent, -200);
}

void TestParser::FontSizeZeroParse() {
    // No \fs yet: the default is 24 half-points. \fs0 is the only way
    // to get 0, and it marks invisible text.
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0 A\fs0 B\fs33 C\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 3u);
    QCOMPARE(para.runs[0].format.fontSize, 24);
    QCOMPARE(para.runs[1].format.fontSize, 0);
    QCOMPARE(para.runs[2].format.fontSize, 33);
}

void TestParser::NegativeExpndParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\expndtw-4 ABC\expndtw0 DEF\expnd-3 GHI\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 3u);
    QCOMPARE(para.runs[0].format.expnd, -4);
    QCOMPARE(para.runs[1].format.expnd, 0);
    QCOMPARE(para.runs[2].format.expnd, -15);
}

void TestParser::ExpndQuarterPointsNormalized() {
    // \expnd is in quarter-points, \expndtw in twips; the model stores
    // twips, so \expnd6 and \expndtw30 describe the same spacing.
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\expnd6 ABC\expndtw6 DEF\expndtw30 GHI\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 3u);
    QCOMPARE(para.runs[0].format.expnd, 30);
    QCOMPARE(para.runs[1].format.expnd, 6);
    QCOMPARE(para.runs[2].format.expnd, 30);
}

void TestParser::NegativeFontSizeRejected() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\fs24 A\fs-1 B\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 2u);
    QCOMPARE(para.runs[1].format.fontSize, 24);
}

void TestParser::AsciiHelpersLocaleIndependent() {
    // 'I' must map to 'i' (not the Turkish dotless 'ı') so HYPERLINK
    // detection works in every locale.
    QCOMPARE(ToLowerAscii('I'), 'i');
    QCOMPARE(ToLowerAscii('H'), 'h');
    QCOMPARE(ToLowerAscii('a'), 'a');
    QCOMPARE(ToLowerAscii('1'), '1');
    QVERIFY(IsWhitespace(' ') && IsWhitespace('\t') && IsWhitespace('\n')
            && IsWhitespace('\v') && IsWhitespace('\f') && IsWhitespace('\r'));
    QVERIFY(!IsWhitespace('a') && !IsWhitespace('\0'));
    QVERIFY(IsPrintable(' ') && IsPrintable('~'));
    QVERIFY(!IsPrintable('\t') && !IsPrintable('\x7f'));
}

void TestParser::HexEscapeControlCharPresent() {
    // \'1c is the hex escape for 0x1C — must produce text with that character
    std::string rtf = R"({\rtf1\ansi\deff0 \'1c\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    const RtfParagraph& para = OnlyParagraph(doc);
    QVERIFY(!para.runs.empty());
    std::string text;
    for (const RtfRun& run : para.runs) text += run.text;
    QVERIFY(!text.empty());
    QCOMPARE(static_cast<unsigned char>(text[0]), 0x1c);
}

void TestParser::ListnameQuotedStringSkipped() {
    // \listname is a destination: the quoted name must be skipped whole —
    // a \list inside the name must not reset the list id
    std::string rtf = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listname"Q\list R"}\listlevel{\levelnfc23}}}\listid1\listlevel0 Item\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QVERIFY(doc.unknownTags.empty());
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.listId, 1);
    QCOMPARE(para.listStyle, RtfListStyle::Disc);
}

void TestParser::PaginationFlagsParseAndReset() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\keep\keepn\nowidctlpar\noline A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(first.format.keep);
    QVERIFY(first.format.keepNext);
    QVERIFY(first.format.noWidCtlPar);
    QVERIFY(first.format.noLine);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(!second.format.keep);
    QVERIFY(!second.format.keepNext);
    QVERIFY(!second.format.noWidCtlPar);
    QVERIFY(!second.format.noLine);
}

void TestParser::ParagraphDirectionParseAndReset() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\rtlpar A\par \pard\ltrpar B\par C\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(first.format.layoutDirection, Qt::RightToLeft);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(second.format.layoutDirection, Qt::LeftToRight);
    const RtfParagraph& third = std::get<RtfParagraph>(doc.elements[2]);
    QCOMPARE(third.format.layoutDirection, Qt::LeftToRight);
}

void TestParser::CharDirectionParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0 A\rtlch B\ltrch C\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 3u);
    QCOMPARE(para.runs[0].format.layoutDirection, Qt::LeftToRight);
    QCOMPARE(para.runs[1].format.layoutDirection, Qt::RightToLeft);
    QCOMPARE(para.runs[2].format.layoutDirection, Qt::LeftToRight);
}

void TestParser::NoSuperSubClearsSuperAndSub() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\super *\nosupersub .\sub H\nosupersub I\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 4u);
    QVERIFY(para.runs[0].format.superscript);
    QVERIFY(!para.runs[0].format.subscript);
    QVERIFY(!para.runs[1].format.superscript);
    QVERIFY(!para.runs[1].format.subscript);
    QVERIFY(!para.runs[2].format.superscript);
    QVERIFY(para.runs[2].format.subscript);
    QVERIFY(!para.runs[3].format.superscript);
    QVERIFY(!para.runs[3].format.subscript);
}

void TestParser::WordUnderlineParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\ulw Word\ulnone plain\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.runs.size(), 2u);
    QVERIFY(para.runs[0].format.underline);
    QCOMPARE(para.runs[0].format.underlineStyle, RtfUnderlineStyle::Word);
    QVERIFY(!para.runs[1].format.underline);
    QCOMPARE(para.runs[1].format.underlineStyle, RtfUnderlineStyle::NoUnderline);
}

void TestParser::ParaBorderBottomDoubleParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.borders[Side_Bottom].style, BorderStyle::Double);
    QCOMPARE(para.format.borders[Side_Bottom].width, 20);
    QCOMPARE(para.format.borders[Side_Bottom].colorIndex, 3);
    QCOMPARE(para.format.borders[Side_Bottom].spacing, 0);
    QCOMPARE(para.format.borders[Side_Top].style, BorderStyle::None);
    QCOMPARE(para.format.borders[Side_Left].style, BorderStyle::None);
    QCOMPARE(para.format.borders[Side_Right].style, BorderStyle::None);
}

void TestParser::ParaBorderMultipleSidesParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrt\brdrs\brdrw10\brdrcf1 \brdrr\brdrs\brdrw10\brsp20 \brdrl\brdrdash\brdrw12\brdrcf2 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.borders[Side_Top].style, BorderStyle::Solid);
    QCOMPARE(para.format.borders[Side_Top].width, 10);
    QCOMPARE(para.format.borders[Side_Top].colorIndex, 1);
    QCOMPARE(para.format.borders[Side_Right].style, BorderStyle::Solid);
    QCOMPARE(para.format.borders[Side_Right].width, 10);
    QCOMPARE(para.format.borders[Side_Right].spacing, 20);
    QCOMPARE(para.format.borders[Side_Left].style, BorderStyle::Dashed);
    QCOMPARE(para.format.borders[Side_Left].width, 12);
    QCOMPARE(para.format.borders[Side_Left].colorIndex, 2);
    QCOMPARE(para.format.borders[Side_Bottom].style, BorderStyle::None);
}

void TestParser::ParaBorderResetByPard() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(first.format.borders[Side_Bottom].style, BorderStyle::Double);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(second.format.borders[Side_Bottom].style, BorderStyle::None);
}

void TestParser::ParaBorderBoxParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\box\brdrs\brdrw10\brdrcf1 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    for (TableSide side : kTableSides) {
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].style, BorderStyle::Solid);
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].width, 10);
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].colorIndex, 1);
    }
}

void TestParser::ParaBorderExoticStyleParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrt\brdrdashd\brdrw12\brdrcf2 \brdrb\brdrwavy\brdrw10 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.borders[Side_Top].style, BorderStyle::DashDot);
    QCOMPARE(para.format.borders[Side_Top].width, 12);
    QCOMPARE(para.format.borders[Side_Top].colorIndex, 2);
    QCOMPARE(para.format.borders[Side_Bottom].style, BorderStyle::Wavy);
    QCOMPARE(para.format.borders[Side_Bottom].width, 10);
}

void TestParser::ParaBorderBetweenParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrbtw\box\brdrs\brdrw10 A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(first.format.borderBetween);
    QCOMPARE(first.format.borders[Side_Bottom].style, BorderStyle::Solid);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(!second.format.borderBetween);
}

void TestParser::ParaShadingSolidParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\cfpat4\cbpat4\shading10000 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.shading, 10000);
    QCOMPARE(para.format.fillColorIndex, 4);
    QCOMPARE(para.format.backColorIndex, 4);
    QCOMPARE(para.format.shadingPattern, ParaShadingPattern::None);
}

void TestParser::ParaShadingPartialParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\shading5000\cfpat2\cbpat3 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.shading, 5000);
    QCOMPARE(para.format.fillColorIndex, 2);
    QCOMPARE(para.format.backColorIndex, 3);
}

void TestParser::ParaShadingCbpatOnlyParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\cbpat2 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.shading, -1);
    QCOMPARE(para.format.fillColorIndex, -1);
    QCOMPARE(para.format.backColorIndex, 2);
}

void TestParser::ParaShadingPatternParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\bgdkhoriz\cfpat1\cbpat2 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.shadingPattern, ParaShadingPattern::DarkHorizontal);
    QCOMPARE(para.format.fillColorIndex, 1);
    QCOMPARE(para.format.backColorIndex, 2);
}

void TestParser::TabLeaderDotsParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\tqr\tldot\tx10376 Entry\tab 42\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.tabStops.size(), size_t{1});
    QCOMPARE(para.format.tabStops[0].position, 10376);
    QCOMPARE(para.format.tabStops[0].alignment, Qt::AlignRight);
    QCOMPARE(para.format.tabStops[0].leader, TabLeader::Dots);
}

void TestParser::TabLeaderOtherParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\tlhyph\tx720\tlul\tx1440\tleq\tx2160 Text\par})");
    const RtfParagraph& para = OnlyParagraph(doc);
    QCOMPARE(para.format.tabStops.size(), size_t{3});
    QCOMPARE(para.format.tabStops[0].leader, TabLeader::Hyphens);
    QCOMPARE(para.format.tabStops[1].leader, TabLeader::Underline);
    QCOMPARE(para.format.tabStops[2].leader, TabLeader::EqualSign);
}

void TestParser::DefaultDeftabTwips() {
    // RTF 1.9.1 spec: default tab stop is 720 twips when \deftab is absent
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0 Text\par})");
    QCOMPARE(doc.defaultTabStopTwips, 720);
}

void TestParser::DeepNestingThrows() {
    const std::string rtf = std::string(300, '{') + "x" + std::string(300, '}');
    QVERIFY(Throws<std::runtime_error>([&] { RtfParser{}.Parse(rtf); }));
}

void TestParser::IntegerOverflowThrows() {
    const std::vector<std::string> cases = {
        "{\\rtf1\\fs99999999999999999999 Text\\par}",
        "{\\rtf1\\li-99999999999999999999 Text\\par}",
        "{\\rtf1{\\colortbl ;\\red99999999999999999999;}}",
        "{\\rtf1{\\fonttbl{\\f0\\fcharset99999999999999999999 Arial;}}}",
        "{\\rtf1\\u99999999999999999? Text\\par}",
    };
    for (const std::string& rtf : cases) {
        QVERIFY2(Throws<std::runtime_error>([&] { RtfParser{}.Parse(rtf); }),
                 rtf.c_str());
    }
}

void TestParser::MalformedInputThrows() {
    const std::vector<std::string> cases = {
        "{\\rtf1\\'4",
        "{\\rtf1{\\pict\\pngblip 8950",
        "{\\rtf1\\",
    };
    for (const std::string& rtf : cases) {
        QVERIFY2(Throws<std::runtime_error>([&] { RtfParser{}.Parse(rtf); }),
                 rtf.c_str());
    }
}

void TestParser::ColortblMissingTrailingSemicolon() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0{\colortbl\red255\green0\blue0}Hello\par})");
    QCOMPARE(doc.colors.size(), std::size_t{1});
    QCOMPARE(doc.colors[0].red, 255);
    QCOMPARE(doc.colors[0].green, 0);
    QCOMPARE(doc.colors[0].blue, 0);
    QVERIFY(!doc.elements.empty());
}

void TestParser::NestedTableThrows() {
    QVERIFY(Throws<std::runtime_error>([] {
        RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl {\trowd \cellx1000 \intbl X\cell \row}\cell \row}})");
    }));
}

void TestParser::RaggedTableParses() {
    // \row without \trowd, \cell without \intbl, double \row: no throw
    RtfParser{}.Parse(R"({\rtf1\ansi\deff0\row \cell \row})");
    // Second row has fewer cells than the first row's \cellx count
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}{\trowd \cellx2000 \cellx4000 \intbl C\cell \row}})");
    QCOMPARE(doc.elements.size(), std::size_t{2});
}
void TestParser::OnlyParagraphThrowsOnMismatch() {
    // Empty document: no element at all
    QVERIFY(Throws<std::runtime_error>(
        [] { OnlyParagraph(RtfDocument{}); }));
    // A table row is not a paragraph
    RtfDocument rowDoc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl A\cell \row}})");
    QVERIFY(Throws<std::runtime_error>([&] { OnlyParagraph(rowDoc); }));
    QVERIFY(Throws<std::runtime_error>([&] { OnlyTableRow(rowDoc); }) == false);
    // Two paragraphs: not exactly one
    RtfDocument twoDoc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0 A\par B\par})");
    QVERIFY(Throws<std::runtime_error>([&] { OnlyParagraph(twoDoc); }));
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    TestParser test;
    return QTest::qExec(&test, argc, argv);
}

#include "TestParser.moc"
