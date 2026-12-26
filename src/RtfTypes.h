#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <variant>

#include <QFont>
#include <QtGlobal>

namespace Rte {

enum class RtfUnderlineStyle : int {
    NoUnderline = 0, Single = 1, Dash = 2, DotLine = 3, DashDotLine = 4,
    DashDotDotLine = 5, Wave = 6, SpellCheck = 7,
    Double = 8, Thick = 9, Word = 10,
    COUNT
};

enum class RtfListStyle : int {
    None = 0,
    Disc = 1, Circle = 2, Square = 3, Box = 4, Check = 5,
    Number = 6, Letter = 7, Roman = 8,
};

// RTF \levelnfcN values (RTF 1.5 spec, section 5.8)
enum class RtfLevelNfc : int {
    Arabic = 0,
    UpperRoman = 1,
    LowerRoman = 2,
    UpperAlpha = 3,
    LowerAlpha = 4,
    Ordinal = 5,
    CardinalText = 6,
    OrdinalText = 7,
    ArabicLeadingZero = 22,
    Bullet = 23,
    NoNumber = 255,
};

enum TableSide : unsigned {
    Side_Left = 0,
    Side_Top = 1,
    Side_Right = 2,
    Side_Bottom = 3,
    Side_Undefined,
};

constexpr std::array<TableSide, 4> kTableSides = {{
    Side_Left, Side_Top, Side_Right, Side_Bottom
}};

// RTF border/padding tags for table sides (left, top, right, bottom)
constexpr std::array<const char*, 4> kRowBorderSideTags = {{
    "\\trbrdrl", "\\trbrdrt", "\\trbrdrr", "\\trbrdrb"
}};
constexpr std::array<const char*, 4> kCellBorderSideTags = {{
    "\\clbrdrl", "\\clbrdrt", "\\clbrdrr", "\\clbrdrb"
}};
constexpr std::array<const char*, 4> kCellPaddingTags = {{
    "clpadl", "clpadt", "clpadr", "clpadb"
}};

enum class BorderStyle : uint8_t {
    None = 0,
    Solid = 1,
    Dashed = 2,
    Double = 3,
    Dotted = 4,
    Hairline = 5,
    Thick = 6,
    Shadow = 7,
    DashSmall = 8,
    DashDot = 9,
    DashDotDot = 10,
    Triple = 11,
    ThickThinSmall = 12,
    ThinThickSmall = 13,
    ThinThickThinSmall = 14,
    ThickThinMedium = 15,
    ThinThickMedium = 16,
    ThinThickThinMedium = 17,
    ThickThinLarge = 18,
    ThinThickLarge = 19,
    ThinThickThinLarge = 20,
    Wavy = 21,
    DoubleWavy = 22,
    DashDotStr = 23,
    Emboss = 24,
    Engrave = 25,
};

// One side of a paragraph border (\brdrt/\brdrb/\brdrl/\brdrr). The width
// is kept in the raw \brdrwN units (eighth-points, as table borders use);
// the color is a \brdrcf index into the document color table; the spacing
// is the \brspN distance in twips between the border and the paragraph.
struct ParaBorder {
    BorderStyle style = BorderStyle::None;
    int width = 0;
    int colorIndex = 0;
    int spacing = 0;

