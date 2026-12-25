#include <QApplication>
#include <QBuffer>
#include <QFont>
#include <QImage>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextFrame>
#include <QTextTable>
#include <QTextTableCell>
#include <QTextTableCellFormat>
#include <QtTest>
#include <stdexcept>
#include "RtfCompare.h"
#include "RtfInputReader.h"
#include "RtfParser.h"
#include <RichTextEdit/RichTextEdit.h>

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

void AssertRtfIdentical(const std::string& rtfA, const std::string& rtfB) {
    std::string reason;
    QCOMPARE(CompareRtf(rtfA, rtfB, reason), RtfCompareResult::Identical);
    QVERIFY(reason.empty());
}

void AssertRtfDifferent(const std::string& rtfA, const std::string& rtfB) {
    std::string reason;
    QCOMPARE(CompareRtf(rtfA, rtfB, reason), RtfCompareResult::StructuralDiff);
    QVERIFY(!reason.empty());
}

QByteArray EncodeImage(int r, int g, int b, const char* format) {
    QByteArray data;
    QImage img(1, 1, QImage::Format_RGB32);
    img.fill(qRgb(r, g, b));
    QBuffer buf(&data);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, format);
    return data;
}

QTextImageFormat FirstImageFormat(const QTextDocument* doc) {
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat& fmt = it.fragment().charFormat();
            if (fmt.isImageFormat()) return fmt.toImageFormat();
        }
    }
    return QTextImageFormat();
}

} // namespace

class TestSemanticComparison : public QObject {
    Q_OBJECT

private slots:
    // True positives — must detect differences
    void DifferentText();
    void DifferentFormatting();
    void DifferentParagraphCount();

    // False positive guards — must NOT flag as different
    void SemanticColor();
    void SemanticFont();
    void SemanticFontCharset();
    void SemanticSplitRun();

    // False negative guards — must flag as different
    void DifferentAlignment();
    void DifferentIndent();
    void DifferentFirstLineIndent();
    void DifferentSuperscript();
    void DifferentSubscript();
    void DifferentFontSize();
    void DifferentFontCharset();
    void DifferentSplitRunFormat();
    void DifferentRunColor();
    void DifferentPaginationFlags();
    void DifferentListId();
    void DifferentLayoutDirection();
    void DifferentFirstBidi();
    void DifferentItalic();
    void DifferentUnderline();
    void DifferentTab();
    void DifferentTabStops();
    void TabAlignDecimalVsCenter();
    void TabAlignDecimalVsRight();
    void TabAlignDecimalVsLeft();

    // Group-persistent: \deff — different default font index
    void DifferentDeff();
    void DeffGroupPersistent();
    void DeffNestedGroupReverted();

    // Group-persistent: \deftab — different default tab stop
    void DifferentDeftab();
    void DeftabGroupPersistent();
    void DeftabNestedGroupReverted();

    // Justification
    void DifferentJustification();

    // Lists
    void DifferentListStyle();
    void DifferentListIndent();
    void DifferentListLevel();

    // Underline color
    void DifferentUlColor();
    void ConsecutiveUlColorIndex();
    void ConsecutiveUlColorIndexWithText();

    // Language ID
    void DifferentLangId();
    void ConsecutiveLangId();
    void ConsecutiveLangIdWithText();

    // Highlight index
    void ConsecutiveHighlightIndex();
    void ConsecutiveHighlightIndexWithText();

    // RE 2.0 — True positives (must detect differences)
    void DifferentStrike();
    void DifferentCb();
    void DifferentRightIndent();
    void DifferentSpaceBefore();
    void DifferentSpaceAfter();
    void DifferentLineHeight();
    void SlMultDifferent();
    void DifferentCaps();
    void DifferentScaps();
    void DifferentUp();
    void DifferentDn();
    void DifferentKerning();
    void DifferentExpnd();
    void UnderlineAllStylesDistinct();

    // RE 2.0 — Semantic identity (must NOT flag as different)
    void CbSemantic();

    // Images — must detect differences
    void DifferentImageCount();
    void DifferentImageFormat();
    void DifferentImageData();

    // Images — semantic identity (different dimensions, same data)
    void SemanticImageData();

    // Protect
    void DifferentProtect();

    // Header metadata
    void DifferentDeflang();
    void DifferentViewKind();
    void DifferentUcByteCount();

    // \plain / \pard semantic equivalence
    void SemanticPlainVsManualReset();
    void SemanticPardVsManualReset();

    // Edge cases
    void EmptyDocs();
    void HeaderOnly();
    void UnknownTags();
    void EscapedBackslash();
    void EscapedBackslashWithBraces();
    void EmptyParagraphsPreserved();

    // Whitespace preservation and underline control words
    void WhitespaceAfterToggleOff();
    void UlNone();
    void SemanticUlSynonyms();

    // Parser fixes — \ucN skip chars, star groups, negative args
    void UcSkipChars();
    void UcSkipCharsGroupScoped();
    void StarGroupSkippedSilently();
    void NegativeArgNoSpace();
    void NegativeArgUnicode();

    // Hyperlinks — field parsing and roundtrip
    void HyperlinkExternalUrl();
    void HyperlinkInternalBookmark();
    void HyperlinkDifferentUrl();
    void HyperlinkWithBold();

    // Tables
    void DifferentCellShading();
    void DifferentCellShadingVsNoShading();
    void SameCellShadingColorDifferentIndex();
    void DifferentTableRowCount();
    void DifferentTableColCount();
    void DifferentTableCellText();
    void DifferentTableCellWidth();
    void DifferentCellVertAlign();
    void DifferentCellBorders();
    void TableWithLeadingEmptyCell();
    void TableWithMiddleEmptyCell();
    void TableSingleIntblMultipleCells();
    void TableSingleIntblEmptyTrailingCell();
    void TableSingleIntblRoundtrip();
    void TableThenUnformattedParagraph();
    void TableWithFormatting();
    void TableOrderingParagraphTableParagraph();
    void TableOrderingPTPTP();

    // Table padding
    void DifferentCellPadding();
    void DifferentRowPadding();
    void SemanticPaddingCellVsRow();

    // Table alignment
    void DifferentTableAlignment();

    // Row borders vs cell borders
    void RowBorderVsCellBorderSame();
    void RowBorderVsCellBorderDifferent();
    void DifferentBorderStyle();
    void DifferentBorderColors();
    void SameBorderColorDifferentIndex();

    // \pntext structural preservation
    void DifferentPntext();
    void PntextDifferentFontFamilies();
    void PntextSameFamilyDifferentIndex();
    void DoublePntextDuplicateDeduped();
    void DoublePntextDifferentFormattingNotDeduped();
    void DoublePntextBodyBetweenNotDeduped();

    // \highlight structural preservation
    void DifferentHighlight();
    void SemanticHighlight();

    // Negative \fi (hanging indent)
    void NegativeFirstLineIndent();

    // ASCII helpers must not depend on the C locale
    void AsciiHelpersLocaleIndependent();

    // Unicode escape equivalence
    void UnicodeCharIdenticalToLiteral();
    void HexEscapeControlCharPresent();
    void HexEscapeControlCharMissing();
    void HexEscapeEquivalentToUnicode();

    // \listname quoted string must be skipped whole (no dispatch inside)
    void ListnameQuotedStringSkipped();

