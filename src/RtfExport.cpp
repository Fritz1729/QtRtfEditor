#include "RtfExport.h"
#include "RtfQtConversions.h"

#include <QTextDocument>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextFrame>
#include <QTextTable>
#include <QTextTableFormat>
#include <QTextTableCell>
#include <QFont>
#include <QTextBlockFormat>
#include <QTextListFormat>
#include <QTextList>
#include <QTextOption>
#include <QString>
#include <QByteArray>
#include <QImage>
#include <QBuffer>
#include <QtGlobal>

#include <algorithm>
#include <stdexcept>
#include <array>
#include <cmath>
#include <cstdint>

#include <map>
#include <sstream>

using namespace std;

namespace Rte {

namespace {

RtfLevelNfc ListStyleToLevelNfc(RtfListStyle style) {
    switch (style) {
        case RtfListStyle::Number: return RtfLevelNfc::Arabic;
        case RtfListStyle::Roman:  return RtfLevelNfc::LowerRoman;
        case RtfListStyle::Letter: return RtfLevelNfc::LowerAlpha;
        case RtfListStyle::Disc:     [[fallthrough]];
        case RtfListStyle::Circle:   [[fallthrough]];
        case RtfListStyle::Square:   [[fallthrough]];
        case RtfListStyle::Box:      [[fallthrough]];
        case RtfListStyle::Check:    [[fallthrough]];
        case RtfListStyle::None:     [[fallthrough]];
        default:                     return RtfLevelNfc::Bullet;
    }
}

using DoubleGetter = double (QTextTableCellFormat::*)() const;
using BorderStyleGetter = QTextFrameFormat::BorderStyle (QTextTableCellFormat::*)() const;
using BorderBrushGetter = QBrush (QTextTableCellFormat::*)() const;

constexpr array<DoubleGetter, 4> kBorderWidthGetters = {{
    &QTextTableCellFormat::leftBorder, &QTextTableCellFormat::topBorder,
    &QTextTableCellFormat::rightBorder, &QTextTableCellFormat::bottomBorder,
}};

constexpr array<BorderStyleGetter, 4> kBorderStyleGetters = {{
    &QTextTableCellFormat::leftBorderStyle, &QTextTableCellFormat::topBorderStyle,
    &QTextTableCellFormat::rightBorderStyle, &QTextTableCellFormat::bottomBorderStyle,
}};

constexpr array<BorderBrushGetter, 4> kBorderBrushGetters = {{
    &QTextTableCellFormat::leftBorderBrush, &QTextTableCellFormat::topBorderBrush,
    &QTextTableCellFormat::rightBorderBrush, &QTextTableCellFormat::bottomBorderBrush,
}};

constexpr array<DoubleGetter, 4> kPaddingGetters = {{
    &QTextTableCellFormat::leftPadding, &QTextTableCellFormat::topPadding,
    &QTextTableCellFormat::rightPadding, &QTextTableCellFormat::bottomPadding,
}};

const char* UnderlineStyleTag(RtfUnderlineStyle style) {
    switch (style) {
        case RtfUnderlineStyle::NoUnderline:    return "";
        case RtfUnderlineStyle::Single:         return "\\ul";
        case RtfUnderlineStyle::Dash:           return "\\uldash";
        case RtfUnderlineStyle::DotLine:        return "\\uld";
        case RtfUnderlineStyle::DashDotLine:    return "\\uldashd";
        case RtfUnderlineStyle::DashDotDotLine: return "\\uldashdd";
        case RtfUnderlineStyle::Wave:           return "\\ulth";
        case RtfUnderlineStyle::SpellCheck:     return "";
        case RtfUnderlineStyle::Double:         return "\\uldb";
        case RtfUnderlineStyle::Thick:          return "\\ulth";
        case RtfUnderlineStyle::COUNT:
        default: throw std::runtime_error("unknown RtfUnderlineStyle");
    }
}

void WriteConditionalFormatOff(ostringstream& out, const RtfRunFormat& cur, const RtfRunFormat& lastEmitted, bool trailingSpace) {
    const char* space = trailingSpace ? " " : "";
    if (!cur.bold && lastEmitted.bold) out << "\\b0" << space;
    if (!cur.italic && lastEmitted.italic) out << "\\i0" << space;
    if (!cur.superscript && lastEmitted.superscript) out << "\\super0" << space;
    if (!cur.subscript && lastEmitted.subscript) out << "\\sub0" << space;
    if (cur.colorIndex == 0 && lastEmitted.colorIndex != 0) out << "\\cf0" << space;
    if (cur.bgColorIndex == 0 && lastEmitted.bgColorIndex != 0) out << "\\cb0" << space;
    if (cur.underlineStyle == RtfUnderlineStyle::NoUnderline && lastEmitted.underlineStyle != RtfUnderlineStyle::NoUnderline)
        out << "\\ul0" << space;
    if (!cur.strikeOut && lastEmitted.strikeOut) out << "\\strike0" << space;
    if (cur.capitalization == QFont::MixedCase && lastEmitted.capitalization == QFont::AllUppercase)
        out << "\\caps0" << space;
    if (cur.capitalization == QFont::MixedCase && lastEmitted.capitalization == QFont::SmallCaps)
        out << "\\scaps0" << space;
    if (!cur.kerning && lastEmitted.kerning) out << "\\kerning0" << space;
    if (!cur.protected_ && lastEmitted.protected_) out << "\\protect0" << space;
    if (cur.upOffset == 0 && lastEmitted.upOffset != 0) out << "\\up0" << space;
    if (cur.dnOffset == 0 && lastEmitted.dnOffset != 0) out << "\\dn0" << space;
    if (cur.ulColorIndex == 0 && lastEmitted.ulColorIndex != 0) out << "\\ulc0" << space;
}

bool IsFormatActive(const RtfRunFormat& fmt) {
    return fmt.bold || fmt.italic || fmt.superscript || fmt.subscript ||
        fmt.colorIndex > 0 || fmt.bgColorIndex > 0 ||
        fmt.underlineStyle != RtfUnderlineStyle::NoUnderline || fmt.strikeOut ||
        fmt.capitalization != QFont::MixedCase || fmt.kerning || fmt.protected_ ||
        fmt.upOffset != 0 || fmt.dnOffset != 0 || fmt.langId != 0 ||
        fmt.highlightIndex != 0 || fmt.ulColorIndex != 0;
}

bool WritePlainTextOff(ostringstream& out, const RtfRunFormat& fmt) {
    if (IsFormatActive(fmt)) {
        out << "\\plain ";
        return true;
    }
    return false;
}

RtfUnderlineStyle EffectiveUnderlineStyle(const QTextCharFormat& fmt) {
    int raw = fmt.property(UserPropUlStyle).toInt();
    if (raw > static_cast<int>(RtfUnderlineStyle::SpellCheck))
        return static_cast<RtfUnderlineStyle>(raw);
    return RtfUlStyleFor(fmt.underlineStyle());
}

int FindColorIndex(const vector<QColor>& colorList, const QColor& color) {
    for (int i = 0; i < static_cast<int>(colorList.size()); ++i) {
        if (colorList[static_cast<size_t>(i)] == color) return i;
    }
    return -1;
}

string RtfEscape(const QString& text) {
    string result;
    result.reserve(static_cast<size_t>(text.size()) * 2);

    for (const QChar& ch : text) {
        ushort code = ch.unicode();
        if (code == '\\') {
            result += "\\\\";
        } else if (code == '{') {
            result += "\\{";
        } else if (code == '}') {
            result += "\\}";
        } else if (code == '\t') {
            result += "\\tab ";
        } else if (code > 127) {
            int val = static_cast<int>(code);
            result += QString("\\u%1%2").arg(val).arg('?').toStdString();
        } else if (code < 0x20 || code == 0x7F) {
            result += QString("\\'%1").arg(code, 2, 16, QChar('0')).toStdString();
        } else {
            result += static_cast<char>(code);
        }
    }
    return result;
}

string AlignmentToRtf(Qt::Alignment alignment) {
    if (alignment & Qt::AlignRight) return "\\qr";
    if (alignment & Qt::AlignHCenter) return "\\qc";
    if (alignment & Qt::AlignJustify) return "\\qj";
    return "";
}

void EmitColorEntry(std::ostream& out, const QColor& color) {
    out << "\\red" << color.red()
        << "\\green" << color.green()
        << "\\blue" << color.blue() << ";";
}

void EmitPictHeader(ostringstream& out, const QString& blipTag, qreal width, qreal height) {
    out << "{\\pict\\" << blipTag.toStdString() << " ";
    int picwgoal = static_cast<int>(width * kHalfPtToPoint);
    int pichgoal = static_cast<int>(height * kHalfPtToPoint);
    if (picwgoal > 0) out << "\\picwgoal" << picwgoal;
    if (pichgoal > 0) out << "\\pichgoal" << pichgoal;
    out << ' ';
}

string EmitImageAsPict(const QTextDocument& doc, const QString& name,
                                      qreal width, qreal height) {
    // Extract counter from name (e.g., "rtfimage://1.png" -> "1")
    int counter = 0;
    int lastSlash = name.lastIndexOf('/');
    if (lastSlash >= 0) {
        QString mid = name.mid(lastSlash + 1);
        mid = mid.split('.').first();
        counter = mid.toInt();
    }

    // Look up stored format (jpg, png, bmp)
    QString fmtPropName = QString("rtfImageFormat://img%1").arg(counter);
    QVariant fmtVariant = doc.property(qPrintable(fmtPropName));
    QString fmt = "png";
    if (fmtVariant.canConvert<QString>()) {
        fmt = fmtVariant.toString();
    }

    // Map format string to blip tag
    QString blipTag;
    if (fmt == "jpg") blipTag = "jpegblip";
    else if (fmt == "bmp") blipTag = "dibitmap";
    else blipTag = "pngblip";

    // Path 1: Check if we have a stored hex string (byte-identical roundtrip)
    QString propName = QString("rtfPictHex://img%1").arg(counter);
    QVariant hexVariant = doc.property(qPrintable(propName));
    if (hexVariant.canConvert<QString>()) {
        QString hexStr = hexVariant.toString();
        ostringstream out;
        EmitPictHeader(out, blipTag, width, height);
        out << hexStr.toStdString();
        out << '}';
        return out.str();
    }

    // Path 2: Re-encode from binary data (e.g., pasted/dropped images)
    QImage image;
    QByteArray raw = doc.resource(QTextDocument::ImageResource, QUrl(name)).toByteArray();
    image.loadFromData(raw);
    if (image.isNull()) return "";

    QByteArray encodedData;
    QString encFormat = "PNG";
    if (fmt == "jpg") {
        encFormat = "JPEG";
    } else if (fmt == "bmp") {
        encFormat = "BMP";
    }
    QBuffer buffer(&encodedData);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, qPrintable(encFormat));