    bool operator==(const ParaBorder& other) const = default;
};

// RTF control words for paragraph border sides, indexed by TableSide
// (left, top, right, bottom).
constexpr std::array<const char*, 4> kParaBorderSideTags = {{
    "\\brdrl", "\\brdrt", "\\brdrr", "\\brdrb"
}};

// RTF <brdrk> control word for a paragraph border style.
inline const char* ParaBorderStyleTag(BorderStyle style) {
    switch (style) {
        case BorderStyle::Solid:    return "\\brdrs";
        case BorderStyle::Dashed:   return "\\brdrdash";
        case BorderStyle::Double:   return "\\brdrdb";
        case BorderStyle::Dotted:   return "\\brdrdot";
        case BorderStyle::Hairline: return "\\brdrhair";
        case BorderStyle::Thick:    return "\\brdrth";
        case BorderStyle::Shadow:   return "\\brdrsh";
        case BorderStyle::DashSmall: return "\\brdrdashsm";
        case BorderStyle::DashDot:  return "\\brdrdashd";
        case BorderStyle::DashDotDot: return "\\brdrdashdd";
        case BorderStyle::Triple:   return "\\brdrtriple";
        case BorderStyle::ThickThinSmall: return "\\brdrtnthsg";
        case BorderStyle::ThinThickSmall: return "\\brdrthtnsg";
        case BorderStyle::ThinThickThinSmall: return "\\brdrtnthtnsg";
        case BorderStyle::ThickThinMedium: return "\\brdrtnthmg";
        case BorderStyle::ThinThickMedium: return "\\brdrthtnmg";
        case BorderStyle::ThinThickThinMedium: return "\\brdrtnthtnmg";
        case BorderStyle::ThickThinLarge: return "\\brdrtnthlg";
        case BorderStyle::ThinThickLarge: return "\\brdrthtnlg";
        case BorderStyle::ThinThickThinLarge: return "\\brdrtnthtnlg";
        case BorderStyle::Wavy:     return "\\brdrwavy";
        case BorderStyle::DoubleWavy: return "\\brdrwavydb";
        case BorderStyle::DashDotStr: return "\\brdrdashdotstr";
        case BorderStyle::Emboss:   return "\\brdremboss";
        case BorderStyle::Engrave:  return "\\brdrengrave";
        case BorderStyle::None:
        default:                    return "";
    }
}

struct TableCellBorders {
    int leftWidth = 0;
    int topWidth = 0;
    int rightWidth = 0;
    int bottomWidth = 0;
    int leftColor = 0;
    int topColor = 0;
    int rightColor = 0;
    int bottomColor = 0;
    BorderStyle leftStyle = BorderStyle::None;
    BorderStyle topStyle = BorderStyle::None;
    BorderStyle rightStyle = BorderStyle::None;
    BorderStyle bottomStyle = BorderStyle::None;

    bool operator==(const TableCellBorders& other) const = default;
};

struct TableCellBorderMember {
    int TableCellBorders::*width;
    BorderStyle TableCellBorders::*style;
    int TableCellBorders::*color;
};

constexpr std::array<TableCellBorderMember, 4> kBorderMembers = {{
    { &TableCellBorders::leftWidth,  &TableCellBorders::leftStyle,  &TableCellBorders::leftColor },
    { &TableCellBorders::topWidth,   &TableCellBorders::topStyle,   &TableCellBorders::topColor },
    { &TableCellBorders::rightWidth, &TableCellBorders::rightStyle, &TableCellBorders::rightColor },
    { &TableCellBorders::bottomWidth,&TableCellBorders::bottomStyle,&TableCellBorders::bottomColor },
}};

// Preferred width from \trwWidth/\trftsWidth (row) or \clwWidth/\clftsWidth
// (cell). value is -1 when absent; type is the \trftsWidth/\clftsWidth unit
// (0 = use \cellx, 1 = auto, 2 = percentage, 3 = twips), -1 when absent.
// A width is only meaningful together with its type, so both travel together.
struct PreferredWidth {
    int value = -1;
    int type = -1;

    bool operator==(const PreferredWidth& other) const = default;
};

struct TableCellFormat {
    int vertAlign = 0;
    int shadingColor = -1;
    TableCellBorders borders;
    std::array<int, 4> padding = {{0, 0, 0, 0}};
    PreferredWidth preferredWidth;