    // Unit conversions — RTF spec: \li/\fi/\ri/\sb/\sa/\tx are twips (20/pt)
    void TwipsUnitsImportMargins();
    void TwipsUnitsFirstLineIndentRoundtrip();
    void NegativeLineHeightRoundtrip();
    void PositiveLineHeightSlMult0Roundtrip();
    void ConsecutiveNegativePositiveLineHeight();
    void PaginationFlagsParseAndReset();
    void PaginationFlagsRoundtrip();
    void ParagraphDirectionParseAndReset();
    void CharDirectionParse();
    void DirectionRoundtrip();
    void FbidisRoundtrip();
    void NoSuperSubClearsSuperAndSub();
    void WordUnderlineParse();
    void ParaBorderBottomDoubleParse();
    void ParaBorderMultipleSidesParse();
    void ParaBorderResetByPard();
    void DifferentParaBorder();
    void DifferentParaBorderWidth();
    void DifferentParaBorderSpacing();
    void DifferentParaBorderColor();
    void SemanticParaBorderColor();
    void ParaBorderBoxParse();
    void ParaBorderExoticStyleParse();
    void ParaBorderBetweenParse();
    void DifferentParaBorderBetween();
    void ParaShadingSolidParse();
    void ParaShadingPartialParse();
    void ParaShadingCbpatOnlyParse();
    void ParaShadingPatternParse();
    void DifferentParaShading();
    void DifferentParaShadingColor();
    void DifferentShadingPattern();
    void SemanticParaShadingColor();
    void TabLeaderDotsParse();
    void TabLeaderOtherParse();
    void DifferentTabLeader();
    void TwipsUnitsImportTabStop();
    void TwipsUnitsImportCellPadding();
    void TwipsUnitsExportMargins();
    void DefaultDeftabTwips();

    // Robustness against hostile/malformed input
    void DeepNestingThrows();
    void ModerateNestingParses();
    void IntegerOverflowThrows();
    void UnicodeSurrogatePair();
    void LoneSurrogateThrows();
    void MalformedInputThrows();
    void InvalidFormatModeThrows();
    void ColortblMissingTrailingSemicolon();

    // Tables: malformed cellx / missing constraints
    void NonMonotonicCellxClamped();
    void ExportTableWithoutConstraints();

    // Tables: nesting is unsupported, ragged input must not throw
    void NestedTableThrows();
    void RaggedTableParses();

    // Images: picwgoal/pichgoal (twips) and picw/pich scaling
    void ImageGoalSizeUsed();
    void ImagePicSizeScaled();
    void ImageGoalWinsOverPic();
    void ExportImageGoalInTwips();
};

void TestSemanticComparison::DifferentText() {
    std::string rtfA = R"({\rtf1\ansi\deff0 Hello\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 World\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentFormatting() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\b Bold}\b0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Bold\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentParagraphCount() {
    std::string rtfA = R"({\rtf1\ansi\deff0 One\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 One\par Two\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticColor() {
    // Different colortbl indices → same resolved RGB
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;}
\cf1 Red\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red0\green255\blue0;\red255\green0\blue0;}
\cf2 Red\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::SemanticFont() {
    // Different fonttbl indices → same resolved family
    std::string rtfA = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\fswiss\fcharset0 Arial;}}
\f0 Arial\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\froman\fcharset0 Times;}
         {\f1\fswiss\fcharset0 Arial;}}
\f1 Arial\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::SemanticFontCharset() {
    // Different fonttbl indices → same resolved family and charset
    std::string rtfA = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\fswiss\fcharset2 Arial;}}
\f0 Arial\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\froman\fcharset0 Times;}
         {\f1\fswiss\fcharset2 Arial;}}
\f1 Arial\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentFontCharset() {
    // Same family, different \fcharset
    std::string rtfA = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\fswiss\fcharset0 Arial;}}
\f0 Arial\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\fonttbl{\f0\fswiss\fcharset2 Arial;}}
\f0 Arial\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticSplitRun() {
    // Same text split into two runs with identical format
    std::string rtfA = R"({\rtf1\ansi\deff0 Hello\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Hel\i0 lo\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentSplitRunFormat() {
    // Split run whose second half has a different format
    std::string rtfA = R"({\rtf1\ansi\deff0 Hello\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Hel\b lo\b0\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentRunColor() {
    // Same \cf index, different resolved RGB
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;}
\cf1 Red\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red0\green255\blue0;}
\cf1 Red\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentPaginationFlags() {
    std::string rtfA = R"({\rtf1\ansi\deff0\keep\keepn\nowidctlpar\noline Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentListId() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}{\list\listid2\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel0 Item\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}{\list\listid2\listsimple1{\listlevel{\levelnfc0}}}}{\listid2\listlevel0 Item\par}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentLayoutDirection() {
    std::string rtfA = R"({\rtf1\ansi\deff0\rtlpar Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentFirstBidi() {
    std::string rtfA = R"({\rtf1\fbidis\ansi\deff0 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentParaBorderSpacing() {
    std::string rtfA = R"({\rtf1\ansi\deff0\brdrr\brdrs\brdrw10\brsp20 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\brdrr\brdrs\brdrw10\brsp40 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentShadingPattern() {
    std::string rtfA = R"({\rtf1\ansi\deff0\bghoriz\cfpat1\cbpat2\shading5000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\cfpat1\cbpat2\shading5000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentAlignment() {
    std::string rtfA = R"({\rtf1\ansi\deff0\ql Left\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\qc Left\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentIndent() {
    std::string rtfA = R"({\rtf1\ansi\deff0\li500 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\li200 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentFirstLineIndent() {
    std::string rtfA = R"({\rtf1\ansi\deff0\fi500 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\fi200 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentSuperscript() {
    std::string rtfA = R"({\rtf1\ansi\deff0 H\super 2\super0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 H2\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentSubscript() {
    std::string rtfA = R"({\rtf1\ansi\deff0 H\sub 2\sub0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 H2\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentFontSize() {
    std::string rtfA = R"({\rtf1\ansi\deff0\f0\fs24 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\f0\fs48 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentItalic() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\i Italic}\i0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Italic\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentUnderline() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\ul Underlined}\ul0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Underlined\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTab() {
    std::string rtfA = R"({\rtf1\ansi\deff0 One\tab Two\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 One  Two\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTabStops() {
    std::string rtfA = R"({\rtf1\ansi\deff0\tx1000\tqc\tx2000\tx3000\tqr Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\tx1000\tx2000\tx3000\tx4000\tqc Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::TabAlignDecimalVsCenter() {
    std::string rtfA = R"({\rtf1\ansi\deff0\tqd\tx1000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\tqc\tx1000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::TabAlignDecimalVsRight() {
    std::string rtfA = R"({\rtf1\ansi\deff0\tqd\tx1000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\tqr\tx1000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::TabAlignDecimalVsLeft() {
    std::string rtfA = R"({\rtf1\ansi\deff0\tqd\tx1000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\tx1000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentJustification() {
    std::string rtfA = R"({\rtf1\ansi\deff0\ql Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\qj Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentListStyle() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel0 Item one\par}{\listid1\listlevel0 Item two\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc23}}}}{\listid1\listlevel0 Item one\par}{\listid1\listlevel0 Item two\par}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentListIndent() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel0\li200 Item one\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel0\li400 Item one\par}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentListLevel() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel0 Item\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listsimple1{\listlevel{\levelnfc0}}}}{\listid1\listlevel1 Item\par}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentUlColor() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}{\ul\ulc1 Colored}\ul0\ulc0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green255\blue0;}{\ul\ulc1 Colored}\ul0\ulc0\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentLangId() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\lang1033 Text}\lang0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\lang1031 Text}\lang0\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::ConsecutiveUlColorIndex() {
    // \ulc0\ulc1 — no intervening text — the format should be ulColorIndex=1
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\ul\ulc0\ulc1 Underlined}\ul0\ulc0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    // Only one run with text "Underlined" and ulColorIndex=1
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.ulColorIndex, 1);
        }
    }
}

void TestSemanticComparison::ConsecutiveUlColorIndexWithText() {
    // \ulc0 A\ulc1 B — two separate runs with different underline colors
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\ul\ulc0 A \ulc1 B}\ul0\ulc0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::ConsecutiveLangId() {
    // \lang1033\lang2057 — no intervening text — the format should be langId=2057
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\lang1033\lang2057 English}\lang0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.langId, 2057);
        }
    }
}