    ostringstream out;
    EmitPictHeader(out, blipTag, width, height);
    out << encodedData.toHex().data();
    out << "}";
    return out.str();
}

void EmitTwipsTag(ostringstream& out, double val, const char* tag) {
    if (val != 0) {
        int twips = PointsToTwips(val);
        out << "\\" << tag << twips;
    }
}

void EmitParaFormatting(ostringstream& out, const QTextBlockFormat& blockFmt) {
    out << AlignmentToRtf(blockFmt.alignment());
    EmitTwipsTag(out, blockFmt.leftMargin(), "li");
    EmitTwipsTag(out, blockFmt.indent(), "fi");
    EmitTwipsTag(out, blockFmt.rightMargin(), "ri");
    EmitTwipsTag(out, blockFmt.topMargin(), "sb");
    EmitTwipsTag(out, blockFmt.bottomMargin(), "sa");
    int lhType = blockFmt.lineHeightType();
    if (lhType == QTextBlockFormat::FixedHeight) {
        double lhVal = blockFmt.lineHeight();
        int lhTwips = PointsToTwips(lhVal);
        if (lhTwips > 0) {
            int slMult = blockFmt.property(UserPropSlMult).toInt();
            if (slMult <= 0) slMult = 1;
            out << "\\sl" << lhTwips;
            out << "\\slmult" << slMult;
        }
    }
    const QList<QTextOption::Tab> tabs = blockFmt.tabPositions();
    for (const QTextOption::Tab& tab : tabs) {
        const int twips = PointsToTwips(tab.position);
        switch (tab.type) {
        case QTextOption::LeftTab:
            out << "\\tx" << twips;
            break;
        case QTextOption::RightTab:
            out << "\\tqr\\tx" << twips;
            break;
        case QTextOption::CenterTab:
            out << "\\tqc\\tx" << twips;
            break;
        case QTextOption::DelimiterTab:
        default:
            out << "\\tx" << twips;
            break;
        }
    }
}

bool NeedsParaReset(const QTextBlockFormat& last, const QTextBlockFormat& blockFmt) {
    return blockFmt.alignment() != last.alignment() ||
        blockFmt.leftMargin() != last.leftMargin() ||
        blockFmt.rightMargin() != last.rightMargin() ||
        blockFmt.topMargin() != last.topMargin() ||
        blockFmt.bottomMargin() != last.bottomMargin() ||
        blockFmt.indent() != last.indent() ||
        blockFmt.lineHeightType() != last.lineHeightType() ||
        blockFmt.lineHeight() != last.lineHeight();
}

void EmitParaFormattingIfNeeded(ostringstream& out, const QTextBlockFormat& blockFmt,
    QTextBlockFormat& lastParaFmt, bool& lastParaFmtSet) {
    bool hasParaFormatting = blockFmt.alignment() != Qt::AlignLeft ||
        blockFmt.leftMargin() != 0 || blockFmt.indent() != 0 ||
        blockFmt.rightMargin() != 0 || blockFmt.topMargin() != 0 ||
        blockFmt.bottomMargin() != 0 ||
        blockFmt.lineHeightType() == QTextBlockFormat::FixedHeight ||
        !blockFmt.tabPositions().isEmpty();
    bool reset = lastParaFmtSet && NeedsParaReset(lastParaFmt, blockFmt);
    if (hasParaFormatting || reset) {
        out << "\\pard ";
        if (hasParaFormatting) EmitParaFormatting(out, blockFmt);
    }
    lastParaFmt = blockFmt;
    lastParaFmtSet = true;
}

struct CellBorderInfo {
    double width = 0;
    QTextFrameFormat::BorderStyle style = QTextFrameFormat::BorderStyle_None;
    int colorIdx = 0;
    bool operator==(const CellBorderInfo&) const = default;
};

void CollectColor(const QColor& col, vector<QColor>& list) {
    if (col.isValid() && col.alpha() == 255 && FindColorIndex(list, col) < 0)
        list.push_back(col);
}

int LookupColorIndex(const QColor& col, const vector<QColor>& list) {
    if (!col.isValid() || col.alpha() != 255) return 0;
    return FindColorIndex(list, col) + 1;
}

void CollectBorderColor(const QBrush& brush, vector<QColor>& colorList) {
    if (brush.style() != Qt::NoBrush && brush.color().isValid()) {
        QColor col = brush.color();
        if (col.alpha() == 255 &&
            !(col.red() == 0 && col.green() == 0 && col.blue() == 0))
            CollectColor(col, colorList);
    }
}

CellBorderInfo ReadCellBorder(const QTextTableCellFormat& cf, const vector<QColor>& colorList, TableSide side) {
    CellBorderInfo bi{};
    bi.width = (cf.*(kBorderWidthGetters.at(side)))();
    bi.style = (cf.*(kBorderStyleGetters.at(side)))();
    const QBrush& brush = (cf.*(kBorderBrushGetters.at(side)))();
    if (brush.style() != Qt::NoBrush)
        bi.colorIdx = FindColorIndex(colorList, brush.color()) + 1;
    return bi;
}

void EmitBorderSpec(ostringstream& out, double width, QTextFrameFormat::BorderStyle style, int colorIdx) {
    int halfPts = PointsToHalfPoints(width);
    switch (style) {
        case QTextFrameFormat::BorderStyle_Solid:  out << "\\brdrs"; break;
        case QTextFrameFormat::BorderStyle_Dashed:  out << "\\brdrd"; break;
        case QTextFrameFormat::BorderStyle_None:
        case QTextFrameFormat::BorderStyle_Dotted:
        case QTextFrameFormat::BorderStyle_Double:
        case QTextFrameFormat::BorderStyle_DotDash:
        case QTextFrameFormat::BorderStyle_DotDotDash:
        case QTextFrameFormat::BorderStyle_Groove:
        case QTextFrameFormat::BorderStyle_Ridge:
        case QTextFrameFormat::BorderStyle_Inset:
        case QTextFrameFormat::BorderStyle_Outset:
        default: return;
    }
    out << "\\brdrw" << halfPts;
    if (colorIdx > 0) out << "\\brdrcf" << colorIdx;
}

void EmitBorderSide(ostringstream& out, const char* sideTag, double width, QTextFrameFormat::BorderStyle style, int colorIdx) {
    if (width <= 0.0) return;
    out << sideTag;
    EmitBorderSpec(out, width, style, colorIdx);
}

struct AnchorRange {
    size_t fragIdxStart;
    size_t fragIdxEnd; // inclusive
    string url;
};

// Pre-scan a block's fragments to find consecutive anchor runs.
void CollectAnchorRanges(const QTextBlock& block, vector<AnchorRange>& ranges,
                         map<size_t, size_t>& fragToRange) {
    QTextBlock::iterator scanIt = block.begin();
    size_t scanFragIdx = 0;
    while (scanIt != block.end()) {
        QTextFragment frag = scanIt.fragment();
        if (frag.isValid() && frag.length() > 0 && frag.charFormat().isAnchor()) {
            QString href = frag.charFormat().anchorHref();
            if (!href.isEmpty()) {
                bool canExtend = !ranges.empty() &&
                    ranges.back().url == href.toStdString() &&
                    ranges.back().fragIdxEnd + 1 == scanFragIdx;
                if (canExtend) {
                    ranges.back().fragIdxEnd = scanFragIdx;
                } else {
                    ranges.push_back({scanFragIdx, scanFragIdx, href.toStdString()});
                }
            }
        }
        scanFragIdx++;
        scanIt++;
    }
    for (size_t r = 0; r < ranges.size(); ++r) {
        for (size_t i = ranges[r].fragIdxStart; i <= ranges[r].fragIdxEnd; ++i) {
            fragToRange[i] = r;
        }
    }
}

struct BlockExportContext {
    ostringstream& out;
    const QTextDocument& document;
    const QFont& defaultFont;
    const map<string, int>& fontMap;
    const vector<QColor>& colorList;
    const vector<QColor>& bgColorList;
    const map<const QTextList*, int>& listMap;
    int defaultFontIdx;
    int defaultTabStopTwips;
    RtfRunFormat carriedOverFormat{};
    QTextBlockFormat lastParaFmt{};
    bool lastParaFmtSet = false;
    int deffDeftabGroupDepth = 0;
    bool firstBlock = true;