    bool operator==(const TableCellFormat& other) const = default;
};

enum class RtfImageFormat : uint8_t {
    Jpeg,
    Png,
    Bmp,
    Unknown,
};

// RtfImageFormat <-> RTF blip tag ("jpg"/"png"/"bmp")
inline RtfImageFormat ImageFormatFromString(const std::string& s) {
    if (s == "jpg") return RtfImageFormat::Jpeg;
    if (s == "png") return RtfImageFormat::Png;
    if (s == "bmp") return RtfImageFormat::Bmp;
    return RtfImageFormat::Unknown;
}

inline const char* ImageFormatExtension(RtfImageFormat fmt) {
    switch (fmt) {
        case RtfImageFormat::Jpeg: return "jpg";
        case RtfImageFormat::Png:  return "png";
        case RtfImageFormat::Bmp:  return "bmp";
        case RtfImageFormat::Unknown:
        default:
            throw std::runtime_error("unknown image format");
    }
}

// RtfImageFormat <-> RTF blip tag ("jpegblip"/"pngblip"/"dibitmap")
inline RtfImageFormat ImageFormatFromBlipTag(const std::string& tag) {
    if (tag == "jpegblip") return RtfImageFormat::Jpeg;
    if (tag == "pngblip") return RtfImageFormat::Png;
    if (tag == "dibitmap") return RtfImageFormat::Bmp;
    return RtfImageFormat::Unknown;
}

inline const char* ImageFormatBlipTag(RtfImageFormat fmt) {
    switch (fmt) {
        case RtfImageFormat::Jpeg: return "jpegblip";
        case RtfImageFormat::Png:  return "pngblip";
        case RtfImageFormat::Bmp:  return "dibitmap";
        case RtfImageFormat::Unknown:
        default:                   return "pngblip";
    }
}

struct RtfImage {
    std::vector<uint8_t> data;
    RtfImageFormat format = RtfImageFormat::Unknown;
    int picw = 0;
    int pich = 0;
    int picwgoal = 0;
    int pichgoal = 0;
    int picscalex = 100;
    int picscaley = 100;
    int piccropl = 0;
    int piccropr = 0;
    int piccropt = 0;
    int piccropb = 0;
    std::string rtfPictHex;

    bool operator==(const RtfImage &) const = default;
};

struct RtfColorEntry {
    int red = 0, green = 0, blue = 0;
    bool operator==(const RtfColorEntry &) const = default;
};

struct RtfFontEntry {
    std::string family;
    int fcharset = 0;
    bool operator==(const RtfFontEntry &) const = default;
};

inline const RtfColorEntry* ResolveColorEntry(int idx, const std::vector<RtfColorEntry>& colors) {
    if (idx >= 0 && idx < static_cast<int>(colors.size()))
        return &colors[static_cast<std::size_t>(idx)];
    return nullptr;
}

inline TableCellBorders NormalizeCellBorders(const TableCellBorders& cellBorders,
                                              const TableCellBorders& rowBorders) {
    TableCellBorders normalized = cellBorders;
    for (const TableCellBorderMember& m : kBorderMembers) {
        int& cellVal = normalized.*(m.width);
        int& cellColor = normalized.*(m.color);
        BorderStyle& cellStyle = normalized.*(m.style);
        if (cellVal <= 0 && cellStyle == BorderStyle::None) {
            cellVal = rowBorders.*(m.width);
            cellColor = rowBorders.*(m.color);
            cellStyle = rowBorders.*(m.style);
        }
    }
    return normalized;
}

inline int EffectiveCellPadding(int cellPad, int rowPad) {
    return (cellPad > 0 || rowPad > 0) ? std::max(cellPad, rowPad) : 0;
}

struct BorderValues { int width; BorderStyle style; int color; };

// Unit conversion constants
constexpr double kHalfPtToPoint = 2.0;
constexpr double kExpndToEm = 20.0;
constexpr double kDpiToPoints = 96.0 / 72.0;
constexpr int kDefaultTabStopTwips = 720;

// Unit conversions (RTF stores twips and half-points; Qt uses points)
inline int PointsToTwips(double pts) { return lround(pts * 20.0); }
inline int PointsToHalfPoints(double pts) { return lround(pts * 2.0); }
inline double TwipsToPoints(double twips) { return twips / 20.0; }
inline double HalfPointsToPoints(double halfPoints) { return halfPoints / 2.0; }

// Leader character drawn between the tab's text and its stop (<tablead>).
enum class TabLeader : uint8_t {
    None = 0,
    Dots,
    Hyphens,
    Underline,
    ThickLine,
    EqualSign,
};

// RTF control word for a tab leader.
inline const char* TabLeaderTag(TabLeader leader) {
    switch (leader) {
        case TabLeader::Dots: return "\\tldot";
        case TabLeader::Hyphens: return "\\tlhyph";
        case TabLeader::Underline: return "\\tlul";
        case TabLeader::ThickLine: return "\\tlth";
        case TabLeader::EqualSign: return "\\tleq";
        case TabLeader::None:
        default: return "";
    }
}

struct TabStop {
    int position;
    Qt::Alignment alignment = Qt::AlignLeft;
    TabLeader leader = TabLeader::None;