void TestSemanticComparison::ConsecutiveLangIdWithText() {
    // \lang1033 A\lang2057 B — two separate runs with different language IDs
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\lang1033 US \lang2057 UK}\lang0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::ConsecutiveHighlightIndex() {
    // \highlight0\highlight2 — no intervening text — the format should be highlightIndex=2
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\highlight0\highlight2 Highlighted}\highlight0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    for (const RtfRun& run : para.runs) {
        if (!run.text.empty()) {
            QCOMPARE(run.format.highlightIndex, 2);
        }
    }
}

void TestSemanticComparison::ConsecutiveHighlightIndexWithText() {
    // \highlight1 A\highlight2 B — two separate runs with different highlight colors
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\highlight1 First \highlight2 Second}\highlight0\par})");
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::DifferentStrike() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\strike Strike}\strike0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Strike\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCb() {
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;\red0\green255\blue0;}
\cb1 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;\red0\green255\blue0;}
\cb2 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentRightIndent() {
    std::string rtfA = R"({\rtf1\ansi\deff0\ri500 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\ri0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentSpaceBefore() {
    std::string rtfA = R"({\rtf1\ansi\deff0\sb100 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\sb0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentSpaceAfter() {
    std::string rtfA = R"({\rtf1\ansi\deff0\sa200 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\sa0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentLineHeight() {
    std::string rtfA = R"({\rtf1\ansi\deff0\sl400 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\sl0 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SlMultDifferent() {
    std::string rtfA = R"({\rtf1\ansi\deff0\slmult2 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\slmult1 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCaps() {
    std::string rtfA = R"({\rtf1\ansi\deff0\caps Caps\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Caps\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentScaps() {
    std::string rtfA = R"({\rtf1\ansi\deff0\scaps SmallCaps\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 SmallCaps\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentUp() {
    std::string rtfA = R"({\rtf1\ansi\deff0\up12 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\up6 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentDn() {
    std::string rtfA = R"({\rtf1\ansi\deff0\dn12 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\dn6 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentKerning() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\kerning Kerned}\kerning0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Kerned\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentExpnd() {
    std::string rtfA = R"({\rtf1\ansi\deff0\expnd20 Expanded\expnd0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Expanded\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::UnderlineAllStylesDistinct() {
    // Every pair of parseable underline styles must differ; all documents
    // share the same text, so only the style can cause a difference.
    const std::vector<std::string> styles = {
        "\\ul", "\\uld", "\\uldash", "\\uldashd",
        "\\uldashdd", "\\uldb", "\\ulth", "\\ulw"
    };
    for (size_t i = 0; i < styles.size(); ++i) {
        for (size_t j = i + 1; j < styles.size(); ++j) {
            const std::string rtfA = "{\\rtf1\\ansi\\deff0{" + styles[i] + " X}\\ul0\\par}";
            const std::string rtfB = "{\\rtf1\\ansi\\deff0{" + styles[j] + " X}\\ul0\\par}";
            AssertRtfDifferent(rtfA, rtfB);
        }
    }
}

void TestSemanticComparison::CbSemantic() {
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red128\green64\blue0;}
\cb1 Orange\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red0\green0\blue0;\red128\green64\blue0;}
\cb2 Orange\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentImageCount() {
    const QByteArray png1 = EncodeImage(255, 0, 0, "PNG");
    const QByteArray png2 = EncodeImage(255, 0, 0, "PNG");

    std::string rtfA = R"({\rtf1\ansi\deff0)";
    rtfA += "{\\pict\\pngblip ";
    rtfA += QString::fromLatin1(png1.toHex().data()).toStdString();
    rtfA += R"(}\par})";

    std::string rtfB = R"({\rtf1\ansi\deff0)";
    rtfB += "{\\pict\\pngblip ";
    rtfB += QString::fromLatin1(png1.toHex().data()).toStdString();
    rtfB += R"(}\par})";
    rtfB += "{\\pict\\pngblip ";
    rtfB += QString::fromLatin1(png2.toHex().data()).toStdString();
    rtfB += R"(}\par})";

    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentImageFormat() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const QByteArray bmpData = EncodeImage(255, 0, 0, "BMP");

    std::string rtfA = R"({\rtf1\ansi\deff0)";
    rtfA += "{\\pict\\pngblip ";
    rtfA += QString::fromLatin1(pngData.toHex().data()).toStdString();
    rtfA += R"(}\par})";

    std::string rtfB = R"({\rtf1\ansi\deff0)";
    rtfB += "{\\pict\\dibitmap ";
    rtfB += QString::fromLatin1(bmpData.toHex().data()).toStdString();
    rtfB += R"(}\par})";

    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentImageData() {
    const QByteArray png1 = EncodeImage(255, 0, 0, "PNG");
    const QByteArray png2 = EncodeImage(0, 255, 0, "PNG");

    std::string rtfA = R"({\rtf1\ansi\deff0)";
    rtfA += "{\\pict\\pngblip ";
    rtfA += QString::fromLatin1(png1.toHex().data()).toStdString();
    rtfA += R"(}\par})";

    std::string rtfB = R"({\rtf1\ansi\deff0)";
    rtfB += "{\\pict\\pngblip ";
    rtfB += QString::fromLatin1(png2.toHex().data()).toStdString();
    rtfB += R"(}\par})";

    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticImageData() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");

    std::string hex = QString::fromLatin1(pngData.toHex().data()).toStdString();

    std::string rtfA = R"({\rtf1\ansi\deff0)";
    rtfA += "{\\pict\\pngblip\\picwgoal100\\pichgoal100 ";
    rtfA += hex;
    rtfA += R"(}\par})";

    std::string rtfB = R"({\rtf1\ansi\deff0)";
    rtfB += "{\\pict\\pngblip\\picwgoal200\\pichgoal200 ";
    rtfB += hex;
    rtfB += R"(}\par})";

    // Same image data → Identical (dimensions are not compared semantically)
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentProtect() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\protect Protected}\protect0\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Protected\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::EmptyDocs() {
    std::string rtfA = R"({\rtf1\ansi\deff0})";
    std::string rtfB = R"({\rtf1\ansi\deff0})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::HeaderOnly() {
    std::string rtfA = R"({\rtf1\ansi\deff0})";
    std::string rtfB = R"({\rtf1\ansi\deff0\rtf1\ansi})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::UnknownTags() {
    // \xyz is not a recognized control word and not \u (unicode escape)
    std::string rtfA = R"({\rtf1\ansi\deff0 Text\xyz\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Text\par})";
    std::string reason;
    QCOMPARE(CompareRtf(rtfA, rtfB, reason), RtfCompareResult::UnknownTag);
}

void TestSemanticComparison::EscapedBackslash() {
    // \\ produces a literal backslash character
    std::string rtfA = R"({\rtf1\ansi\deff0 Path: C:\\Users\\test\par})";
    RtfDocument doc = RtfParser{}.Parse(rtfA);
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("C:\\Users\\test") != std::string::npos) {
            found = true;
            break;
        }
    }
    QVERIFY(found);
}

void TestSemanticComparison::EscapedBackslashWithBraces() {
    // \\{ and \\} produce literal \{ and \} (not backslash + group delimiter)
    std::string rtfA = R"({\rtf1\ansi\deff0 Set: K[x]\\{0\\}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtfA);
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("K[x]\\{0\\}") != std::string::npos) {
            found = true;
            break;
        }
    }
    QVERIFY(found);
}