    void ExportBlock(const QTextBlock& block, bool isTableCell, bool justAfterTable = false);

    void EmitTextRuns(const QTextBlock& block, const vector<AnchorRange>& anchorRanges,
                      const map<size_t, size_t>& fragToAnchorRange, bool inListGroup,
                      const RtfRunFormat& initialLastEmitted);

    // Convert a QTextCharFormat to the RtfRunFormat this export emits,
    // resolving font/color indices against this document's tables.
    RtfRunFormat CharFormatToRtfRunFormat(const QTextCharFormat& charFmt) const;

    // Emit the tags that transition lastEmitted to cur (turn-offs then
    // turn-ons) and update lastEmitted to cur.
    void EmitFormatDelta(const RtfRunFormat& cur, RtfRunFormat& lastEmitted, bool firstRun);

    void CloseBlockGroups(bool plain, bool inListGroup) {
        if (plain) out << "\\plain";
        out << "\\par" << string(static_cast<size_t>(deffDeftabGroupDepth), '}');
        deffDeftabGroupDepth = 0;
        if (inListGroup) out << '}';
        out << "\n";
    }
};

void BlockExportContext::ExportBlock(const QTextBlock& block, bool isTableCell, bool justAfterTable) {
    bool hasPntext = !block.blockFormat().property(UserPropBlockPntextRtf).toString().isEmpty();
    if (block.text().isEmpty() && !hasPntext) {
        if (firstBlock || justAfterTable) {
            firstBlock = false;
            return;
        }
        firstBlock = false;
        QTextBlockFormat blockFmt = block.blockFormat();
        EmitParaFormattingIfNeeded(out, blockFmt, lastParaFmt, lastParaFmtSet);
        out << "\\par\n";
        return;
    }
    firstBlock = false;

    QTextBlockFormat blockFmt = block.blockFormat();
    bool inListGroup = false;
    if (!isTableCell && block.textList()) {
        const QTextList* list = block.textList();
        auto listIt = listMap.find(list);
        if (listIt != listMap.end()) {
            out << "{\\listid" << listIt->second << "\\listlevel0";
            inListGroup = true;
        }
    }

    EmitParaFormattingIfNeeded(out, blockFmt, lastParaFmt, lastParaFmtSet);

    // The character format state entering the block: the font is carried over
    // from the previous block, everything else is default (the prior block
    // ended with \plain or at default). This is the baseline for the pntext
    // opening format and the body's starting lastEmitted.
    RtfRunFormat initialLastEmitted;
    initialLastEmitted.colorIndex = 0;
    initialLastEmitted.bgColorIndex = 0;
    initialLastEmitted.fontIndex = carriedOverFormat.fontIndex;

    // Emit \pntext group if the block has pntext content stored
    QString pntext = blockFmt.property(UserPropBlockPntextRtf).toString();
    if (!pntext.isEmpty()) {
        QString pntextFam = blockFmt.property(UserPropBlockPntextFontFamily).toString();
        string pntextRtf = pntext.toLatin1().toStdString();
        if (!pntextFam.isEmpty() && !fontMap.empty()) {
            string famStr = pntextFam.toStdString();
            auto it = fontMap.find(famStr);
            if (it != fontMap.end()) {
                string newRef = "\\f" + to_string(it->second);
                size_t pos = 0;
                while ((pos = pntextRtf.find("\\f", pos)) != string::npos) {
                    size_t endNum = pos + 2;
                    while (endNum < pntextRtf.size() && isdigit(static_cast<unsigned char>(pntextRtf[endNum])))
                        endNum++;
                    if (endNum > pos + 2) {
                        pntextRtf.replace(pos, endNum - pos, newRef);
                        pos = pos + newRef.size();
                    } else {
                        pos = endNum;
                    }
                }
            }
        }
        // Re-emit the marker's opening (carried-over) format before the group
        // so its effective format is preserved; the group's inline changes stay
        // in the raw fragment. initialLastEmitted becomes the opening state,
        // which the body inherits.
        QVariant cfVar = blockFmt.property(UserPropBlockPntextCharFormat);
        if (cfVar.isValid() && cfVar.canConvert<QTextCharFormat>()) {
            RtfRunFormat pntextFmt = CharFormatToRtfRunFormat(cfVar.value<QTextCharFormat>());
            EmitFormatDelta(pntextFmt, initialLastEmitted, /*firstRun=*/true);
        }
        // The captured fragment excludes the delimiter after \pntext; restore
        // it when the fragment starts with a literal, so \pntext stays a
        // control word and is not read as e.g. \pntextm.
        out << "{\\pntext";
        if (!pntextRtf.empty() && isalnum(static_cast<unsigned char>(pntextRtf.front())))
            out << ' ';
        out << pntextRtf << "}";
    }

    {
        // Absent property (blocks not created by import, e.g. image blocks) means no override
        QVariant deffVar = blockFmt.property(UserPropParaDefaultFontIndex);
        QVariant deftabVar = blockFmt.property(UserPropParaDefaultTabStopTwips);
        // In-scope value at block boundaries is always the document default
        // (the override group never spans blocks), so compare against it
        bool deffChanged = deffVar.isValid() && (deffVar.toInt() != defaultFontIdx);
        bool deftabChanged = deftabVar.isValid() && (deftabVar.toInt() != defaultTabStopTwips);
        if (deffChanged || deftabChanged) {
            out << "{";
            deffDeftabGroupDepth++;
            if (deffChanged) {
                out << "\\deff" << deffVar.toInt();
            }
            if (deftabChanged) {
                out << "\\deftab" << deftabVar.toInt();
            }
        }
    }

    out << "\n";

    bool hasImage = false;
    for (QTextBlock::iterator itImg = block.begin(); itImg != block.end(); ++itImg) {
        QTextFragment frag = itImg.fragment();
        if (frag.isValid() && frag.charFormat().isImageFormat()) {
            hasImage = true;
            break;
        }
    }

    if (hasImage) {
        QTextBlock::iterator itImg = block.begin();
        while (itImg != block.end()) {
            QTextFragment frag = itImg.fragment();
            if (frag.isValid() && frag.charFormat().isImageFormat()) {
                QTextImageFormat imgFmt = frag.charFormat().toImageFormat();
                QString name = imgFmt.name();
                qreal w = imgFmt.width();
                qreal h = imgFmt.height();
                if (w > 0 && h > 0) {
                    string pict = EmitImageAsPict(document, name, w, h);
                    if (!pict.empty()) {
                        out << pict << "\n";
                    }
                }
            }
            itImg++;
        }
        CloseBlockGroups(true, inListGroup);
        carriedOverFormat.fontIndex = defaultFontIdx;
    } else {
        vector<AnchorRange> anchorRanges;
        map<size_t, size_t> fragToAnchorRange;
        CollectAnchorRanges(block, anchorRanges, fragToAnchorRange);

        EmitTextRuns(block, anchorRanges, fragToAnchorRange, inListGroup, initialLastEmitted);
    }
}

RtfRunFormat BlockExportContext::CharFormatToRtfRunFormat(const QTextCharFormat& charFmt) const {
    RtfRunFormat cur;
    qreal ptSize = charFmt.fontPointSize();
    if (ptSize <= 0) ptSize = defaultFont.pointSizeF();
    cur.fontSize = static_cast<int>(ptSize * kHalfPtToPoint);

    QString fam;
    QStringList fFams = charFmt.fontFamilies().toStringList();
    fam = fFams.isEmpty() ? QString() : fFams.first();
    if (fam.isEmpty()) fam = defaultFont.family();
    auto fIt = fontMap.find(fam.toStdString());
    cur.fontIndex = (fIt != fontMap.end()) ? fIt->second : defaultFontIdx;

    cur.colorIndex = LookupColorIndex(charFmt.foreground().color(), colorList);
    if (charFmt.background().style() != Qt::NoBrush)
        cur.bgColorIndex = LookupColorIndex(charFmt.background().color(), bgColorList);
    else
        cur.bgColorIndex = 0;

    cur.bold = charFmt.fontWeight() >= QFont::Bold;
    cur.italic = charFmt.fontItalic();
    cur.strikeOut = charFmt.fontStrikeOut();
    cur.superscript = charFmt.verticalAlignment() == QTextCharFormat::AlignSuperScript;
    cur.subscript = charFmt.verticalAlignment() == QTextCharFormat::AlignSubScript;
    cur.underlineStyle = EffectiveUnderlineStyle(charFmt);
    cur.capitalization = charFmt.fontCapitalization();
    cur.kerning = charFmt.fontKerning();
    cur.protected_ = charFmt.property(UserPropProtect).toBool();
    cur.upOffset = charFmt.property(UserPropUpOffset).toInt();
    cur.dnOffset = charFmt.property(UserPropDnOffset).toInt();
    cur.langId = charFmt.property(UserPropLangId).toInt();
    cur.highlightIndex = charFmt.property(UserPropHighlightIndex).toInt();
    QColor ulCol = ParseRgbString(charFmt.property(UserPropUlColorIndex).toString());
    if (ulCol.isValid())
        cur.ulColorIndex = LookupColorIndex(ulCol, colorList);
    qreal spacing = charFmt.fontLetterSpacing();
    if (spacing > 0) {
        cur.expnd = lround(spacing * kExpndToEm / ptSize);
    }
    return cur;
}

void BlockExportContext::EmitFormatDelta(const RtfRunFormat& cur, RtfRunFormat& lastEmitted, bool firstRun) {
    // Turn off attributes that are off in cur but on in lastEmitted. For a
    // first run lastEmitted is the state carried in (the block baseline, or a
    // pntext opening format), so this also clears attributes a pntext marker
    // set that the body does not inherit.
    WriteConditionalFormatOff(out, cur, lastEmitted, true);

    if (firstRun || cur.fontSize != lastEmitted.fontSize)
        out << "\\fs" << cur.fontSize << ' ';
    if (cur.fontIndex != lastEmitted.fontIndex)
        out << "\\f" << cur.fontIndex << ' ';
    if (cur.colorIndex != lastEmitted.colorIndex)
        out << "\\cf" << cur.colorIndex << ' ';
    if (cur.bgColorIndex != lastEmitted.bgColorIndex)
        out << "\\cb" << cur.bgColorIndex << ' ';
    if (cur.bold && !lastEmitted.bold) out << "\\b ";
    if (cur.italic && !lastEmitted.italic) out << "\\i ";
    if (cur.strikeOut && !lastEmitted.strikeOut) out << "\\strike ";
    if (cur.underlineStyle != RtfUnderlineStyle::NoUnderline && cur.underlineStyle != lastEmitted.underlineStyle)
        out << UnderlineStyleTag(cur.underlineStyle) << ' ';
    if (cur.superscript && !lastEmitted.superscript) out << "\\super ";
    if (cur.subscript && !lastEmitted.subscript) out << "\\sub ";
    if (cur.capitalization != QFont::MixedCase && cur.capitalization != lastEmitted.capitalization) {
        if (cur.capitalization == QFont::AllUppercase) out << "\\caps ";
        if (cur.capitalization == QFont::SmallCaps) out << "\\scaps ";
    }
    if (cur.kerning && !lastEmitted.kerning) out << "\\kerning ";
    if (cur.expnd != lastEmitted.expnd) out << "\\expnd" << cur.expnd << ' ';
    if (cur.protected_ && !lastEmitted.protected_) out << "\\protect ";
    if (cur.upOffset != lastEmitted.upOffset) out << "\\up" << cur.upOffset << ' ';
    if (cur.dnOffset != lastEmitted.dnOffset) out << "\\dn" << cur.dnOffset << ' ';
    if (cur.langId != lastEmitted.langId) out << "\\lang" << cur.langId << ' ';
    if (cur.highlightIndex != lastEmitted.highlightIndex) out << "\\highlight" << cur.highlightIndex << ' ';
    if (cur.ulColorIndex != lastEmitted.ulColorIndex) out << "\\ulc" << cur.ulColorIndex << ' ';

    lastEmitted = cur;
}

void BlockExportContext::EmitTextRuns(const QTextBlock& block,
                                      const vector<AnchorRange>& anchorRanges,
                                      const map<size_t, size_t>& fragToAnchorRange,
                                      bool inListGroup,
                                      const RtfRunFormat& initialLastEmitted) {
    RtfRunFormat prev;
    RtfRunFormat lastEmitted = initialLastEmitted;
    bool firstRun = true;

    // Anchor tracking
    size_t currentAnchorRange = SIZE_MAX;
    bool inAnchor = false;

    QTextBlock::iterator it = block.begin();
    size_t fragIdx = 0;
    while (it != block.end()) {
        QTextFragment frag = it.fragment();
        if (frag.isValid() && frag.length() > 0) {
            auto anchorIt = fragToAnchorRange.find(fragIdx);
            size_t anchorRange =
                (anchorIt != fragToAnchorRange.end()) ? anchorIt->second : SIZE_MAX;

            // Emit field opening if entering an anchor range
            if (anchorRange != SIZE_MAX && !inAnchor &&
                anchorRanges[anchorRange].fragIdxStart == fragIdx) {
                out << "{\\field{\\*\\fldinst HYPERLINK \""
                    << anchorRanges[anchorRange].url << "\"}{\\*\\fldrslt";
                inAnchor = true;
                currentAnchorRange = anchorRange;
            }
        }
        if (!frag.isValid() || frag.length() == 0) { fragIdx++; it++; continue; }

        QTextCharFormat charFmt = frag.charFormat();

        RtfRunFormat cur = CharFormatToRtfRunFormat(charFmt);

        if (firstRun || cur != prev) {
            EmitFormatDelta(cur, lastEmitted, firstRun);
        }

        out << RtfEscape(frag.text());
        prev = cur;
        firstRun = false;

        if (inAnchor && currentAnchorRange != SIZE_MAX &&
            fragIdx == anchorRanges[currentAnchorRange].fragIdxEnd) {
            out << "}}";
            inAnchor = false;
            currentAnchorRange = SIZE_MAX;
        }

        fragIdx++;
        it++;
    }

    // Settle the character-format state entering the next block: turn off any
    // active format and record the carried font. With no emitted runs,
    // lastEmitted is the block's starting state — for a pntext block that
    // includes the re-emitted marker opening format, which is still in effect.
    bool plainEmitted = WritePlainTextOff(out, lastEmitted);
    if (plainEmitted) {
        carriedOverFormat.fontIndex = defaultFontIdx;
    } else {
        carriedOverFormat.fontIndex = lastEmitted.fontIndex;
    }
    CloseBlockGroups(false, inListGroup);
}

// Collect colors used by table cells (shading + border brushes) so they are
// assigned \colortbl indices before the color table is emitted
void CollectTableCellColors(QTextFrame* frame, vector<QColor>& colorList) {
    for (QTextFrame::iterator it = frame->begin(); it != frame->end(); ++it) {
        QTextTable* table = qobject_cast<QTextTable*>(it.currentFrame());
        if (!table) continue;
        for (int r = 0; r < table->rows(); ++r) {
            for (int c = 0; c < table->columns(); ++c) {
                QTextTableCell cell = table->cellAt(r, c);
                if (!cell.isValid()) continue;
                QColor shading = ParseRgbString(cell.format().property(UserPropCellShading).toString());
                if (shading.isValid()) CollectColor(shading, colorList);
                QTextTableCellFormat cf(cell.format().toTableCellFormat());
                for (TableSide side : kTableSides) {
                    CollectBorderColor((cf.*(kBorderBrushGetters.at(side)))(), colorList);
                }
            }
        }
    }
}

// Resources collected from a pre-scan of the document, shared by the
// header (fonttbl/colortbl/listtable) and content emission.
struct DocumentResources {
    map<string, int> fontMap;
    vector<QColor> colorList;
    vector<QColor> bgColorList;
    map<const QTextList*, int> listMap;
    map<const QTextList*, RtfListStyle> listStyleMap;
    int defaultFontIdx = 0;
};

// Pre-scan the document to collect the fonts, colors, and lists it uses.
void CollectDocumentResources(const QTextDocument& document, const QFont& defaultFont,
                              DocumentResources& res) {
    int listIdCounter = 1;
    int idx = 0;
    string defFamily = defaultFont.family().toStdString();
    res.fontMap[defFamily] = idx;
    res.defaultFontIdx = idx;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        // Collect lists
        if (block.textList()) {
            const QTextList* list = block.textList();
            if (res.listMap.find(list) == res.listMap.end()) {
                res.listMap[list] = listIdCounter++;
                res.listStyleMap[list] = RtfListStyleFor(list->format().style());
            }
        }

        QTextBlock::iterator it = block.begin();
        while (it != block.end()) {
            QTextFragment frag = it.fragment();
            if (!frag.isValid()) { it++; continue; }
            QStringList fFams = frag.charFormat().fontFamilies().toStringList();
            QString fam = fFams.isEmpty() ? QString() : fFams.first();
            if (!fam.isEmpty() && res.fontMap.find(fam.toStdString()) == res.fontMap.end()) {
                res.fontMap[fam.toStdString()] = ++idx;
            }
            QColor fg = frag.charFormat().foreground().color();
            if (!(fg.red() == 0 && fg.green() == 0 && fg.blue() == 0))
                CollectColor(fg, res.colorList);
            QBrush bgBrush = frag.charFormat().background();
            if (bgBrush.style() != Qt::NoBrush)
                CollectColor(bgBrush.color(), res.bgColorList);
            QColor ulCol = ParseRgbString(frag.charFormat().property(UserPropUlColorIndex).toString());
            if (ulCol.isValid())
                CollectColor(ulCol, res.colorList);
            it++;
        }

        // Collect fonts/colors from pntext content (not in document fragments):
        // the marker's own font, plus the opening format's font and colors.
        QString pntextFam = block.blockFormat().property(UserPropBlockPntextFontFamily).toString();
        if (!pntextFam.isEmpty() && res.fontMap.find(pntextFam.toStdString()) == res.fontMap.end()) {
            res.fontMap[pntextFam.toStdString()] = ++idx;
        }
        QVariant pntextCfVar = block.blockFormat().property(UserPropBlockPntextCharFormat);
        if (pntextCfVar.isValid() && pntextCfVar.canConvert<QTextCharFormat>()) {
            QTextCharFormat pntextCf = pntextCfVar.value<QTextCharFormat>();
            QStringList cfFams = pntextCf.fontFamilies().toStringList();
            if (!cfFams.isEmpty() &&
                res.fontMap.find(cfFams.first().toStdString()) == res.fontMap.end()) {
                res.fontMap[cfFams.first().toStdString()] = ++idx;
            }
            QColor fg = pntextCf.foreground().color();
            if (!(fg.red() == 0 && fg.green() == 0 && fg.blue() == 0))
                CollectColor(fg, res.colorList);
            QBrush bgBrush = pntextCf.background();
            if (bgBrush.style() != Qt::NoBrush)
                CollectColor(bgBrush.color(), res.bgColorList);
            QColor ulCol = ParseRgbString(pntextCf.property(UserPropUlColorIndex).toString());
            if (ulCol.isValid())
                CollectColor(ulCol, res.colorList);
        }
    }
}

