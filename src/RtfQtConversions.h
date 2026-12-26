#pragma once

#include <stdexcept>

#include <QByteArray>
#include <QColor>
#include <QFont>
#include <QStringList>
#include <QTextCharFormat>
#include <QTextFrameFormat>
#include <QTextListFormat>

#include "RtfTypes.h"

namespace Rte {

// User property IDs for QTextCharFormat and QTextDocument storage
constexpr int UserPropProtect = 1000;
constexpr int UserPropUpOffset = 1004;
constexpr int UserPropDnOffset = 1005;
constexpr int UserPropLangId = 1006;
constexpr int UserPropParaDefaultFontIndex = 1007;
constexpr int UserPropParaDefaultTabStopTwips = 1008;
constexpr int UserPropHighlightIndex = 1009;
constexpr int UserPropBlockPntextRtf = 1010;
constexpr int UserPropUlStyle = 1011;
constexpr int UserPropUlColorIndex = 1012;
constexpr int UserPropSlMult = 1013;
constexpr int UserPropSlTwips = 1017;
constexpr int UserPropParaPaginationFlags = 1016;
constexpr int ParaPaginationKeep = 1 << 0;
constexpr int ParaPaginationKeepNext = 1 << 1;
constexpr int ParaPaginationNoWidCtlPar = 1 << 2;
constexpr int ParaPaginationNoLine = 1 << 3;
constexpr int UserPropBlockPntextFontFamily = 1014;
constexpr int UserPropCellShading = 1015;
// Full character format in effect when the \pntext group opens (QTextCharFormat).
constexpr int UserPropBlockPntextCharFormat = 1019;
constexpr int UserPropParaBorders = 1020;
constexpr int UserPropParaBorderBetween = 1021;
constexpr int UserPropParaShading = 1022;
constexpr int UserPropParaTabLeaders = 1023;
constexpr int UserPropFontCharset = 1024;
constexpr int UserPropBlockPntextFontCharset = 1025;
constexpr int UserPropCellPreferredWidthValue = 1026;
constexpr int UserPropCellPreferredWidthType = 1027;
constexpr const char* UserPropMetaDefaultLangId = "rtf_meta_defaultLangId";
constexpr const char* UserPropMetaViewKind = "rtf_meta_viewKind";
constexpr const char* UserPropMetaUcByteCount = "rtf_meta_ucByteCount";
constexpr const char* UserPropMetaDefaultTabStopTwips = "rtf_meta_defaultTabStopTwips";
constexpr const char* UserPropMetaFbidis = "rtf_meta_fbidis";
constexpr const char* UserPropMetaCodePage = "rtf_meta_codePage";
// Per-row table properties (one entry per row, comma-separated; an empty
// entry means the control word was absent for that row). Qt has no field
// for \trleft / \trw / \trwWidth / \trgaph, so they are carried on the
// table format.
constexpr int UserPropTableRowLeftPositions = 1028;
constexpr int UserPropTableRowBareWidths = 1029;
constexpr int UserPropTableRowPreferredWidths = 1030;
constexpr int UserPropTableRowGaps = 1031;
constexpr int UserPropFontSizeZero = 1032;

// QByteArray <-> std::vector<uint8_t> conversion helpers (for RtfImage::data)
inline std::vector<uint8_t> ByteArrayToVector(const QByteArray& ba) {
    return {ba.begin(), ba.end()};
}

inline QByteArray VectorToByteArray(const std::vector<uint8_t>& v) {
    return QByteArray(reinterpret_cast<const char*>(v.data()), static_cast<int>(v.size()));
}

// "R,G,B" string encoding used by UserProp* color storage properties
inline QString ColorToRgbString(const QColor& color) {
    return QString("%1,%2,%3").arg(color.red()).arg(color.green()).arg(color.blue());
}

inline QColor ParseRgbString(const QString& s) {
    if (s.isEmpty()) return {};
    QStringList p = s.split(',');
    if (p.size() == 3)
        return QColor(p[0].toInt(), p[1].toInt(), p[2].toInt());
    return {};
}

// RtfUnderlineStyle <-> QTextCharFormat::UnderlineStyle
// Values 0-7 are guaranteed to match by static_assert below
static_assert(static_cast<int>(RtfUnderlineStyle::NoUnderline) == static_cast<int>(QTextCharFormat::NoUnderline));
static_assert(static_cast<int>(RtfUnderlineStyle::Single) == static_cast<int>(QTextCharFormat::SingleUnderline));
static_assert(static_cast<int>(RtfUnderlineStyle::Dash) == static_cast<int>(QTextCharFormat::DashUnderline));
static_assert(static_cast<int>(RtfUnderlineStyle::DotLine) == static_cast<int>(QTextCharFormat::DotLine));
static_assert(static_cast<int>(RtfUnderlineStyle::DashDotLine) == static_cast<int>(QTextCharFormat::DashDotLine));
static_assert(static_cast<int>(RtfUnderlineStyle::DashDotDotLine) == static_cast<int>(QTextCharFormat::DashDotDotLine));
static_assert(static_cast<int>(RtfUnderlineStyle::Wave) == static_cast<int>(QTextCharFormat::WaveUnderline));
static_assert(static_cast<int>(RtfUnderlineStyle::SpellCheck) == static_cast<int>(QTextCharFormat::SpellCheckUnderline));

inline QTextCharFormat::UnderlineStyle QtUlStyleFor(RtfUnderlineStyle v) {
    if (v > RtfUnderlineStyle::SpellCheck) return QTextCharFormat::SingleUnderline;
    return static_cast<QTextCharFormat::UnderlineStyle>(v);
}

inline RtfUnderlineStyle RtfUlStyleFor(QTextCharFormat::UnderlineStyle v) {
    if (v >= static_cast<QTextCharFormat::UnderlineStyle>(RtfUnderlineStyle::COUNT)) throw std::runtime_error("unknown QTextCharFormat::UnderlineStyle");
    return static_cast<RtfUnderlineStyle>(v);
}

// RtfListStyle <-> QTextListFormat::Style
// RtfListStyle::None == QTextListFormat::ListStyleUndefined
static_assert(static_cast<int>(RtfListStyle::None) == static_cast<int>(QTextListFormat::ListStyleUndefined));
inline QTextListFormat::Style QtListStyleFor(RtfListStyle v) {
    switch (v) {
        case RtfListStyle::Disc:   return QTextListFormat::ListDisc;
        case RtfListStyle::Circle: return QTextListFormat::ListCircle;
        case RtfListStyle::Square: return QTextListFormat::ListSquare;
        case RtfListStyle::Box:    return QTextListFormat::ListDisc;
        case RtfListStyle::Check:  return QTextListFormat::ListDisc;
        case RtfListStyle::Number: return QTextListFormat::ListDecimal;
        case RtfListStyle::Letter: return QTextListFormat::ListLowerAlpha;
        case RtfListStyle::Roman:  return QTextListFormat::ListLowerRoman;
        case RtfListStyle::None:
        default:                   return QTextListFormat::ListStyleUndefined;
    }
}

inline RtfListStyle RtfListStyleFor(QTextListFormat::Style v) {
    switch (v) {
        case QTextListFormat::ListDisc:           return RtfListStyle::Disc;
        case QTextListFormat::ListCircle:         return RtfListStyle::Circle;
        case QTextListFormat::ListSquare:         return RtfListStyle::Square;
        case QTextListFormat::ListDecimal:        return RtfListStyle::Number;
        case QTextListFormat::ListLowerRoman:     return RtfListStyle::Roman;
        case QTextListFormat::ListUpperRoman:     return RtfListStyle::Roman;
        case QTextListFormat::ListLowerAlpha:     return RtfListStyle::Letter;
        case QTextListFormat::ListUpperAlpha:     return RtfListStyle::Letter;
        case QTextListFormat::ListStyleUndefined:
        default:                                  return RtfListStyle::None;
    }
}

// RtfLevelNfc <-> RtfListStyle (RTF \levelnfcN values)
inline RtfListStyle RtfListStyleFor(RtfLevelNfc nfc) {
    switch (nfc) {
        case RtfLevelNfc::Arabic:            return RtfListStyle::Number;
        case RtfLevelNfc::UpperRoman:        return RtfListStyle::Roman;
        case RtfLevelNfc::LowerRoman:        return RtfListStyle::Roman;
        case RtfLevelNfc::UpperAlpha:        return RtfListStyle::Letter;
        case RtfLevelNfc::LowerAlpha:        return RtfListStyle::Letter;
        case RtfLevelNfc::Ordinal:           return RtfListStyle::Number;
        case RtfLevelNfc::CardinalText:      return RtfListStyle::Number;
        case RtfLevelNfc::OrdinalText:       return RtfListStyle::Number;
        case RtfLevelNfc::ArabicLeadingZero: return RtfListStyle::Number;
        case RtfLevelNfc::Bullet:            return RtfListStyle::Disc;
        case RtfLevelNfc::NoNumber:          return RtfListStyle::None;
    }
    return RtfListStyle::Number;
}

inline RtfLevelNfc RtfLevelNfcFor(RtfListStyle style) {
    switch (style) {
        case RtfListStyle::Number: return RtfLevelNfc::Arabic;
        case RtfListStyle::Roman:  return RtfLevelNfc::LowerRoman;
        case RtfListStyle::Letter: return RtfLevelNfc::LowerAlpha;
        case RtfListStyle::Disc:   [[fallthrough]];
        case RtfListStyle::Circle: [[fallthrough]];
        case RtfListStyle::Square: [[fallthrough]];
        case RtfListStyle::Box:    [[fallthrough]];
        case RtfListStyle::Check:  [[fallthrough]];
        case RtfListStyle::None:   [[fallthrough]];
        default:                   return RtfLevelNfc::Bullet;
    }
}

// Rte::BorderStyle <-> QTextFrameFormat::BorderStyle
inline QTextFrameFormat::BorderStyle QtBorderStyleFor(BorderStyle v) {
    switch (v) {
        case BorderStyle::Solid:  return QTextFrameFormat::BorderStyle_Solid;
        case BorderStyle::Dashed: return QTextFrameFormat::BorderStyle_Dashed;
        // Qt table borders only distinguish solid/dashed; every other
        // RTF style falls back to no border here (paragraph borders keep
        // their full style through the UserPropParaBorders side-channel).
        case BorderStyle::None:
        case BorderStyle::Double:
        case BorderStyle::Dotted:
        case BorderStyle::Hairline:
        case BorderStyle::Thick:
        case BorderStyle::Shadow:
        case BorderStyle::DashSmall:
        case BorderStyle::DashDot:
        case BorderStyle::DashDotDot:
        case BorderStyle::Triple:
        case BorderStyle::ThickThinSmall:
        case BorderStyle::ThinThickSmall:
        case BorderStyle::ThinThickThinSmall:
        case BorderStyle::ThickThinMedium:
        case BorderStyle::ThinThickMedium:
        case BorderStyle::ThinThickThinMedium:
        case BorderStyle::ThickThinLarge:
        case BorderStyle::ThinThickLarge:
        case BorderStyle::ThinThickThinLarge:
        case BorderStyle::Wavy:
        case BorderStyle::DoubleWavy:
        case BorderStyle::DashDotStr:
        case BorderStyle::Emboss:
        case BorderStyle::Engrave:
            return QTextFrameFormat::BorderStyle_None;
        default:
            return QTextFrameFormat::BorderStyle_None;
    }
}

inline BorderStyle RtfBorderStyleFor(QTextFrameFormat::BorderStyle v) {
    if (v == QTextFrameFormat::BorderStyle_Solid) return BorderStyle::Solid;
    if (v == QTextFrameFormat::BorderStyle_Dashed) return BorderStyle::Dashed;
    return BorderStyle::None;
}

// One side of a paragraph border with its color resolved to RGB (invalid
// color = auto/not given), so export can re-index it against the document's
// \colortbl instead of re-emitting a stale color-table index.
struct ParaBorderRgb {
    BorderStyle style = BorderStyle::None;
    int width = 0;
    QColor color;
    int spacing = 0;
};

// Paragraph borders are stored on the block format as a compact string:
// one "style,width,red,green,blue,spacing" group per side (left, top, right,
// bottom), separated by ';' (-1,-1,-1 = invalid color). Only set when at
// least one side has a style.
inline QString EncodeParaBorders(const std::array<ParaBorderRgb, 4>& borders) {
    QStringList groups;
    for (const ParaBorderRgb& border : borders) {
        groups << QString("%1,%2,%3,%4,%5,%6")
                      .arg(static_cast<int>(border.style))
                      .arg(border.width)
                      .arg(border.color.isValid() ? border.color.red() : -1)
                      .arg(border.color.isValid() ? border.color.green() : -1)
                      .arg(border.color.isValid() ? border.color.blue() : -1)
                      .arg(border.spacing);
    }
    return groups.join(';');
}

// Paragraph shading is stored on the block format as one compact string
// "shading;fillRgb;backRgb;pattern" (fillRgb/backRgb are "r,g,b" or empty
// when not given). Only set when at least one shading control word was
// present. Colors are stored resolved, so export re-indexes them against
// the document's \colortbl.
inline QString EncodeParaShading(int shading, const QColor& fillColor,
                                 const QColor& backColor, ParaShadingPattern pattern) {
    return QString("%1;%2;%3;%4")
        .arg(shading)
        .arg(fillColor.isValid() ? ColorToRgbString(fillColor) : QString())
        .arg(backColor.isValid() ? ColorToRgbString(backColor) : QString())
        .arg(static_cast<int>(pattern));
}

inline void DecodeParaShading(const QString& encoded, int& shading, QColor& fillColor,
                              QColor& backColor, ParaShadingPattern& pattern) {
    const QStringList parts = encoded.split(';');
    if (parts.size() != 4) return;
    shading = parts[0].toInt();
    fillColor = ParseRgbString(parts[1]);
    backColor = ParseRgbString(parts[2]);
    pattern = static_cast<ParaShadingPattern>(parts[3].toInt());
}

// Tab leaders are stored on the block format as a comma-separated list of
// TabLeader values, one per tab position (parallel to tabPositions()). Only
// set when at least one tab has a leader; QTextOption::Tab has no leader
// field, so this is the only place the leaders survive import.
inline QString EncodeTabLeaders(const std::vector<TabStop>& tabStops) {
    QStringList leaders;
    for (const TabStop& ts : tabStops) {
        leaders << QString::number(static_cast<int>(ts.leader));
    }
    return leaders.join(',');
}

inline std::vector<TabLeader> DecodeTabLeaders(const QString& encoded) {
    std::vector<TabLeader> leaders;
    for (const QString& part : encoded.split(',')) {
        leaders.push_back(static_cast<TabLeader>(part.toInt()));
    }
    return leaders;
}

// Per-row \trleft / \trw lists: one entry per row, "" for absent rows.
inline QString EncodeRowInts(const std::vector<std::optional<int>>& oRows) {
    QStringList parts;
    for (const std::optional<int>& oValue : oRows) {
        parts << (oValue.has_value() ? QString::number(*oValue) : QString());
    }
    return parts.join(',');
}

inline std::vector<std::optional<int>> DecodeRowInts(const QString& encoded, int rowCount) {
    std::vector<std::optional<int>> oRows;
    const QStringList parts = encoded.split(',');
    for (int r = 0; r < rowCount; ++r) {
        if (r < parts.size() && !parts[r].isEmpty())
            oRows.push_back(parts[r].toInt());
        else
            oRows.push_back(std::nullopt);
    }
    return oRows;
}

// Per-row \trwWidth/\trftsWidth pairs: "value:type" per row, "" for absent.
inline QString EncodeRowPreferredWidths(const std::vector<PreferredWidth>& rows) {
    QStringList parts;
    for (const PreferredWidth& width : rows) {
        parts << (width.value >= 0 && width.type >= 0
                      ? QString("%1:%2").arg(width.value).arg(width.type) : QString());
    }
    return parts.join(',');
}

inline std::vector<PreferredWidth> DecodeRowPreferredWidths(const QString& encoded, int rowCount) {
    std::vector<PreferredWidth> rows;
    const QStringList parts = encoded.split(',');
    for (int r = 0; r < rowCount; ++r) {
        PreferredWidth width;
        if (r < parts.size() && !parts[r].isEmpty()) {
            const QStringList pair = parts[r].split(':');
            if (pair.size() == 2) {
                width.value = pair[0].toInt();
                width.type = pair[1].toInt();
            }
        }
        rows.push_back(width);
    }
    return rows;
}

inline std::array<ParaBorderRgb, 4> DecodeParaBorders(const QString& encoded) {
    std::array<ParaBorderRgb, 4> borders{};
    const QStringList groups = encoded.split(';');
    for (int i = 0; i < 4 && i < groups.size(); ++i) {
        const QStringList parts = groups[static_cast<size_t>(i)].split(',');
        if (parts.size() != 6) continue;
        borders[static_cast<size_t>(i)].style =
            static_cast<BorderStyle>(parts[0].toInt());
        borders[static_cast<size_t>(i)].width = parts[1].toInt();
        if (parts[2] != "-1" || parts[3] != "-1" || parts[4] != "-1") {
            borders[static_cast<size_t>(i)].color =
                QColor(parts[2].toInt(), parts[3].toInt(), parts[4].toInt());
        }
        borders[static_cast<size_t>(i)].spacing = parts[5].toInt();
    }
    return borders;
}

} // namespace Rte