void TestSemanticComparison::EmptyParagraphsPreserved() {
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

void TestSemanticComparison::WhitespaceAfterToggleOff() {
    // Whitespace after a toggle-OFF (e.g. \b0) must be preserved
    // as content, not trimmed away. After \b0, one trailing space
    // is consumed as the RTF delimiter (per spec), so one space
    // remains as content.
    std::string rtf = R"({\rtf1\ansi\deff0 Test \b bold\b0  regular\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::UlNone() {
    // \ulnone must turn off underline, not turn it on
    std::string rtf = R"({\rtf1\ansi\deff0 Text {\ul underlined\ulnone} normal\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QVERIFY(doc.elements.size() >= 1);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::SemanticUlSynonyms() {
    // \ul ... \ul0 and \ul ... \ulnone must be semantically identical
    std::string rtfUl0 = R"({\rtf1\ansi\deff0{\ul Text}\ul0\par})";
    std::string rtfUlNone = R"({\rtf1\ansi\deff0{\ul Text}\ulnone\par})";
    AssertRtfIdentical(rtfUl0, rtfUlNone);
}

void TestSemanticComparison::UcSkipChars() {
    // \uc2\u252 ?? — the two fallback bytes after \u252 should be skipped
    // without being treated as content. \u252 is ì (Latin small i with grave).
    // The fallback "???" here is 2 bytes that should be consumed.
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\uc2\u252 AB\par})");
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    // The fallback bytes "AB" should have been skipped — no content after the char
    // Only the Unicode char should be in the text, no "AB"
    for (const RtfRun& run : para.runs) {
        QVERIFY(run.text.find("AB") == std::string::npos);
    }
}

void TestSemanticComparison::UcSkipCharsGroupScoped() {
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

void TestSemanticComparison::StarGroupSkippedSilently() {
    // Unknown star-prefixed groups like {\*\unknownword ...} should be
    // silently skipped — not recorded as unknown tags
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\*\unknownword garbage} Text\par})");
    QVERIFY(doc.unknownTags.empty());
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Text") != std::string::npos) return;
    }
    QFAIL("Text content not found");
}

void TestSemanticComparison::NegativeArgNoSpace() {
    // \li-500 should be parsed as negative indent (-500 twips)
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\li-500 Text\par})");
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.leftIndent, -500);
}

void TestSemanticComparison::NegativeArgUnicode() {
    // \u-500 should normalize to 65036 (0xFE0C) via 65536-500
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\uc0\u-500 Text\par})");
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    // \uc0 means no fallback bytes to skip, so "Text" is content
    bool found = false;
    for (const RtfRun& run : para.runs) {
        if (run.text.find("Text") != std::string::npos) found = true;
    }
    QVERIFY(found);
}

void TestSemanticComparison::DifferentTableRowCount() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}{\trowd \cellx2000 \cellx4000 \intbl C\cell \intbl D\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTableColCount() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTableCellText() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl X\cell \intbl Y\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTableCellWidth() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx3000 \cellx6000 \intbl A\cell \intbl B\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCellVertAlign() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clvertalt \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clvertalb \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCellBorders() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrs\brdrw20 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::TableWithLeadingEmptyCell() {
    // Per the RTF grammar a cell is "<textpar>+ \cell", so a canonical empty
    // cell is "\intbl \cell". This pins the 2-cell [empty, B] result.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl \cell \intbl B\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[0]));
    const auto& row = std::get<RtfTableRowEntry>(doc.elements[0]);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 0u);
    QCOMPARE(row.cells[1].first.size(), 1u);
    QCOMPARE(row.cells[1].first[0].text, std::string("B"));
}

void TestSemanticComparison::TableWithMiddleEmptyCell() {
    // Canonical middle empty cell: [A, empty, C]
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx1000 \cellx2000 \cellx3000 \intbl A\cell \intbl \cell \intbl C\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[0]));
    const auto& row = std::get<RtfTableRowEntry>(doc.elements[0]);
    QCOMPARE(row.cells.size(), 3u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 0u);
    QCOMPARE(row.cells[2].first.size(), 1u);
    QCOMPARE(row.cells[2].first[0].text, std::string("C"));
}

void TestSemanticComparison::TableSingleIntblMultipleCells() {
    // \intbl is written once per row, not once per cell: content after the
    // first \cell belongs to the next cell, not to a paragraph.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell B\cell \row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[0]));
    const auto& row = std::get<RtfTableRowEntry>(doc.elements[0]);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 1u);
    QCOMPARE(row.cells[1].first[0].text, std::string("B"));
}

void TestSemanticComparison::TableSingleIntblEmptyTrailingCell() {
    // A second \cell with no \intbl in between closes an empty trailing cell.
    std::string rtf = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \cell\row}})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[0]));
    const auto& row = std::get<RtfTableRowEntry>(doc.elements[0]);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 0u);
}

void TestSemanticComparison::TableSingleIntblRoundtrip() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell B\cell \row}})",
                Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(saved);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[0]));
    const auto& row = std::get<RtfTableRowEntry>(doc.elements[0]);
    QCOMPARE(row.cells.size(), 2u);
    QCOMPARE(row.cells[0].first.size(), 1u);
    QCOMPARE(row.cells[0].first[0].text, std::string("A"));
    QCOMPARE(row.cells[1].first.size(), 1u);
    QCOMPARE(row.cells[1].first[0].text, std::string("B"));
}

void TestSemanticComparison::TableThenUnformattedParagraph() {
    // The paragraph after a table must not inherit the formatting of the
    // paragraph before the table: the table group restores the stream state.
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\pard\sa120 Before\par{\trowd \cellx2000 \intbl Cell\cell \row}\pard After\par})",
                Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(saved);
    QCOMPARE(doc.elements.size(), 3u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
    const auto& after = std::get<RtfParagraph>(doc.elements[2]);
    QCOMPARE(after.format.spaceAfter, 0);
}

void TestSemanticComparison::TableWithFormatting() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl {\b Bold}\b0 \cell \intbl Normal\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl Normal\cell \intbl Normal\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCellShading() {
    // Different effective shading colors
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;\red0\green0\blue255;}{\trowd \cellx2000 \clshdn1 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;\red0\green0\blue255;}{\trowd \cellx2000 \clshdn2 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCellShadingVsNoShading() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}{\trowd \cellx2000 \clshdn1 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SameCellShadingColorDifferentIndex() {
    // Same effective shading color at different color-table indices
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}{\trowd \cellx2000 \clshdn1 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;\red255\green0\blue0;}{\trowd \cellx2000 \clshdn2 \intbl A\cell \row}})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::TableOrderingParagraphTableParagraph() {
    std::string rtf = R"({\rtf1\ansi\deff0 Para A\par{\trowd \cellx2000 \intbl T\cell \row}Para B\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 3u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
}

void TestSemanticComparison::TableOrderingPTPTP() {
    std::string rtf = R"({\rtf1\ansi\deff0 P1\par{\trowd \cellx2000 \intbl T1\cell \row}P2\par{\trowd \cellx3000 \intbl T2\cell \row}P3\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 5u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[1]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[2]));
    QVERIFY(std::holds_alternative<RtfTableRowEntry>(doc.elements[3]));
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[4]));
}