    bool operator==(const TabStop& other) const = default;
};

// Background pattern of a paragraph shading (<pat> in the RTF spec).
enum class ParaShadingPattern : uint8_t {
    None = 0,
    Horizontal,
    Vertical,
    ForwardDiag,
    BackwardDiag,
    Cross,
    DiagCross,
    DarkHorizontal,
    DarkVertical,
    DarkForwardDiag,
    DarkBackwardDiag,
    DarkCross,
    DarkDiagCross,
};

// RTF <pat> control word for a paragraph shading pattern.
inline const char* ShadingPatternTag(ParaShadingPattern pattern) {
    switch (pattern) {
        case ParaShadingPattern::Horizontal: return "\\bghoriz";
        case ParaShadingPattern::Vertical: return "\\bgvert";
        case ParaShadingPattern::ForwardDiag: return "\\bgfdiag";
        case ParaShadingPattern::BackwardDiag: return "\\bgbdiag";
        case ParaShadingPattern::Cross: return "\\bgcross";
        case ParaShadingPattern::DiagCross: return "\\bgdcross";
        case ParaShadingPattern::DarkHorizontal: return "\\bgdkhoriz";
        case ParaShadingPattern::DarkVertical: return "\\bgdkvert";
        case ParaShadingPattern::DarkForwardDiag: return "\\bgdkfdiag";
        case ParaShadingPattern::DarkBackwardDiag: return "\\bgdkbdiag";
        case ParaShadingPattern::DarkCross: return "\\bgdkcross";
        case ParaShadingPattern::DarkDiagCross: return "\\bgdkdcross";
        case ParaShadingPattern::None:
        default: return "";
    }
}

struct ParagraphFormat {
    Qt::Alignment alignment = Qt::AlignLeft;
    int leftIndent = 0;
    int firstLineIndent = 0;
    int rightIndent = 0;
    int spaceBefore = 0;
    int spaceAfter = 0;
    int lineHeight = 0;  // Fixed line height in twips; 0 = no fixed height
    int slMult = 1;      // Line spacing as a multiple of single spacing
    bool keep = false;        // Do not split this paragraph across a page break
    bool keepNext = false;    // Keep this paragraph on the same page as the next one
    bool noWidCtlPar = false; // Widow/orphan control off: a single line may be stranded at a page edge
    bool noLine = false;      // Exclude this paragraph from line numbering
    Qt::LayoutDirection layoutDirection = Qt::LeftToRight;  // Base direction of the paragraph text (RTL for Arabic/Hebrew etc.)
    // Borders per side, indexed by TableSide (left, top, right, bottom).
    // Qt has no paragraph-border API, so they are carried in a block
    // property (UserPropParaBorders) between import and export.
    std::array<ParaBorder, 4> borders{};
    // \brdrbtw: borders apply to this paragraph individually instead of
    // being merged into the group of consecutive identically bordered
    // paragraphs.
    bool borderBetween = false;
    // Paragraph shading: \shadingN in hundredths of a percent (the share of
    // the fill color), \cfpatN the fill-color index, \cbpatN the pattern
    // background-color index. -1 means the control word was not given, so
    // an explicit 0 stays distinguishable from unset. Qt has no paragraph
    // background API, so these are carried in a block property
    // (UserPropParaShading) between import and export.
    int shading = -1;
    int fillColorIndex = -1;
    int backColorIndex = -1;
    ParaShadingPattern shadingPattern = ParaShadingPattern::None;
    std::vector<TabStop> tabStops;

