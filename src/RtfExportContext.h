#pragma once

#include "RtfQtConversions.h"

#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTableCellFormat>
#include <QTextTable>

#include <array>
#include <cstddef>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace Rte {

using DoubleGetter = double (QTextTableCellFormat::*)() const;
using BorderStyleGetter = QTextFrameFormat::BorderStyle (QTextTableCellFormat::*)() const;
using BorderBrushGetter = QBrush (QTextTableCellFormat::*)() const;

using DoubleGetter = double (QTextTableCellFormat::*)() const;
using BorderStyleGetter = QTextFrameFormat::BorderStyle (QTextTableCellFormat::*)() const;
using BorderBrushGetter = QBrush (QTextTableCellFormat::*)() const;

inline constexpr std::array<DoubleGetter, 4> kBorderWidthGetters = {{
    &QTextTableCellFormat::leftBorder, &QTextTableCellFormat::topBorder,
    &QTextTableCellFormat::rightBorder, &QTextTableCellFormat::bottomBorder,
}};

inline constexpr std::array<BorderStyleGetter, 4> kBorderStyleGetters = {{
    &QTextTableCellFormat::leftBorderStyle, &QTextTableCellFormat::topBorderStyle,
    &QTextTableCellFormat::rightBorderStyle, &QTextTableCellFormat::bottomBorderStyle,
}};

inline constexpr std::array<BorderBrushGetter, 4> kBorderBrushGetters = {{
    &QTextTableCellFormat::leftBorderBrush, &QTextTableCellFormat::topBorderBrush,
    &QTextTableCellFormat::rightBorderBrush, &QTextTableCellFormat::bottomBorderBrush,
}};

inline constexpr std::array<DoubleGetter, 4> kPaddingGetters = {{
    &QTextTableCellFormat::leftPadding, &QTextTableCellFormat::topPadding,
    &QTextTableCellFormat::rightPadding, &QTextTableCellFormat::bottomPadding,
}};

struct CellBorderInfo {
    double width = 0;
    QTextFrameFormat::BorderStyle style = QTextFrameFormat::BorderStyle_None;
    int colorIdx = 0;
    bool operator==(const CellBorderInfo&) const = default;
};

struct AnchorRange {
    std::size_t fragIdxStart;
    std::size_t fragIdxEnd; // inclusive
    std::string url;
};

const char* UnderlineStyleTag(RtfUnderlineStyle style);
void WriteConditionalFormatOff(std::ostringstream& out, const RtfRunFormat& cur,
                               const RtfRunFormat& lastEmitted, bool trailingSpace);
bool IsFormatActive(const RtfRunFormat& fmt);
bool WritePlainTextOff(std::ostringstream& out, const RtfRunFormat& fmt);
RtfUnderlineStyle EffectiveUnderlineStyle(const QTextCharFormat& fmt);
int FindColorIndex(const std::vector<QColor>& colorList, const QColor& color);
std::string RtfEscape(const QString& text);
std::string AlignmentToRtf(Qt::Alignment alignment);
void EmitColorEntry(std::ostream& out, const QColor& color);
void EmitTwipsTag(std::ostringstream& out, double val, const char* tag);
void EmitParaFormatting(std::ostringstream& out, const QTextBlockFormat& blockFmt,
                        const std::vector<QColor>& colorList);
bool NeedsParaReset(const QTextBlockFormat& last, const QTextBlockFormat& blockFmt);
void EmitParaFormattingIfNeeded(std::ostringstream& out, const QTextBlockFormat& blockFmt,
                                QTextBlockFormat& lastParaFmt, bool& lastParaFmtSet,
                                const std::vector<QColor>& colorList);
void CollectColor(const QColor& col, std::vector<QColor>& list);
int LookupColorIndex(const QColor& col, const std::vector<QColor>& list);
void CollectBorderColor(const QBrush& brush, std::vector<QColor>& colorList);
CellBorderInfo ReadCellBorder(const QTextTableCellFormat& cf, const std::vector<QColor>& colorList,
                              TableSide side);
void EmitBorderSpec(std::ostringstream& out, double width, QTextFrameFormat::BorderStyle style,
                    int colorIdx);
void EmitBorderSide(std::ostringstream& out, const char* sideTag, double width,
                    QTextFrameFormat::BorderStyle style, int colorIdx);

// Identity of a \fonttbl entry: the same family can appear with different
// charsets and must roundtrip as distinct entries.
struct FontKey {
    std::string family;
    int fcharset = 0;
    auto operator<=>(const FontKey&) const = default;
};

// Resources collected from a pre-scan of the document, shared by the
// header (fonttbl/colortbl/listtable) and content emission.
struct DocumentResources {
    // Keyed by FontKey: assigns each distinct (family, fcharset) a \f index.
    std::map<FontKey, int> fontMap;
    std::vector<QColor> colorList;
    std::vector<QColor> bgColorList;
    // Collected lists in document order; a list's \listid is its index + 1.
    std::vector<std::pair<const QTextList*, RtfListStyle>> lists;
    int defaultFontIdx = 0;
};

void CollectDocumentResources(const QTextDocument& document, const QFont& defaultFont,
                              DocumentResources& res);
void CollectTableCellColors(QTextFrame* frame, std::vector<QColor>& colorList);

void EmitPictHeader(std::ostringstream& out, const QString& blipTag, qreal width, qreal height);
std::string EmitImageAsPict(const QTextDocument& doc, const QString& name, qreal width, qreal height);

void CollectAnchorRanges(const QTextBlock& block, std::vector<AnchorRange>& ranges,
                         std::map<std::size_t, std::size_t>& fragToRange);

struct BlockExportContext {
    std::ostringstream& out;
    const QTextDocument& document;
    const QFont& defaultFont;
    const std::map<FontKey, int>& fontMap;
    const std::vector<QColor>& colorList;
    const std::vector<QColor>& bgColorList;
    // Collected lists in document order; a list's \listid is its index + 1.
    const std::vector<std::pair<const QTextList*, RtfListStyle>>& lists;
    int defaultFontIdx;
    int defaultTabStopTwips;
    RtfRunFormat carriedOverFormat{};
    QTextBlockFormat lastParaFmt{};
    bool lastParaFmtSet = false;
    int deffDeftabGroupDepth = 0;
    bool firstBlock = true;

    void ExportBlock(const QTextBlock& block, bool isTableCell, bool justAfterTable = false);

    void EmitTextRuns(const QTextBlock& block, const std::vector<AnchorRange>& anchorRanges,
                      const std::map<std::size_t, std::size_t>& fragToAnchorRange, bool inListGroup,
                      const RtfRunFormat& initialLastEmitted);

    // Convert a QTextCharFormat to the RtfRunFormat this export emits,
    // resolving font/color indices against this document's tables.
    RtfRunFormat CharFormatToRtfRunFormat(const QTextCharFormat& charFmt) const;

    // Emit the tags that transition lastEmitted to cur (turn-offs then
    // turn-ons) and update lastEmitted to cur.
    void EmitFormatDelta(const RtfRunFormat& cur, RtfRunFormat& lastEmitted, bool firstRun);

    void CloseBlockGroups(bool plain, bool inListGroup) {
        if (plain) out << "\\plain";
        out << "\\par" << std::string(static_cast<std::size_t>(deffDeftabGroupDepth), '}');
        deffDeftabGroupDepth = 0;
        if (inListGroup) out << '}';
        out << "\n";
    }
};

void ExportTable(std::ostringstream& out, QTextTable* table,
                 const std::vector<QColor>& colorList, BlockExportContext& exportCtx);

} // namespace Rte