void TestSemanticComparison::DifferentCellPadding() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clpadl100 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clpadl200 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentRowPadding() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \trpaddl100 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \trpaddl200 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticPaddingCellVsRow() {
    // Same effective padding: cell-level vs row-level
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \trpaddl100 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clpadl100 \intbl A\cell \row}})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTableAlignment() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trql \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trqc \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::RowBorderVsCellBorderSame() {
    // Row border and cell border produce same effective border
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trbrdrl\brdrs\brdrw10 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10 \intbl A\cell \row}})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::RowBorderVsCellBorderDifferent() {
    // Row border vs different cell border
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trbrdrl\brdrs\brdrw10 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrs\brdrw20 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentBorderStyle() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clbrdrl\brdrd\brdrw10 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentBorderColors() {
    // Same border-color index, different effective colors
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10\brdrcf1 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;}{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10\brdrcf1 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SameBorderColorDifferentIndex() {
    // Same effective border color at different color-table indices
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10\brdrcf1 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;\red255\green0\blue0;}{\trowd \cellx2000 \clbrdrl\brdrs\brdrw10\brdrcf2 \intbl A\cell \row}})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentDeflang() {
    std::string rtfA = R"({\rtf1\ansi\deff0\deflang1031 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\deflang1033 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentViewKind() {
    std::string rtfA = R"({\rtf1\ansi\deff0\viewkind4 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\viewkind3 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentUcByteCount() {
    std::string rtfA = R"({\rtf1\ansi\deff0\uc1 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\uc2 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticPlainVsManualReset() {
    std::string rtfA = R"({\rtf1\ansi\deff0\b Bold\i Italic\super Sup\plain Normal\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\b Bold\i Italic\super Sup\b0\i0\super0 Normal\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::SemanticPardVsManualReset() {
    // \pard (reset to defaults) and an explicit zeroing of each paragraph
    // property must produce the same second paragraph.
    std::string rtfA = R"({\rtf1\ansi\deff0\li500\fi200\ri300\qc\sb100\sa200 First\pard\ql Second\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\li500\fi200\ri300\qc\sb100\sa200 First\li0\fi0\ri0\sb0\sa0\ql Second\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DifferentDeff() {
    std::string rtfA = R"({\rtf1\ansi\deff0 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff1 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DeffGroupPersistent() {
    // \deff in subgroup changes the paragraph's defaultFontIndex
    // Both have \deff1 in subgroup, so both paragraphs should have defaultFontIndex=1
    std::string rtfA = R"({\rtf1\ansi\deff0\pard\plain\f0 Outside\par {\deff1\pard\plain\f1 Inside\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0\pard\plain\f0 Outside\par {\deff1\pard\plain\f0 Inside\par}})";
    // defaultFontIndex is the same (1) for both — the \f1 vs \f0 affects run font, not paragraph default
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DeffNestedGroupReverted() {
    // A \deff in the inner group must not leak into the following paragraph:
    // in A, Mid's default font reverts to the outer \deff1; in B, the inner
    // \deff2 value stays in scope for Mid.
    std::string fonttbl =
        "{\\fonttbl{\\f0\\fswiss\\fcharset0 Arial;}"
        "{\\f1\\fswiss\\fcharset0 Times New Roman;}"
        "{\\f2\\fswiss\\fcharset0 Courier New;}}";
    std::string rtfA =
        "{\\rtf1\\ansi\\deff0" + fonttbl +
        " {\\deff1 {\\deff2\\pard\\plain\\f2 Deep\\par}\\pard\\plain\\f1 Mid\\par}"
        "\\pard\\plain\\f0 Outer\\par}";
    std::string rtfB =
        "{\\rtf1\\ansi\\deff0" + fonttbl +
        " {\\deff1 {\\deff2\\pard\\plain\\f2 Deep\\par}\\pard\\deff2\\plain\\f1 Mid\\par}"
        "\\pard\\plain\\f0 Outer\\par}";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentDeftab() {
    std::string rtfA = R"({\rtf1\ansi\deff0\deftab180 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\deftab360 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DeftabGroupPersistent() {
    // \deftab in subgroup affects paragraphs inside the subgroup
    std::string rtfA = R"({\rtf1\ansi\deff0\deftab180\pard\plain Outside\par {\deftab720\pard\plain Inside\par}})";
    std::string rtfB = R"({\rtf1\ansi\deff0\deftab180\pard\plain Outside\par {\deftab360\pard\plain Inside\par}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DeftabNestedGroupReverted() {
    // A \deftab in the inner group must not leak into the following paragraph:
    // in A, Mid's default tab stop reverts to the outer \deftab360; in B, the
    // inner \deftab540 value stays in scope for Mid.
    std::string rtfA = R"({\rtf1\ansi\deff0\deftab180 {\deftab360 {\deftab540\pard\plain Deep\par}\pard\plain Mid\par}\pard\plain Outer\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\deftab180 {\deftab360 {\deftab540\pard\plain Deep\par}\pard\deftab540\plain Mid\par}\pard\plain Outer\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::HyperlinkExternalUrl() {
    // Parse a field group with HYPERLINK instruction
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt Click here}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::HyperlinkInternalBookmark() {
    // Parse a field group with internal bookmark link
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "#MyBookmark"}{\*\fldrslt Go to section}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::HyperlinkDifferentUrl() {
    // Different URLs should be detected as different
    std::string rtfA = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt Link}}\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://other.com"}{\*\fldrslt Link}}\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::HyperlinkWithBold() {
    // Hyperlink with bold formatting inside fldrslt
    std::string rtf = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt{\b Bold link}}}}\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::DifferentPntext() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\pntext\f0\'b7\tab}Bullet\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 Bullet\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::PntextDifferentFontFamilies() {
    // Same \f0 index but different font families — must be detected as different
    std::string rtfA = R"({\rtf1\ansi\deff0{\fonttbl{\f0\fswiss\fcharset0 Arial;}}{\pntext\f0\'b7\tab}Bullet\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\fonttbl{\f0\froman\fcharset0 Times New Roman;}}{\pntext\f0\'b7\tab}Bullet\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::PntextSameFamilyDifferentIndex() {
    // Different \f indices but same resolved family — must be identical
    std::string rtfA = R"({\rtf1\ansi\deff0{\fonttbl{\f0\fswiss\fcharset0 Arial;}}{\pntext\f0\'b7\tab}\f0 Bullet\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\fonttbl{\f0\froman\fcharset0 Times;}{\f1\fswiss\fcharset0 Arial;}}{\pntext\f1\'b7\tab}\f1 Bullet\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DoublePntextDuplicateDeduped() {
    // Some writers emit \pntext twice for one paragraph (once before \pard,
    // once inside it), differing only in the example literal. The duplicate
    // must be dropped so the roundtrip keeps only the last group.
    std::string rtfA = R"({\rtf1\ansi\deff0{\pntext\f0 2\tab}\pard{\pntext\f0 3\tab}Body\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\pntext\f0 3\tab}Body\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::DoublePntextDifferentFormattingNotDeduped() {
    // Different control words (\f0 vs \f1) are not a duplicate: both markers
    // must stay, so the double form differs from the single form.
    std::string rtfA = R"({\rtf1\ansi\deff0{\pntext\f0 2\tab}\pard{\pntext\f1 3\tab}Body\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\pntext\f1 3\tab}Body\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DoublePntextBodyBetweenNotDeduped() {
    // Body text between the two groups breaks the duplicate pattern: the
    // first marker must stay, so the double form differs from the form
    // with the first marker removed.
    std::string rtfA = R"({\rtf1\ansi\deff0{\pntext\f0 2\tab}\b Body\b0{\pntext\f0 3\tab}\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\b Body\b0{\pntext\f0 3\tab}\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentHighlight() {
    // Different highlight colors
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;}
{\highlight1 Highlighted}\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red0\green255\blue0;}
{\highlight1 Highlighted}\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticHighlight() {
    // Different colortbl indices → same resolved highlight color
    std::string rtfA = R"({\rtf1\ansi\deff0
{\colortbl ;\red255\green0\blue0;}
{\highlight1 Highlighted}\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0
{\colortbl ;\red0\green255\blue0;\red255\green0\blue0;}
{\highlight2 Highlighted}\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::NegativeFirstLineIndent() {
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0\fi-200 Text\par})");
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.firstLineIndent, -200);
}

