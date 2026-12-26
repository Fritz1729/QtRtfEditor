#include "RtfExportContext.h"

#include <stdexcept>

using namespace std;

namespace Rte {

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
        case RtfUnderlineStyle::Word:           return "\\ulw";
        case RtfUnderlineStyle::COUNT:
        default: throw std::runtime_error("unknown RtfUnderlineStyle");
    }
}

void WriteConditionalFormatOff(ostringstream& out, const RtfRunFormat& cur, const RtfRunFormat& lastEmitted, bool trailingSpace) {
    const char* space = trailingSpace ? " " : "";
    for (const RunFormatBoolField& field : kRunFormatBoolFields) {
        if (!(cur.*field.member) && lastEmitted.*field.member)
            out << field.offTag << space;
    }
    for (const RunFormatIntField& field : kRunFormatIntFields) {
        if (field.member && field.offTag && cur.*field.member == 0 && lastEmitted.*field.member != 0)
            out << field.offTag << space;
    }
    if (cur.underlineStyle == RtfUnderlineStyle::NoUnderline && lastEmitted.underlineStyle != RtfUnderlineStyle::NoUnderline)
        out << "\\ul0" << space;
    if (cur.capitalization == QFont::MixedCase && lastEmitted.capitalization == QFont::AllUppercase)
        out << "\\caps0" << space;
    if (cur.capitalization == QFont::MixedCase && lastEmitted.capitalization == QFont::SmallCaps)
        out << "\\scaps0" << space;
}