    bool operator==(const ParagraphFormat& other) const = default;
};

struct RtfRunFormat {
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikeOut = false;
    bool protected_ = false;
    int fontIndex = 0;
    int fontSize = 24;
    int colorIndex = -1;
    int bgColorIndex = -1;
    bool superscript = false;
    bool subscript = false;
    bool kerning = false;
    int expnd = 0;
    RtfUnderlineStyle underlineStyle = RtfUnderlineStyle::NoUnderline;
    QFont::Capitalization capitalization = QFont::MixedCase;
    int upOffset = 0;
    int dnOffset = 0;
    int ulColorIndex = 0;
    int highlightIndex = 0;
    int langId = 0;
    bool isAnchor = false;
    std::string anchorHref;
    bool inPntext = false;
    Qt::LayoutDirection layoutDirection = Qt::LeftToRight;  // Base direction of this run, overriding the paragraph direction

    bool operator==(const RtfRunFormat& other) const = default;
};

// Describes a boolean RtfRunFormat field toggled by an RTF control word.
// The array order matches RtfControl::CharProp.
struct RunFormatBoolField {
    bool RtfRunFormat::* member;
    const char* onTag;
    const char* offTag;
};

inline constexpr std::array<RunFormatBoolField, 7> kRunFormatBoolFields = {{
    {&RtfRunFormat::bold,          "\\b",       "\\b0"},
    {&RtfRunFormat::italic,        "\\i",       "\\i0"},
    {&RtfRunFormat::subscript,     "\\sub",     "\\sub0"},
    {&RtfRunFormat::superscript,   "\\super",   "\\super0"},
    {&RtfRunFormat::strikeOut,     "\\strike",  "\\strike0"},
    {&RtfRunFormat::kerning,       "\\kerning", "\\kerning0"},
    {&RtfRunFormat::protected_,    "\\protect", "\\protect0"},
}};

// Describes an integer RtfRunFormat field set by an RTF control word. The
// array order matches RtfControl::CharSetProp. ListId is not a run format
// member and is handled through the list state (nullptr member).
struct RunFormatIntField {
    int RtfRunFormat::* member;
    const char* onTag;
    const char* offTag;  // nullptr when the field has no off emission
};

inline constexpr std::array<RunFormatIntField, 11> kRunFormatIntFields = {{
    {&RtfRunFormat::fontIndex,      "\\f",        nullptr},
    {&RtfRunFormat::fontSize,       "\\fs",       nullptr},
    {&RtfRunFormat::colorIndex,     "\\cf",       "\\cf0"},
    {&RtfRunFormat::bgColorIndex,   "\\cb",       "\\cb0"},
    {&RtfRunFormat::upOffset,       "\\up",       "\\up0"},
    {&RtfRunFormat::dnOffset,       "\\dn",       "\\dn0"},
    {&RtfRunFormat::expnd,          "\\expnd",    nullptr},
    {nullptr,                       nullptr,     nullptr},
    {&RtfRunFormat::ulColorIndex,   "\\ulc",      "\\ulc0"},
    {&RtfRunFormat::highlightIndex, "\\highlight", nullptr},
    {&RtfRunFormat::langId,         "\\lang",     nullptr},
}};

// Describes a ParagraphFormat field set by an RTF control word. The array
// order matches RtfControl::ParaProp. TabStop and ListLevel are handled
// imperatively (they append to tab stops / update list state).
enum class ParaFieldKind { Member, TabStop, ListLevel };

struct ParagraphFormatField {
    int ParagraphFormat::* member = nullptr;
    ParaFieldKind kind = ParaFieldKind::Member;
    bool nonNegativeOnly = false;
};

inline constexpr std::array<ParagraphFormatField, 12> kParagraphFormatFields = {{
    {&ParagraphFormat::leftIndent,      ParaFieldKind::Member,   false},
    {&ParagraphFormat::firstLineIndent, ParaFieldKind::Member,   false},
    {&ParagraphFormat::rightIndent,     ParaFieldKind::Member,   false},
    {&ParagraphFormat::spaceBefore,     ParaFieldKind::Member,   false},
    {&ParagraphFormat::spaceAfter,      ParaFieldKind::Member,   false},
    {&ParagraphFormat::lineHeight,      ParaFieldKind::Member,   false},
    {&ParagraphFormat::slMult,          ParaFieldKind::Member,   true},
    {nullptr,                           ParaFieldKind::TabStop,  true},
    {nullptr,                           ParaFieldKind::ListLevel, true},
    {&ParagraphFormat::shading,         ParaFieldKind::Member,   true},
    {&ParagraphFormat::fillColorIndex,  ParaFieldKind::Member,   true},
    {&ParagraphFormat::backColorIndex,  ParaFieldKind::Member,   true},
}};

struct RtfRun {
    std::string text;
    RtfRunFormat format;