void TestSemanticComparison::AsciiHelpersLocaleIndependent() {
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

void TestSemanticComparison::UnicodeCharIdenticalToLiteral() {
    // \u97? is the RTF unicode escape for 'a' (decimal 97 = U+0061) — must be identical to literal 'a'
    std::string rtfA = R"({\rtf1\ansi\deff0 a\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 \u97?\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::HexEscapeControlCharPresent() {
    // \'1c is the hex escape for 0x1C — must produce text with that character
    std::string rtf = R"({\rtf1\ansi\deff0 \'1c\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QCOMPARE(doc.elements.size(), 1u);
    QVERIFY(std::holds_alternative<RtfParagraph>(doc.elements[0]));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(!para.runs.empty());
    std::string text;
    for (const RtfRun& run : para.runs) text += run.text;
    QVERIFY(!text.empty());
    QCOMPARE(static_cast<unsigned char>(text[0]), 0x1c);
}

void TestSemanticComparison::HexEscapeControlCharMissing() {
    // \'1c must be different from empty text
    std::string rtfWithCtrl = R"({\rtf1\ansi\deff0 \'1c\par})";
    std::string rtfEmpty = R"({\rtf1\ansi\deff0 \par})";
    AssertRtfDifferent(rtfWithCtrl, rtfEmpty);
}

void TestSemanticComparison::HexEscapeEquivalentToUnicode() {
    // \'1c (hex) and \u28? (decimal 28 = 0x1C) represent the same codepoint
    std::string rtfHex = R"({\rtf1\ansi\deff0 \'1c\par})";
    std::string rtfUnicode = R"({\rtf1\ansi\deff0 \u28?\par})";
    AssertRtfIdentical(rtfHex, rtfUnicode);
}

void TestSemanticComparison::ListnameQuotedStringSkipped() {
    // \listname is a destination: the quoted name must be skipped whole —
    // a \list inside the name must not reset the list id
    std::string rtf = R"({\rtf1\ansi\deff0{\listtable{\list\listid1\listname"Q\list R"}\listlevel{\levelnfc23}}}\listid1\listlevel0 Item\par})";
    RtfDocument doc = RtfParser{}.Parse(rtf);
    QVERIFY(doc.unknownTags.empty());
    QCOMPARE(doc.elements.size(), 1u);
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.listId, 1);
    QCOMPARE(para.listStyle, RtfListStyle::Disc);
}

// Imported documents start with an empty block (document->clear() leaves one);
// find the block carrying the imported text.
static QTextBlock FindTextBlock(QTextDocument* doc, const QString& text) {
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
        if (b.text() == text) return b;
    return QTextBlock();
}

void TestSemanticComparison::TwipsUnitsImportMargins() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\li720\fi360\ri240\sb120\sa60 Text\par})", Rte::FormatMode::Rtf);
    QTextBlock block = FindTextBlock(editor.document(), "Text");
    QVERIFY(block.isValid());
    QTextBlockFormat fmt = block.blockFormat();
    QCOMPARE(static_cast<double>(fmt.leftMargin()), 36.0);
    QCOMPARE(static_cast<double>(fmt.textIndent()), 18.0);
    QCOMPARE(static_cast<double>(fmt.rightMargin()), 12.0);
    QCOMPARE(static_cast<double>(fmt.topMargin()), 6.0);
    QCOMPARE(static_cast<double>(fmt.bottomMargin()), 3.0);
}

void TestSemanticComparison::TwipsUnitsFirstLineIndentRoundtrip() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\fi-283 Text\par})", Rte::FormatMode::Rtf);
    QTextBlock block = FindTextBlock(editor.document(), "Text");
    QVERIFY(block.isValid());
    QCOMPARE(static_cast<double>(block.blockFormat().textIndent()), -14.15);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.firstLineIndent, -283);
}

void TestSemanticComparison::NegativeLineHeightRoundtrip() {
    // Negative \sl means "exactly" the absolute value (RTF spec); the sign
    // and \slmult0 must survive the roundtrip.
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\sl-312\slmult0 Text\par})", Rte::FormatMode::Rtf);
    QTextBlock block = FindTextBlock(editor.document(), "Text");
    QVERIFY(block.isValid());
    QCOMPARE(block.blockFormat().lineHeightType(), QTextBlockFormat::FixedHeight);
    QCOMPARE(static_cast<double>(block.blockFormat().lineHeight()), 15.6);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.lineHeight, -312);
    QCOMPARE(para.format.slMult, 0);
}

void TestSemanticComparison::PositiveLineHeightSlMult0Roundtrip() {
    // Explicit \slmult0 must not be clamped to 1 on export.
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\sl180\slmult0 Text\par})", Rte::FormatMode::Rtf);
    QTextBlock block = FindTextBlock(editor.document(), "Text");
    QVERIFY(block.isValid());
    QCOMPARE(block.blockFormat().lineHeightType(), QTextBlockFormat::FixedHeight);
    QCOMPARE(static_cast<double>(block.blockFormat().lineHeight()), 9.0);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.lineHeight, 180);
    QCOMPARE(para.format.slMult, 0);
}

void TestSemanticComparison::ConsecutiveNegativePositiveLineHeight() {
    // Sign change between paragraphs must be re-emitted, not inherited.
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\sl-312\slmult0 A\par\sl312\slmult0 B\par})", Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    QCOMPARE(doc.elements.size(), 2u);
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(first.format.lineHeight, -312);
    QCOMPARE(first.format.slMult, 0);
    QCOMPARE(second.format.lineHeight, 312);
    QCOMPARE(second.format.slMult, 0);
}

void TestSemanticComparison::PaginationFlagsParseAndReset() {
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

void TestSemanticComparison::PaginationFlagsRoundtrip() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\keepn A\par \pard B\par})", Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(first.format.keepNext);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(!second.format.keepNext);
}

void TestSemanticComparison::ParagraphDirectionParseAndReset() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\rtlpar A\par \pard\ltrpar B\par C\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(first.format.layoutDirection, Qt::RightToLeft);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(second.format.layoutDirection, Qt::LeftToRight);
    const RtfParagraph& third = std::get<RtfParagraph>(doc.elements[2]);
    QCOMPARE(third.format.layoutDirection, Qt::LeftToRight);
}

void TestSemanticComparison::CharDirectionParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0 A\rtlch B\ltrch C\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.runs.size(), 3u);
    QCOMPARE(para.runs[0].format.layoutDirection, Qt::LeftToRight);
    QCOMPARE(para.runs[1].format.layoutDirection, Qt::RightToLeft);
    QCOMPARE(para.runs[2].format.layoutDirection, Qt::LeftToRight);
}

void TestSemanticComparison::DirectionRoundtrip() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\rtlpar A\rtlch B\ltrch C\par \pard D\par})",
                Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(first.format.layoutDirection, Qt::RightToLeft);
    QCOMPARE(first.runs.size(), 3u);
    QCOMPARE(first.runs[0].format.layoutDirection, Qt::LeftToRight);
    QCOMPARE(first.runs[1].format.layoutDirection, Qt::RightToLeft);
    QCOMPARE(first.runs[2].format.layoutDirection, Qt::LeftToRight);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(second.format.layoutDirection, Qt::LeftToRight);
}

void TestSemanticComparison::FbidisRoundtrip() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\fbidis\ansi\deff0 Text\par})", Rte::FormatMode::Rtf);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    QVERIFY(doc.firstBidi);
}

void TestSemanticComparison::NoSuperSubClearsSuperAndSub() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\super *\nosupersub .\sub H\nosupersub I\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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


void TestSemanticComparison::WordUnderlineParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\ulw Word\ulnone plain\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.runs.size(), 2u);
    QVERIFY(para.runs[0].format.underline);
    QCOMPARE(para.runs[0].format.underlineStyle, RtfUnderlineStyle::Word);
    QVERIFY(!para.runs[1].format.underline);
    QCOMPARE(para.runs[1].format.underlineStyle, RtfUnderlineStyle::NoUnderline);
}


void TestSemanticComparison::ParaBorderBottomDoubleParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.borders[Side_Bottom].style, BorderStyle::Double);
    QCOMPARE(para.format.borders[Side_Bottom].width, 20);
    QCOMPARE(para.format.borders[Side_Bottom].colorIndex, 3);
    QCOMPARE(para.format.borders[Side_Bottom].spacing, 0);
    QCOMPARE(para.format.borders[Side_Top].style, BorderStyle::None);
    QCOMPARE(para.format.borders[Side_Left].style, BorderStyle::None);
    QCOMPARE(para.format.borders[Side_Right].style, BorderStyle::None);
}

