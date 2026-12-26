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

std::string PictHex(const QByteArray& data) {
    return QString::fromLatin1(data.toHex().data()).toStdString();
}

std::string MakePictRtf(const QByteArray& data, const std::string& controls = "",
                        const char* blip = "pngblip") {
    return "{\\pict\\" + std::string(blip) + controls + " " + PictHex(data) + "}";
}

RtfDocument ParseSaved(const Rte::RichTextEdit& editor) {
    return RtfParser{}.Parse(editor.Save(Rte::FormatMode::Rtf));
}

RtfDocument RoundtripParse(const std::string& rtf) {
    Rte::RichTextEdit editor;
    editor.Load(rtf, Rte::FormatMode::Rtf);
    return ParseSaved(editor);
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
    void FontSizeZeroRoundtrip();
    void SemanticSplitRun();

    // False negative guards — must flag as different
    void DifferentAlignment();
    void DifferentIndent();
    void DifferentFirstLineIndent();
    void DifferentSuperscript();
    void DifferentSubscript();
    void DifferentFontSize();
    void DifferentFontSizeZero();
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
    void TabAlignDecimal_data();
    void TabAlignDecimal();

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

    // Language ID
    void DifferentLangId();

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

    // Whitespace preservation and underline control words
    void SemanticUlSynonyms();

    // Hyperlinks — field parsing and roundtrip
    void HyperlinkDifferentUrl();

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
    void TableSingleIntblRoundtrip();
    void TableThenUnformattedParagraph();
    void TableWithFormatting();

    // Table padding
    void DifferentCellPadding();
    void DifferentRowPadding();
    void SemanticPaddingCellVsRow();

    // Table alignment
    void DifferentTableAlignment();

    // \trleft / \trw / \trwWidth / \clwWidth preservation
    void DifferentTableLeftPosition();
    void DifferentBareTableWidth();
    void DifferentTablePreferredWidth();
    void DifferentTablePreferredWidthType();
    void DifferentCellPreferredWidth();
    void DifferentTableRowGap();
    void DifferentCodePage();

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

    // Unicode escape equivalence
    void UnicodeCharIdenticalToLiteral();
    void HexEscapeControlCharMissing();
    void HexEscapeEquivalentToUnicode();

    // Unit conversions — RTF spec: \li/\fi/\ri/\sb/\sa/\tx are twips (20/pt)
    void TwipsUnitsImportMargins();
    void TwipsUnitsFirstLineIndentRoundtrip();
    void NegativeLineHeightRoundtrip();
    void PositiveLineHeightSlMult0Roundtrip();
    void ConsecutiveNegativePositiveLineHeight();
    void NegativeExpndRoundtrip();
    void ExpndUnitRoundtrip();
    void PaginationFlagsRoundtrip();
    void DirectionRoundtrip();
    void FbidisRoundtrip();
    void DifferentParaBorder();
    void DifferentParaBorderWidth();
    void DifferentParaBorderSpacing();
    void DifferentParaBorderColor();
    void SemanticParaBorderColor();
    void DifferentParaBorderBetween();
    void DifferentParaShading();
    void DifferentParaShadingColor();
    void DifferentShadingPattern();
    void SemanticParaShadingColor();
    void DifferentTabLeader();
    void TwipsUnitsImportTabStop();
    void TwipsUnitsImportCellPadding();
    void TwipsUnitsExportMargins();

    // Robustness against hostile/malformed input
    void ModerateNestingParses();
    void UnicodeSurrogatePair();
    void LoneSurrogateThrows();
    void InvalidFormatModeThrows();

    // Tables: malformed cellx / missing constraints
    void NonMonotonicCellxClamped();
    void ExportTableWithoutConstraints();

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

void TestSemanticComparison::FontSizeZeroRoundtrip() {
    // \fs0 marks invisible text and must survive import and export as
    // \fs0, not be materialized as the default size.
    RtfDocument doc = RoundtripParse(
        R"({\rtf1\ansi\deff0\fs33 A\fs0 B\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.runs.size(), 2u);
    QCOMPARE(para.runs[0].format.fontSize, 33);
    QCOMPARE(para.runs[1].format.fontSize, 0);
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

void TestSemanticComparison::DifferentFontSizeZero() {
    // \fs0 marks invisible text, distinct from any real size
    std::string rtfA = R"({\rtf1\ansi\deff0\fs33 A\fs0 B\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\fs33 A\fs33 B\par})";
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

void TestSemanticComparison::TabAlignDecimal_data() {
    QTest::addColumn<QString>("otherAlign");
    QTest::newRow("center") << QString("\\tqc");
    QTest::newRow("right") << QString("\\tqr");
    QTest::newRow("left") << QString();
}

void TestSemanticComparison::TabAlignDecimal() {
    QFETCH(QString, otherAlign);
    std::string rtfA = R"({\rtf1\ansi\deff0\tqd\tx1000 Text\par})";
    std::string rtfB = "{\\rtf1\\ansi\\deff0" + otherAlign.toStdString() +
        R"(\tx1000 Text\par})";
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
    std::string rtfA = R"({\rtf1\ansi\deff0)" + MakePictRtf(png1) + R"(\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0)" + MakePictRtf(png1) + MakePictRtf(png2) + R"(\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentImageFormat() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    const QByteArray bmpData = EncodeImage(255, 0, 0, "BMP");
    std::string rtfA = R"({\rtf1\ansi\deff0)" + MakePictRtf(pngData) + R"(\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0)" + MakePictRtf(bmpData, "", "dibitmap") + R"(\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentImageData() {
    const QByteArray png1 = EncodeImage(255, 0, 0, "PNG");
    const QByteArray png2 = EncodeImage(0, 255, 0, "PNG");
    std::string rtfA = R"({\rtf1\ansi\deff0)" + MakePictRtf(png1) + R"(\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0)" + MakePictRtf(png2) + R"(\par})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::SemanticImageData() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    std::string rtfA = R"({\rtf1\ansi\deff0)" +
        MakePictRtf(pngData, R"(\picwgoal100\pichgoal100)") + R"(\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0)" +
        MakePictRtf(pngData, R"(\picwgoal200\pichgoal200)") + R"(\par})";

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







void TestSemanticComparison::SemanticUlSynonyms() {
    // \ul ... \ul0 and \ul ... \ulnone must be semantically identical
    std::string rtfUl0 = R"({\rtf1\ansi\deff0{\ul Text}\ul0\par})";
    std::string rtfUlNone = R"({\rtf1\ansi\deff0{\ul Text}\ulnone\par})";
    AssertRtfIdentical(rtfUl0, rtfUlNone);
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





void TestSemanticComparison::TableSingleIntblRoundtrip() {
    RtfDocument doc = RoundtripParse(
        R"({\rtf1\ansi\deff0{\trowd \cellx2000 \cellx4000 \intbl A\cell B\cell \row}})");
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
    RtfDocument doc = RoundtripParse(
        R"({\rtf1\ansi\deff0\pard\sa120 Before\par{\trowd \cellx2000 \intbl Cell\cell \row}\pard After\par})");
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

void TestSemanticComparison::DifferentTableLeftPosition() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trleft36 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trleft72 \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentBareTableWidth() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trw2000 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trw4000 \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTablePreferredWidth() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trwWidth2000\trftsWidth3 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trwWidth4000\trftsWidth3 \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTablePreferredWidthType() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trwWidth50\trftsWidth2 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trwWidth50\trftsWidth3 \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentCellPreferredWidth() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clwWidth2000\clftsWidth3 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \clwWidth1000\clftsWidth3 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
}

void TestSemanticComparison::DifferentTableRowGap() {
    std::string rtfA = R"({\rtf1\ansi\deff0{\trowd \trgaph40 \cellx2000 \intbl A\cell \row}})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\trowd \trgaph80 \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfB);
    std::string rtfC = R"({\rtf1\ansi\deff0{\trowd \cellx2000 \intbl A\cell \row}})";
    AssertRtfDifferent(rtfA, rtfC);
}

void TestSemanticComparison::DifferentCodePage() {
    std::string rtfA = R"({\rtf1\ansi\ansicpg1252\deff0 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\ansicpg1253\deff0 Text\par})";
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



void TestSemanticComparison::HyperlinkDifferentUrl() {
    // Different URLs should be detected as different
    std::string rtfA = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://example.com"}{\*\fldrslt Link}}\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0{\field{\*\fldinst HYPERLINK "https://other.com"}{\*\fldrslt Link}}\par})";
    AssertRtfDifferent(rtfA, rtfB);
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



void TestSemanticComparison::UnicodeCharIdenticalToLiteral() {
    // \u97? is the RTF unicode escape for 'a' (decimal 97 = U+0061) — must be identical to literal 'a'
    std::string rtfA = R"({\rtf1\ansi\deff0 a\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0 \u97?\par})";
    AssertRtfIdentical(rtfA, rtfB);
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
    RtfDocument doc = ParseSaved(editor);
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
    RtfDocument doc = ParseSaved(editor);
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
    RtfDocument doc = ParseSaved(editor);
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.lineHeight, 180);
    QCOMPARE(para.format.slMult, 0);
}

void TestSemanticComparison::ConsecutiveNegativePositiveLineHeight() {
    // Sign change between paragraphs must be re-emitted, not inherited.
    RtfDocument doc = RoundtripParse(R"({\rtf1\ansi\deff0\sl-312\slmult0 A\par\sl312\slmult0 B\par})");
    QCOMPARE(doc.elements.size(), 2u);
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QCOMPARE(first.format.lineHeight, -312);
    QCOMPARE(first.format.slMult, 0);
    QCOMPARE(second.format.lineHeight, 312);
    QCOMPARE(second.format.slMult, 0);
}

void TestSemanticComparison::NegativeExpndRoundtrip() {
    // Condensed (negative) character spacing must survive import and
    // export, not be dropped on either side.
    RtfDocument doc = RoundtripParse(
        R"({\rtf1\ansi\deff0\fs24\expndtw-4 ABC\expndtw0 DEF\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.runs.size(), 2u);
    QCOMPARE(para.runs[0].format.expnd, -4);
    QCOMPARE(para.runs[1].format.expnd, 0);
}

void TestSemanticComparison::ExpndUnitRoundtrip() {
    // \expnd20 is 20 quarter-points = 100 twips; export re-emits it as
    // \expndtw, so the re-parsed value must be 100 twips, not 20.
    RtfDocument doc = RoundtripParse(
        R"({\rtf1\ansi\deff0\fs24\expnd20 ABC\expnd0 DEF\par})");
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.runs.size(), 2u);
    QCOMPARE(para.runs[0].format.expnd, 100);
    QCOMPARE(para.runs[1].format.expnd, 0);
}


void TestSemanticComparison::PaginationFlagsRoundtrip() {
    RtfDocument doc = RoundtripParse(R"({\rtf1\ansi\deff0\keepn A\par \pard B\par})");
    const RtfParagraph& first = std::get<RtfParagraph>(doc.elements[0]);
    QVERIFY(first.format.keepNext);
    const RtfParagraph& second = std::get<RtfParagraph>(doc.elements[1]);
    QVERIFY(!second.format.keepNext);
}



void TestSemanticComparison::DirectionRoundtrip() {
    RtfDocument doc = RoundtripParse(R"({\rtf1\ansi\deff0\rtlpar A\rtlch B\ltrch C\par \pard D\par})");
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
    RtfDocument doc = RoundtripParse(R"({\rtf1\fbidis\ansi\deff0 Text\par})");
    QVERIFY(doc.firstBidi);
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







void TestSemanticComparison::DifferentParaBorderBetween() {
    std::string rtfA = R"({\rtf1\ansi\deff0\brdrbtw\box\brdrs\brdrw10 Text\par})";
    std::string rtfB = R"({\rtf1\ansi\deff0\box\brdrs\brdrw10 Text\par})";
    AssertRtfDifferent(rtfA, rtfB);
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
    RtfDocument doc = ParseSaved(editor);
    const RtfParagraph& para = std::get<RtfParagraph>(doc.elements.front());
    QCOMPARE(para.format.leftIndent, 720);
    QCOMPARE(para.format.rightIndent, 240);
}



void TestSemanticComparison::ModerateNestingParses() {
    const std::string rtf = "{\\rtf1\\ansi" + std::string(10, '{') +
        " Text" + std::string(10, '}') + "\\par}";
    std::string reason;
    QCOMPARE(CompareRtf(rtf, "{\\rtf1\\ansi Text\\par}", reason),
             RtfCompareResult::Identical);
    QVERIFY(reason.empty());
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


void TestSemanticComparison::InvalidFormatModeThrows() {
    Rte::RichTextEdit editor;
    QVERIFY(Throws<std::invalid_argument>([&] {
        editor.Load("x", static_cast<Rte::FormatMode>(42));
    }));
    QVERIFY(Throws<std::invalid_argument>([&] {
        editor.Save(static_cast<Rte::FormatMode>(42));
    }));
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



void TestSemanticComparison::ImageGoalSizeUsed() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0)" + MakePictRtf(pngData, R"(\picwgoal400\pichgoal120)") + R"(\par})",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QCOMPARE(fmt.width(), 20.0); // 400 twips / 20
    QCOMPARE(fmt.height(), 6.0);  // 120 twips / 20
}

void TestSemanticComparison::ImagePicSizeScaled() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0)" + MakePictRtf(pngData, R"(\picw200\pich100\picscalex50\picscaley50)") + R"(\par})",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QVERIFY(qAbs(fmt.width() - 200.0 * (96.0 / 72.0) * 0.5) < 0.01);
    QVERIFY(qAbs(fmt.height() - 100.0 * (96.0 / 72.0) * 0.5) < 0.01);
}

void TestSemanticComparison::ImageGoalWinsOverPic() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0)" + MakePictRtf(pngData, R"(\picw1000\pich1000\picwgoal400\pichgoal200)") + R"(\par})",
                Rte::FormatMode::Rtf);
    QTextImageFormat fmt = FirstImageFormat(editor.document());
    QVERIFY(fmt.isValid());
    QCOMPARE(fmt.width(), 20.0);
    QCOMPARE(fmt.height(), 10.0);
}

void TestSemanticComparison::ExportImageGoalInTwips() {
    const QByteArray pngData = EncodeImage(255, 0, 0, "PNG");
    Rte::RichTextEdit editor;
    editor.Load(R"({\rtf1\ansi\deff0)" + MakePictRtf(pngData, R"(\picwgoal400\pichgoal120)") + R"(\par})",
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