    RtfRun() = default;
    RtfRun(std::string t, RtfRunFormat f) : text(std::move(t)), format(std::move(f)) {}

    bool operator==(const RtfRun &) const = default;
};

struct RtfParagraph {
    ParagraphFormat format;
    std::vector<RtfRun> runs;
    int listId = 0;
    int listLevel = 0;
    RtfListStyle listStyle = RtfListStyle::None;
    int listIndent = 0;
    int defaultFontIndex = 0;
    int defaultTabStopTwips = kDefaultTabStopTwips;
    std::string pntextRtf;
    // Character format in effect when the \pntext group opens (carried over from
    // before the group). Re-emitted before the group on export so the marker's
    // effective format is preserved; the inline changes stay in pntextRtf.
    RtfRunFormat pntextOpenFormat;

    bool operator==(const RtfParagraph& other) const = default;
};

struct RtfTableRowEntry {
    std::vector<int> cellxPositions;
    std::vector<std::pair<std::vector<RtfRun>, TableCellFormat>> cells;
    TableCellBorders rowBorders;
    std::array<int, 4> rowPadding = {{0, 0, 0, 0}};
    Qt::Alignment tableAlignment = Qt::AlignLeft;
    std::optional<int> oTableLeftPosition;
    std::optional<int> oTableWidth;
    std::optional<int> oRowGap;
    PreferredWidth tablePreferredWidth;

    bool operator==(const RtfTableRowEntry& other) const = default;
};

struct RtfDocument {
    int defaultFontIndex = 0;
    int defaultLangId = 0;
    int viewKind = 0;
    int ucByteCount = 1;
    // Explicit \ansicpg only; nullopt when the header did not give one.
    // The Parse() codePage argument is a separate decode-time default.
    std::optional<int> oCodePage;
    int defaultTabStopTwips = kDefaultTabStopTwips;
    bool firstBidi = false;  // Header flag: a single default font is used instead of the associated default-font set; preserved verbatim
    std::vector<RtfColorEntry> colors;
    std::vector<RtfFontEntry> fonts;
    std::vector<std::variant<RtfParagraph, RtfTableRowEntry, RtfImage>> elements;
    std::vector<std::string> unknownTags;
};

} // namespace Rte