void TestSemanticComparison::ParaBorderMultipleSidesParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrt\brdrs\brdrw10\brdrcf1 \brdrr\brdrs\brdrw10\brsp20 \brdrl\brdrdash\brdrw12\brdrcf2 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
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

void TestSemanticComparison::ParaBorderResetByPard() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(first.format.borders[Side_Bottom].style, BorderStyle::Double);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(second.format.borders[Side_Bottom].style, BorderStyle::None);
}





void TestSemanticComparison::DifferentParaBorder() {
    std::string rtfA = R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\brdrb\brdrs\brdrw20\brdrcf3 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentParaBorderWidth() {
    std::string rtfA = R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw20\brdrcf3 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\brdrb\brdrdb\brdrw10\brdrcf3 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentParaBorderColor() {
    // Same border-color index, different effective colors
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}\brdrb\brdrdb\brdrw20\brdrcf1 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;}\brdrb\brdrdb\brdrw20\brdrcf1 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticParaBorderColor() {
    // Same effective border color at different color-table indices
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}\brdrb\brdrdb\brdrw20\brdrcf1 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;\red255\green0\blue0;}\brdrb\brdrdb\brdrw20\brdrcf2 Text\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::ParaBorderBoxParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\box\brdrs\brdrw10\brdrcf1 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    for (TableSide side : kTableSides) {
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].style, BorderStyle::Solid);
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].width, 10);
        QCOMPARE(para.format.borders[static_cast<size_t>(side)].colorIndex, 1);
    }
}


void TestSemanticComparison::ParaBorderExoticStyleParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrt\brdrdashd\brdrw12\brdrcf2 \brdrb\brdrwavy\brdrw10 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.borders[Side_Top].style, BorderStyle::DashDot);
    QCOMPARE(para.format.borders[Side_Top].width, 12);
    QCOMPARE(para.format.borders[Side_Top].colorIndex, 2);
    QCOMPARE(para.format.borders[Side_Bottom].style, BorderStyle::Wavy);
    QCOMPARE(para.format.borders[Side_Bottom].width, 10);
}


void TestSemanticComparison::ParaBorderBetweenParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\brdrbtw\box\brdrs\brdrw10 A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(first.format.borderBetween);
    QCOMPARE(first.format.borders[Side_Bottom].style, BorderStyle::Solid);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(!second.format.borderBetween);
}


void TestSemanticComparison::DifferentParaBorderBetween() {
    std::string rtfA = R"({\rtf1\ansi\deff0\brdrbtw\box\brdrs\brdrw10 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\box\brdrs\brdrw10 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::ParaShadingSolidParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\cfpat4\cbpat4\shading10000 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.shading, 10000);
    QCOMPARE(para.format.fillColorIndex, 4);
    QCOMPARE(para.format.backColorIndex, 4);
    QCOMPARE(para.format.shadingPattern, ParaShadingPattern::None);
}

void TestSemanticComparison::ParaShadingPartialParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\shading5000\cfpat2\cbpat3 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.shading, 5000);
    QCOMPARE(para.format.fillColorIndex, 2);
    QCOMPARE(para.format.backColorIndex, 3);
}

void TestSemanticComparison::ParaShadingCbpatOnlyParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\cbpat2 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.shading, -1);
    QCOMPARE(para.format.fillColorIndex, -1);
    QCOMPARE(para.format.backColorIndex, 2);
}

void TestSemanticComparison::ParaShadingPatternParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\bgdkhoriz\cfpat1\cbpat2 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.shadingPattern, ParaShadingPattern::DarkHorizontal);
    QCOMPARE(para.format.fillColorIndex, 1);
    QCOMPARE(para.format.backColorIndex, 2);
}





void TestSemanticComparison::DifferentParaShading() {
    std::string rtfA = R"({\rtf1\ansi\deff0\cfpat4\cbpat4\shading10000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\cfpat4\cbpat4\shading5000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentParaShadingColor() {
    // Same fill-color index, different effective colors
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}\cfpat1\cbpat1\shading10000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;}\cfpat1\cbpat1\shading10000 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticParaShadingColor() {
    // Same effective fill/back colors at different color-table indices
    std::string rtfA = R"({\rtf1\ansi\deff0{\colortbl ;\red255\green0\blue0;}\cfpat1\cbpat1\shading10000 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\colortbl ;\red0\green0\blue255;\red255\green0\blue0;}\cfpat2\cbpat2\shading10000 Text\par})";
    AssertRtfIdentical(rtfA, rtfB);
}

void TestSemanticComparison::TabLeaderDotsParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\tqr\tldot\tx10376 Entry\tab 42\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.tabStops.size(), size_t{1});
    QCOMPARE(para.format.tabStops[0].position, 10376);
    QCOMPARE(para.format.tabStops[0].alignment, Qt::AlignRight);
    QCOMPARE(para.format.tabStops[0].leader, TabLeader::Dots);
}

void TestSemanticComparison::TabLeaderOtherParse() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0\tlhyph\tx720\tlul\tx1440\tleq\tx2160 Text\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements[0]);
    QCOMPARE(para.format.tabStops.size(), size_t{3});
    QCOMPARE(para.format.tabStops[0].leader, TabLeader::Hyphens);
    QCOMPARE(para.format.tabStops[1].leader, TabLeader::Underline);
    QCOMPARE(para.format.tabStops[2].leader, TabLeader::EqualSign);
}


void TestSemanticComparison::DifferentTabLeader() {
    std::string rtfA = R"({\rtf1\ansi\deff0\tqr\tldot\tx10376 Entry\tab 42\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\tqr\tlhyph\tx10376 Entry\tab 42\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::TwipsUnitsImportTabStop() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0\tqj\tx1440 Text\par})", Rte::FormatMode::Rtf);
    QTextBlock block = FindTextBlock(editor.document(), "Text");
    QVERIFY(block.isValid());
    const QList<QTextOption::Tab> tabs = block.blockFormat().tabPositions();
    QCOMPARE(tabs.size(), 1);
    QCOMPARE(static_cast<double>(tabs.first().position), 72.0);
}

void TestSemanticComparison::TwipsUnitsImportCellPadding() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0{\trowd\clpadl108\cellx720\intbl A\cell\row}\par})", Rte::FormatMode::Rtf);
    QTextFrame* root = editor.document()->rootFrame();
    QTextTable* table = nullptr;
    for (QTextFrame::iterator it = root->begin(); it != root->end() && table == nullptr; ++it)
        table = qobject_cast<QTextTable*>(it.currentFrame());
    QVERIFY(table != nullptr);
    QTextTableCell cell = table->cellAt(0, 0);
    QVERIFY(cell.isValid());
    QTextTableCellFormat cf = cell.format().toTableCellFormat();
    QCOMPARE(static_cast<double>(cf.leftPadding()), 5.4);
}

void TestSemanticComparison::TwipsUnitsExportMargins() {
    Rte::RichTextEdit editor;
    editor.setPlainText("Text");
    QTextCursor cursor(editor.document());
    cursor.select(QTextCursor::BlockUnderCursor);
    QTextBlockFormat fmt;
    fmt.setLeftMargin(36.0);
    fmt.setRightMargin(12.0);
    cursor.setBlockFormat(fmt);
    RtfDocument doc = RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.leftIndent, 720);
    QCOMPARE(para.format.rightIndent, 240);
}

void TestSemanticComparison::DefaultDeftabTwips() {
    // RTF 1.9.1 spec: default tab stop is 720 twips when \deftab is absent
    RtfDocument doc = RtfParser{}.Parse(R"({\rtf1\ansi\deff0 Text\par})");
    QCOMPARE(doc.defaultTabStopTwips, 720);
}

void TestSemanticComparison::DeepNestingThrows() {
    const std::string rtf = std::string(300, '{') + "x" + std::string(300, '}');
    QVERIFY(Throws<std::runtime_error>([&] { RtfParser{}.Parse(rtf); }));
}