void ExportTable(ostringstream& out, QTextTable* table, const vector<QColor>& colorList,
                 BlockExportContext& exportCtx) {
    QTextTableFormat tableFmt = table->format();
    QVector<QTextLength> constraints = tableFmt.columnWidthConstraints();
    int colCount = table->columns();
    int rowCount = table->rows();

    // Compute cumulative \cellx positions
    vector<int> cellxPositions;
    int cumulative = 0;
    for (int c = 0; c < colCount; ++c) {
        double width = constraints[c].value(QTextLength::FixedLength);
        int widthTwips = PointsToTwips(width);
        cumulative += widthTwips;
        cellxPositions.push_back(cumulative);
    }

    for (int r = 0; r < rowCount; ++r) {
        out << "{\\trowd ";
        for (int pos : cellxPositions) {
            out << "\\cellx" << pos;
        }

        // Table alignment (only on first row)
        if (r == 0) {
            Qt::Alignment tAlign = tableFmt.alignment();
            if (tAlign & Qt::AlignHCenter) out << "\\trqc";
            else if (tAlign & Qt::AlignRight) out << "\\trqr";
            else out << "\\trql";
        }

        out << "\n";

        // Pre-read all cell border info for this row to detect uniform sides
        vector<array<CellBorderInfo, 4>> rowCellBorders(
            static_cast<size_t>(colCount));

        for (int c = 0; c < colCount; ++c) {
            QTextTableCell cell = table->cellAt(r, c);
            if (cell.isValid()) {
                QTextTableCellFormat cf(cell.format().toTableCellFormat());
                for (TableSide side : kTableSides) {
                    rowCellBorders[static_cast<size_t>(c)][side] =
                        ReadCellBorder(cf, colorList, side);
                }
            }
        }

        // Determine which sides have uniform borders across all cells
        bool uniformSide[4] = {true, true, true, true};
        CellBorderInfo uniformBorder[4]{};
        for (TableSide side : kTableSides) {
            uniformBorder[side] = rowCellBorders[0][side];
            for (int c = 1; c < colCount; ++c) {
                if (rowCellBorders[static_cast<size_t>(c)][side] !=
                    uniformBorder[side]) {
                    uniformSide[side] = false;
                    break;
                }
            }
            // Not uniform if no border (we don't emit \trbrdrl\brdrn)
            if (uniformBorder[side].width <= 0.0) uniformSide[side] = false;
        }

        // Emit row-level borders for uniform sides
        for (TableSide side : kTableSides) {
            if (uniformSide[side]) EmitBorderSide(out, kRowBorderSideTags.at(side), uniformBorder[side].width, uniformBorder[side].style, uniformBorder[side].colorIdx);
        }

        for (int c = 0; c < colCount; ++c) {
            QTextTableCell cell = table->cellAt(r, c);
            if (!cell.isValid()) {
                out << "\\intbl \\cell";
                continue;
            }

            QTextTableCellFormat cf(cell.format().toTableCellFormat());

            // Emit cell shading (stored as property — Qt has no cell background API)
            QColor shading = ParseRgbString(cell.format().property(UserPropCellShading).toString());
            int shadingIdx = LookupColorIndex(shading, colorList);
            if (shadingIdx > 0) out << "\\clshdn" << shadingIdx << ' ';

            // Emit cell padding
            for (TableSide side : kTableSides) {
                EmitTwipsTag(out, (cf.*(kPaddingGetters.at(side)))(), kCellPaddingTags.at(side));
            }

            // Emit cell borders (skip sides that are emitted as row borders)
            for (TableSide side : kTableSides) {
                if (uniformSide[side]) continue;
                CellBorderInfo& bi = rowCellBorders[static_cast<size_t>(c)][side];
                EmitBorderSide(out, kCellBorderSideTags.at(side), bi.width, bi.style, bi.colorIdx);
            }

            // Iterate over blocks within the cell
            QTextBlock cellBlock = cell.firstCursorPosition().block();
            int cellEndPos = cell.lastPosition();
            bool first = true;
            while (cellBlock.isValid() && cellBlock.position() < cellEndPos) {
                if (!cellBlock.text().isEmpty()) {
                    if (first) {
                        out << "\\intbl";
                        first = false;
                    }
                    exportCtx.ExportBlock(cellBlock, true);
                }
                cellBlock = cellBlock.next();
            }
            if (first) out << "\\intbl";
            out << "\\cell";
        }
        out << "\\row}";
    }
}

} // namespace