bool IsFormatActive(const RtfRunFormat& fmt) {
    return fmt.layoutDirection == Qt::RightToLeft || fmt.bold || fmt.italic || fmt.superscript || fmt.subscript ||
        fmt.colorIndex > 0 || fmt.bgColorIndex > 0 ||
        fmt.underlineStyle != RtfUnderlineStyle::NoUnderline || fmt.strikeOut ||
        fmt.capitalization != QFont::MixedCase || fmt.kerning || fmt.protected_ ||
        fmt.upOffset != 0 || fmt.dnOffset != 0 || fmt.langId != 0 ||
        fmt.highlightIndex != 0 || fmt.ulColorIndex != 0 || fmt.expnd != 0;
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

    for (size_t i = 0; i < static_cast<size_t>(text.size()); ++i) {
        ushort code = text.at(static_cast<int>(i)).unicode();
        if (code >= 0xD800 && code <= 0xDBFF) {
            if (i + 1 < static_cast<size_t>(text.size())) {
                const ushort low = text.at(static_cast<int>(i + 1)).unicode();
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    const int cp = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    result += "\\u" + std::to_string(cp) + "?";
                    ++i;
                    continue;
                }
            }
            throw std::runtime_error("unpaired high surrogate in text");
        }
        if (code >= 0xDC00 && code <= 0xDFFF)
            throw std::runtime_error("unpaired low surrogate in text");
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

void EmitTwipsTag(ostringstream& out, double val, const char* tag) {
    if (val != 0) {
        int twips = PointsToTwips(val);
        out << "\\" << tag << twips;
    }
}

void EmitParaFormatting(ostringstream& out, const QTextBlockFormat& blockFmt,
                        const vector<QColor>& colorList) {
    out << AlignmentToRtf(blockFmt.alignment());
    if (blockFmt.layoutDirection() == Qt::RightToLeft) out << "\\rtlpar ";
    const int paginationFlags = blockFmt.property(UserPropParaPaginationFlags).toInt();
    if (paginationFlags & ParaPaginationKeep) out << "\\keep ";
    if (paginationFlags & ParaPaginationKeepNext) out << "\\keepn ";
    if (paginationFlags & ParaPaginationNoWidCtlPar) out << "\\nowidctlpar ";
    if (paginationFlags & ParaPaginationNoLine) out << "\\noline ";
    if (blockFmt.property(UserPropParaBorderBetween).toBool())
        out << "\\brdrbtw ";
    if (blockFmt.hasProperty(UserPropParaBorders)) {
        const std::array<ParaBorderRgb, 4> borders =
            DecodeParaBorders(blockFmt.property(UserPropParaBorders).toString());
        for (size_t i = 0; i < borders.size(); ++i) {
            if (borders[i].style == BorderStyle::None) continue;
            out << kParaBorderSideTags[i] << ParaBorderStyleTag(borders[i].style);
            if (borders[i].width != 0) out << "\\brdrw" << borders[i].width;
            if (borders[i].spacing != 0) out << "\\brsp" << borders[i].spacing;
            const int colorIdx = LookupColorIndex(borders[i].color, colorList);
            if (colorIdx != 0) out << "\\brdrcf" << colorIdx;
            out << ' ';
        }
    }
    if (blockFmt.hasProperty(UserPropParaShading)) {
        int shading = -1;
        QColor fillColor, backColor;
        ParaShadingPattern pattern = ParaShadingPattern::None;
        DecodeParaShading(blockFmt.property(UserPropParaShading).toString(),
                          shading, fillColor, backColor, pattern);
        if (pattern != ParaShadingPattern::None) out << ShadingPatternTag(pattern) << ' ';
        if (shading != -1) out << "\\shading" << shading << ' ';
        const int fillIdx = LookupColorIndex(fillColor, colorList);
        if (fillIdx != 0) out << "\\cfpat" << fillIdx << ' ';
        const int backIdx = LookupColorIndex(backColor, colorList);
        if (backIdx != 0) out << "\\cbpat" << backIdx << ' ';
    }
    EmitTwipsTag(out, blockFmt.leftMargin(), "li");
    EmitTwipsTag(out, blockFmt.textIndent(), "fi");
    EmitTwipsTag(out, blockFmt.rightMargin(), "ri");
    EmitTwipsTag(out, blockFmt.topMargin(), "sb");
    EmitTwipsTag(out, blockFmt.bottomMargin(), "sa");
    int lhType = blockFmt.lineHeightType();
    if (lhType == QTextBlockFormat::FixedHeight) {
        const int slTwips = blockFmt.hasProperty(UserPropSlTwips)
            ? blockFmt.property(UserPropSlTwips).toInt()
            : PointsToTwips(blockFmt.lineHeight());
        if (slTwips != 0) {
            const int slMult = blockFmt.hasProperty(UserPropSlMult)
                ? blockFmt.property(UserPropSlMult).toInt() : 1;
            out << "\\sl" << slTwips;
            out << "\\slmult" << slMult;
        }
    }
    const QList<QTextOption::Tab> tabs = blockFmt.tabPositions();
    const std::vector<TabLeader> leaders = blockFmt.hasProperty(UserPropParaTabLeaders)
        ? DecodeTabLeaders(blockFmt.property(UserPropParaTabLeaders).toString())
        : std::vector<TabLeader>{};
    auto leaderIt = leaders.begin();
    for (const QTextOption::Tab& tab : tabs) {
        const int twips = PointsToTwips(tab.position);
        switch (tab.type) {
        case QTextOption::RightTab:
            out << "\\tqr";
            break;
        case QTextOption::CenterTab:
            out << "\\tqc";
            break;
        case QTextOption::LeftTab:
        case QTextOption::DelimiterTab:
        default:
            break;
        }
        if (leaderIt != leaders.end()) {
            if (*leaderIt != TabLeader::None) {
                out << TabLeaderTag(*leaderIt);
            }
            ++leaderIt;
        }
        out << "\\tx" << twips;
    }
}

bool NeedsParaReset(const QTextBlockFormat& last, const QTextBlockFormat& blockFmt) {
    // Qt reports an unset layout direction as a sentinel value, not LTR;
    // only RTL differs from the default.
    return (blockFmt.layoutDirection() == Qt::RightToLeft) !=
               (last.layoutDirection() == Qt::RightToLeft) ||
        blockFmt.alignment() != last.alignment() ||
        blockFmt.leftMargin() != last.leftMargin() ||
        blockFmt.rightMargin() != last.rightMargin() ||
        blockFmt.topMargin() != last.topMargin() ||
        blockFmt.bottomMargin() != last.bottomMargin() ||
        blockFmt.textIndent() != last.textIndent() ||
        blockFmt.lineHeightType() != last.lineHeightType() ||
        blockFmt.lineHeight() != last.lineHeight() ||
        blockFmt.property(UserPropParaPaginationFlags).toInt() !=
            last.property(UserPropParaPaginationFlags).toInt() ||
        blockFmt.property(UserPropParaBorders).toString() !=
            last.property(UserPropParaBorders).toString() ||
        blockFmt.property(UserPropParaBorderBetween).toBool() !=
            last.property(UserPropParaBorderBetween).toBool() ||
        blockFmt.property(UserPropParaShading).toString() !=
            last.property(UserPropParaShading).toString() ||
        blockFmt.property(UserPropParaTabLeaders).toString() !=
            last.property(UserPropParaTabLeaders).toString() ||
        blockFmt.property(UserPropSlTwips).toInt() !=
            last.property(UserPropSlTwips).toInt() ||
        blockFmt.hasProperty(UserPropSlMult) != last.hasProperty(UserPropSlMult) ||
        (blockFmt.hasProperty(UserPropSlMult) &&
            blockFmt.property(UserPropSlMult).toInt() !=
                last.property(UserPropSlMult).toInt());
}

void EmitParaFormattingIfNeeded(ostringstream& out, const QTextBlockFormat& blockFmt,
    QTextBlockFormat& lastParaFmt, bool& lastParaFmtSet,
    const vector<QColor>& colorList) {
    bool hasParaFormatting = blockFmt.layoutDirection() == Qt::RightToLeft ||
        blockFmt.alignment() != Qt::AlignLeft ||
        blockFmt.leftMargin() != 0 || blockFmt.textIndent() != 0 ||
        blockFmt.rightMargin() != 0 || blockFmt.topMargin() != 0 ||
        blockFmt.bottomMargin() != 0 ||
        blockFmt.lineHeightType() == QTextBlockFormat::FixedHeight ||
        blockFmt.property(UserPropParaPaginationFlags).toInt() != 0 ||
        blockFmt.hasProperty(UserPropParaBorders) ||
        blockFmt.property(UserPropParaBorderBetween).toBool() ||
        blockFmt.hasProperty(UserPropParaShading) ||
        blockFmt.hasProperty(UserPropParaTabLeaders) ||
        !blockFmt.tabPositions().isEmpty();
    bool reset = lastParaFmtSet && NeedsParaReset(lastParaFmt, blockFmt);
    if (hasParaFormatting || reset) {
        out << "\\pard ";
        if (hasParaFormatting) EmitParaFormatting(out, blockFmt, colorList);
    }
    lastParaFmt = blockFmt;
    lastParaFmtSet = true;
}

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
    const BorderStyle rtfStyle = RtfBorderStyleFor(style);
    if (rtfStyle == BorderStyle::None) return;
    out << (rtfStyle == BorderStyle::Solid ? "\\brdrs" : "\\brdrd");
    out << "\\brdrw" << halfPts;
    if (colorIdx > 0) out << "\\brdrcf" << colorIdx;
}

void EmitBorderSide(ostringstream& out, const char* sideTag, double width, QTextFrameFormat::BorderStyle style, int colorIdx) {
    if (width <= 0.0) return;
    out << sideTag;
    EmitBorderSpec(out, width, style, colorIdx);
}

} // namespace Rte