void TestSemanticComparison::ModerateNestingParses() {
    const std::string rtf = "{\\rtf1\\ansi" + std::string(10, '{') +
        " Text" + std::string(10, '}') + "\\par}";
    std::string reason;
    QCOMPARE(CompareRtf(rtf, "{\\rtf1\\ansi Text\\par}", reason),
             RtfCompareResult::Identical);
    QVERIFY(reason.empty());
}

void TestSemanticComparison::IntegerOverflowThrows() {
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

void TestSemanticComparison::UnicodeSurrogatePair() {
    const std::string pairForm = "{\\rtf1\\ansi\\u55357\\u56832?\\par}";
    const std::string emojiUtf8 = "\xF0\x9F\x98\x80";

    RtfDocument parsed = RtfParser{}.Parse(pairForm);
    const RtfParagraph& para = std::get<RtfParagraph>(parsed.elements.front());
    QVERIFY(!para.runs.empty());
    QCOMPARE(para.runs.front().text, emojiUtf8);

    Rte::RichTextEdit editor;
    editor.Load(pairForm, Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    QVERIFY(saved.find("\\u128512?") != std::string::npos);
    RtfDocument reparsed = RtfParser{}.Parse(saved);
    const RtfParagraph& reparsedPara = std::get<RtfParagraph>(reparsed.elements.front());
    QVERIFY(!reparsedPara.runs.empty());
    QCOMPARE(reparsedPara.runs.front().text, emojiUtf8);
}

void TestSemanticComparison::LoneSurrogateThrows() {
    QVERIFY(Throws<std::runtime_error>(
        [] { RtfParser{}.Parse("{\\rtf1\\ansi\\u55357?\\par}"); }));
    QVERIFY(Throws<std::runtime_error>(
        [] { RtfParser{}.Parse("{\\rtf1\\ansi\\u56832?\\par}"); }));

    Rte::RichTextEdit editor;
    const char16_t loneHigh[] = {0xD83D};
    editor.setPlainText(QString::fromUtf16(loneHigh, 1));
    QVERIFY(Throws<std::runtime_error>(
        [&] { editor.Save(Rte::FormatMode::Rtf); }));
    const char16_t loneLow[] = {0xDE00};
    editor.setPlainText(QString::fromUtf16(loneLow, 1));
    QVERIFY(Throws<std::runtime_error>(
        [&] { editor.Save(Rte::FormatMode::Rtf); }));
}

void TestSemanticComparison::MalformedInputThrows() {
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

void TestSemanticComparison::InvalidFormatModeThrows() {
    Rte::RichTextEdit editor;
    QVERIFY(Throws<std::invalid_argument>([&] {
        editor.Load("x", static_cast<Rte::FormatMode>(42));
    }));
    QVERIFY(Throws<std::invalid_argument>([&] {
        editor.Save(static_cast<Rte::FormatMode>(42));
    }));
}

void TestSemanticComparison::ColortblMissingTrailingSemicolon() {
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0{\colortbl\red255\green0\blue0}Hello\par})");
    QCOMPARE(doc.colors.size(), std::size_t{1});
    QCOMPARE(doc.colors[0].red, 255);
    QCOMPARE(doc.colors[0].green, 0);
    QCOMPARE(doc.colors[0].blue, 0);
    QVERIFY(!doc.elements.empty());
}

void TestSemanticComparison::NonMonotonicCellxClamped() {
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx1000 \intbl A\cell \intbl B\cell \row}})",
                Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    // Second width would be -1000 twips; clamped to 0, so both \cellx stay 2000
    int occurrences = 0;
    for (std::size_t at = saved.find("\\cellx2000"); at != std::string::npos;
         at = saved.find("\\cellx2000", at + 1)) {
        ++occurrences;
    }
    QCOMPARE(occurrences, 2);
    QVERIFY(saved.find("\\cellx-") == std::string::npos);
}

void TestSemanticComparison::ExportTableWithoutConstraints() {
    Rte::RichTextEdit editor;
    QTextCursor cursor(editor.document());
    QTextTable* table = cursor.insertTable(1, 2);
    QTextTableFormat fmt = table->format();
    fmt.setColumnWidthConstraints(QVector<QTextLength>());
    table->setFormat(fmt);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    QVERIFY(saved.find("\\cellx") != std::string::npos);
}

void TestSemanticComparison::NestedTableThrows() {
    QVERIFY(Throws<std::runtime_error>([] {
        RtfParser{}.Parse(R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl {\trowd \cellx1000 \intbl X\cell \row}\cell \row}})");
    }));
}

void TestSemanticComparison::RaggedTableParses() {
    // \row without \trowd, \cell without \intbl, double \row: no throw
    RtfParser{}.Parse(R"({\rtf1\ansi\deff0\row \cell \row})");
    // Second row has fewer cells than the first row's \cellx count
    RtfDocument doc = RtfParser{}.Parse(
        R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell \intbl B\cell \row}{\trowd \cellx2000 \cellx4000 \intbl C\cell \row}})");
    QCOMPARE(doc.elements.size(), std::size_t{2});
}

void TestSemanticComparison::ImageGoalSizeUsed() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const std::string hex = QString::fromLatin1(pngData.toHex().data()).toStdString();
    Rte::RichTextEdit editor;
    editor.Load("{\\rtf1\\ansi\\deff0{\\pict\\pngblip\\picwgoal400\\pichgoal120 " + hex + "}\\par}",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QCOMPARE(fmt.width(), 20.0); // 400 twips / 20
    QCOMPARE(fmt.height(), 6.0);  // 120 twips / 20
}

void TestSemanticComparison::ImagePicSizeScaled() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const std::string hex = QString::fromLatin1(pngData.toHex().data()).toStdString();
    Rte::RichTextEdit editor;
    editor.Load("{\\rtf1\\ansi\\deff0{\\pict\\pngblip\\picw200\\pich100\\picscalex50\\picscaley50 " + hex + "}\\par}",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QVERIFY(qAbs(fmt.width() - 200.0 * (96.0 / 72.0) * 0.5) < 0.01);
    QVERIFY(qAbs(fmt.height() - 100.0 * (96.0 / 72.0) * 0.5) < 0.01);
}

void TestSemanticComparison::ImageGoalWinsOverPic() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const std::string hex = QString::fromLatin1(pngData.toHex().data()).toStdString();
    Rte::RichTextEdit editor;
    editor.Load("{\\rtf1\\ansi\\deff0{\\pict\\pngblip\\picw1000\\pich1000\\picwgoal400\\pichgoal200 " + hex + "}\\par}",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QCOMPARE(fmt.width(), 20.0);
    QCOMPARE(fmt.height(), 10.0);
}

void TestSemanticComparison::ExportImageGoalInTwips() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const std::string hex = QString::fromLatin1(pngData.toHex().data()).toStdString();
    Rte::RichTextEdit editor;
    editor.Load("{\\rtf1\\ansi\\deff0{\\pict\\pngblip\\picwgoal400\\pichgoal120 " + hex + "}\\par}",
                Rte::FormatMode::Rtf);
    const std::string saved = editor.Save(Rte::FormatMode::Rtf);
    QVERIFY(saved.find("\\picwgoal400") != std::string::npos);
    QVERIFY(saved.find("\\pichgoal120") != std::string::npos);
}

// Compute default font family before any test runs: the semantic comparator
// falls back to it for runs without a \fonttbl entry.
static void InitDefaultFontFamily() {
    extern std::string gDefaultFontFamily;
    gDefaultFontFamily = QFont().family().toStdString();
}

static int RunTest(int argc, char **argv) {
    QApplication app(argc, argv);

    InitDefaultFontFamily();

    TestSemanticComparison test;
    return QTest::qExec(&test, argc, argv);
}

int main(int argc, char **argv) {
    return RunTest(argc, argv);
}

#include "TestSemanticComparison.moc"