string ExportRtf(const QTextDocument& document) {
    ostringstream out;

    QFont defaultFont = document.defaultFont();

    // Read default tab stop twips (stored during import)
    int defaultTabStopTwips = document.property(UserPropMetaDefaultTabStopTwips).toInt();
    if (defaultTabStopTwips <= 0) defaultTabStopTwips = kDefaultTabStopTwips;

    DocumentResources res;
    CollectDocumentResources(document, defaultFont, res);
    CollectTableCellColors(document.rootFrame(), res.colorList);

    out << "{\\rtf1\\ansi\\deff" << res.defaultFontIdx;
    if (defaultTabStopTwips != kDefaultTabStopTwips)
        out << "\\deftab" << defaultTabStopTwips;

    if (!res.colorList.empty() || !res.bgColorList.empty()) {
        out << "{\\colortbl ;";
        for (const QColor& color : res.colorList) EmitColorEntry(out, color);
        for (const QColor& color : res.bgColorList) EmitColorEntry(out, color);
        out << "}";
    }

    if (!res.listMap.empty()) {
        out << "{\\listtable";
        for (const auto& [list, id] : res.listMap) {
            out << "\\list\\listid" << id
                << "\\listsimple1\\listlevel{\\levelnfc"
                << static_cast<int>(ListStyleToLevelNfc(res.listStyleMap[list])) << "}";
        }
        out << "}";
    }

    // Build fonttbl into a separate buffer; emit only if non-default fonts exist
    ostringstream fonttblOut;
    fonttblOut << "{\\fonttbl";
    map<string, string> typeHints = {
        {"arial", "\\fswiss"},
        {"times new roman", "\\froman"},
        {"courier new", "\\fmodern"},
    };
    vector<string> fontByIndex(res.fontMap.size());
    for (const auto& [family, fontIdx] : res.fontMap) {
        fontByIndex[static_cast<size_t>(fontIdx)] = family;
    }
    for (size_t i = 0; i < fontByIndex.size(); ++i) {
        const string& family = fontByIndex[i];
        fonttblOut << "{\\f" << i;
        string lower = family;
        transform(lower.begin(), lower.end(), lower.begin(),
                        [](unsigned char c) { return tolower(c); });
        auto it = typeHints.find(lower);
        if (it != typeHints.end()) {
            fonttblOut << it->second;
        } else {
            fonttblOut << "\\fnil";
        }
        fonttblOut << "\\fcharset" << (lower == "symbol" ? 2 : 0) << " " << family << ";}";
    }
    fonttblOut << "}";

    // Emit fonttbl only if it contains fonts other than Qt's default
    string defaultFamily = QFont().family().toStdString();
    bool hasNonDefaultFont = false;
    for (const auto& [family, _] : res.fontMap) {
        if (family != defaultFamily) {
            hasNonDefaultFont = true;
            break;
        }
    }
    if (hasNonDefaultFont) {
        out << fonttblOut.str();
    }

    // Emit metadata (only if present in imported document)
    QVariant langIdVar = document.property(UserPropMetaDefaultLangId);
    if (langIdVar.isValid()) {
        out << "\\deflang" << langIdVar.toInt();
    }
    QVariant viewKindVar = document.property(UserPropMetaViewKind);
    if (viewKindVar.isValid()) {
        out << "\\viewkind" << viewKindVar.toInt();
    }
    QVariant ucVar = document.property(UserPropMetaUcByteCount);
    if (ucVar.isValid()) {
        int ucVal = ucVar.toInt();
        out << "\\uc" << ucVal;
    }

    // Content export — iterate root frame to handle tables and paragraphs
    // Carry over persistent RTF format state (font, color, bgColor) across blocks.
    // RTF formatting is stream-global — \par does not reset it.
    // GCC's IPA produces false-positive -Wmaybe-uninitialized for the nested
    // string member in carriedOverFormat — suppress around this declaration.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
    BlockExportContext exportCtx{
        out, document, defaultFont, res.fontMap, res.colorList, res.bgColorList, res.listMap,
        res.defaultFontIdx, defaultTabStopTwips, {}, QTextBlockFormat{}, false, 0, true
    };
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

    QTextFrame* rootFrame = document.rootFrame();
    bool justFinishedTable = false;
    for (QTextFrame::iterator frameIt = rootFrame->begin(); frameIt != rootFrame->end(); ++frameIt) {
        QTextFrame* currentFrame = frameIt.currentFrame();
        QTextTable* table = qobject_cast<QTextTable*>(currentFrame);
        if (table) {
            ExportTable(out, table, res.colorList, exportCtx);
            justFinishedTable = true;
        } else {
            QTextBlock block = frameIt.currentBlock();
            if (block.isValid()) {
                exportCtx.ExportBlock(block, false, justFinishedTable);
            }
            justFinishedTable = false;
        }
    }

    out << "}";
    return out.str();
}

string ExportHtml(const QTextDocument& document) {
    QString html = document.toHtml();
    return html.toStdString();
}

} // namespace Rte
