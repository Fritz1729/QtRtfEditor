#include "RtfControl.h"

#include "RtfTypes.h"

#include <QtGlobal>
#include <string>
#include <unordered_map>

namespace Rte {

using Action = RtfControl::Action;
using CharProp = RtfControl::CharProp;
using CharSetProp = RtfControl::CharSetProp;
using ParaProp = RtfControl::ParaProp;
using ParaFlag = RtfControl::ParaFlag;
using TableCtrlWord = RtfControl::TableCtrlWord;

#define DATA(keyword, action, prop) \
    { keyword, action, { .raw = static_cast<int>(prop) } }
#define DATA_TABLE(keyword, ctrlWord) \
    { keyword, Action::TableControlWord, { .tableCtrlWord = ctrlWord } }
#define DATA_SPECIAL(keyword, cp) \
    { keyword, Action::SpecialChar, { .specialChar = cp } }
#define DATA_FIELD(keyword) \
    { keyword, Action::FieldControl, { .raw = 0 } }

constexpr RtfControl rtfControlTableEntries[] = {
    // Character toggles
    DATA("b",        Action::ToggleCharProp,   CharProp::Bold),
    DATA("b0",       Action::ToggleCharProp,   CharProp::Bold),
    DATA("i",        Action::ToggleCharProp,   CharProp::Italic),
    DATA("i0",       Action::ToggleCharProp,   CharProp::Italic),
    DATA("ul",       Action::SetUlStyle,       RtfUnderlineStyle::Single),
    DATA("ul0",      Action::SetUlStyle,       RtfUnderlineStyle::NoUnderline),
    DATA("ulnone",   Action::SetUlStyle,       RtfUnderlineStyle::NoUnderline),
    DATA("sub",      Action::ToggleCharProp,   CharProp::Subscript),
    DATA("sub0",     Action::ToggleCharProp,   CharProp::Subscript),
    DATA("super",    Action::ToggleCharProp,   CharProp::Superscript),
    DATA("super0",   Action::ToggleCharProp,   CharProp::Superscript),
    DATA("strike",   Action::ToggleCharProp,   CharProp::Strike),
    DATA("strike0",  Action::ToggleCharProp,   CharProp::Strike),
    DATA("kerning",    Action::ToggleCharProp,   CharProp::Kerning),
    DATA("kerning0",   Action::ToggleCharProp,   CharProp::Kerning),
    DATA("protect",    Action::ToggleCharProp,   CharProp::Protect),
    DATA("protect0",   Action::ToggleCharProp,   CharProp::Protect),
    DATA("nosupersub", Action::ClearSuperSub,    0),

    // Character properties with numeric argument
    DATA("f",        Action::SetCharProp,      CharSetProp::FontIndex),
    DATA("fs",       Action::SetCharProp,      CharSetProp::FontSize),
    DATA("cf",       Action::SetCharProp,      CharSetProp::ColorIndex),
    DATA("cb",       Action::SetCharProp,      CharSetProp::BgColorIndex),
    DATA("up",       Action::SetCharProp,      CharSetProp::UpOffset),
    DATA("dn",       Action::SetCharProp,      CharSetProp::DnOffset),
    DATA("expnd",      Action::SetCharProp,      CharSetProp::Expnd),
    DATA("expndtw",    Action::SetCharProp,      CharSetProp::Expnd),
    DATA("ulc",        Action::SetCharProp,      CharSetProp::UlColorIndex),
    DATA("ulc0",       Action::SetCharProp,      CharSetProp::UlColorIndex),
    DATA("highlight",  Action::SetCharProp,      CharSetProp::HighlightIndex),
    DATA("highlight0", Action::SetCharProp,      CharSetProp::HighlightIndex),
    DATA("lang",       Action::SetCharProp,      CharSetProp::LangId),
    DATA("chlang",     Action::SetCharProp,      CharSetProp::LangId),
    DATA("langfe",     Action::SetCharProp,      CharSetProp::LangId),

    // Paragraph properties
    DATA("li",       Action::SetParaProp,      ParaProp::LeftIndent),
    DATA("fi",       Action::SetParaProp,      ParaProp::FirstLineIndent),
    DATA("ri",       Action::SetParaProp,      ParaProp::RightIndent),
    DATA("sb",       Action::SetParaProp,      ParaProp::SpaceBefore),
    DATA("sa",       Action::SetParaProp,      ParaProp::SpaceAfter),
    DATA("sl",       Action::SetParaProp,      ParaProp::LineHeight),
    DATA("slmult",   Action::SetParaProp,      ParaProp::SlMult),
    DATA("shading",  Action::SetParaProp,      ParaProp::Shading),
    DATA("cfpat",    Action::SetParaProp,      ParaProp::FillColorIndex),
    DATA("cbpat",    Action::SetParaProp,      ParaProp::BackColorIndex),
    DATA("keep",     Action::SetParaFlag,      ParaFlag::Keep),
    DATA("keep0",    Action::SetParaFlag,      ParaFlag::Keep),
    DATA("keepn",    Action::SetParaFlag,      ParaFlag::KeepNext),
    DATA("keepn0",   Action::SetParaFlag,      ParaFlag::KeepNext),
    DATA("nowidctlpar", Action::SetParaFlag,   ParaFlag::NoWidCtlPar),
    DATA("nowidctlpar0", Action::SetParaFlag,  ParaFlag::NoWidCtlPar),
    DATA("noline",   Action::SetParaFlag,      ParaFlag::NoLine),
    DATA("noline0",  Action::SetParaFlag,      ParaFlag::NoLine),
    // \deftabN: group-persistent per RTF 1.5/1.9.1 spec (pushed/popped with groups).
    DATA("deftab",   Action::GroupPersistent,  0),

    // Alignment (Qt::Alignment values stored directly in raw)
    DATA("ql",       Action::SetAlignment,     Qt::AlignLeft),
    DATA("qj",       Action::SetAlignment,     Qt::AlignJustify),
    DATA("qc",       Action::SetAlignment,     Qt::AlignHCenter),
    DATA("qr",       Action::SetAlignment,     Qt::AlignRight),

    // Paragraph shading patterns (ParaShadingPattern values stored directly in raw)
    DATA("bghoriz",   Action::SetParaShadingPattern, ParaShadingPattern::Horizontal),
    DATA("bgvert",    Action::SetParaShadingPattern, ParaShadingPattern::Vertical),
    DATA("bgfdiag",   Action::SetParaShadingPattern, ParaShadingPattern::ForwardDiag),
    DATA("bgbdiag",   Action::SetParaShadingPattern, ParaShadingPattern::BackwardDiag),
    DATA("bgcross",   Action::SetParaShadingPattern, ParaShadingPattern::Cross),
    DATA("bgdcross",  Action::SetParaShadingPattern, ParaShadingPattern::DiagCross),
    DATA("bgdkhoriz", Action::SetParaShadingPattern, ParaShadingPattern::DarkHorizontal),
    DATA("bgdkvert",  Action::SetParaShadingPattern, ParaShadingPattern::DarkVertical),
    DATA("bgdkfdiag", Action::SetParaShadingPattern, ParaShadingPattern::DarkForwardDiag),
    DATA("bgdkbdiag", Action::SetParaShadingPattern, ParaShadingPattern::DarkBackwardDiag),
    DATA("bgdkcross", Action::SetParaShadingPattern, ParaShadingPattern::DarkCross),
    DATA("bgdkdcross", Action::SetParaShadingPattern, ParaShadingPattern::DarkDiagCross),

    // Layout direction (Qt::LayoutDirection values stored directly in raw)
    DATA("rtlpar",   Action::SetParaDirection, Qt::RightToLeft),
    DATA("ltrpar",   Action::SetParaDirection, Qt::LeftToRight),
    DATA("rtlch",    Action::SetCharDirection, Qt::RightToLeft),
    DATA("ltrch",    Action::SetCharDirection, Qt::LeftToRight),

    // Tab stop alignment (Qt::Alignment values stored directly in raw)
    DATA("tqc",       Action::SetTabAlign,      Qt::AlignHCenter),
    DATA("tqd",       Action::SetTabAlign,      Qt::AlignJustify),
    DATA("tqr",       Action::SetTabAlign,      Qt::AlignRight),
    DATA("tabcenter", Action::SetTabAlign,      Qt::AlignHCenter),
    DATA("tabright",  Action::SetTabAlign,      Qt::AlignRight),
    DATA("tabgrid",   Action::TableControl,      0),
    DATA("tableft",   Action::TableControl,      0),

    // Tab stop leader (TabLeader values stored directly in raw)
    DATA("tldot",    Action::SetTabLeader,     TabLeader::Dots),
    DATA("tlhyph",   Action::SetTabLeader,     TabLeader::Hyphens),
    DATA("tlul",     Action::SetTabLeader,     TabLeader::Underline),
    DATA("tlth",     Action::SetTabLeader,     TabLeader::ThickLine),
    DATA("tleq",     Action::SetTabLeader,     TabLeader::EqualSign),

    // Tab stop position (imperative — pushes to vector)
    DATA("tx",       Action::SetParaProp,      ParaProp::TabStop),

    // List controls
    DATA("listid",   Action::SetCharProp,      CharSetProp::ListId),
    DATA("listlevel",Action::SetParaProp,      ParaProp::ListLevel),
    DATA("list",     Action::HeaderControl,    0),
    DATA("listtext", Action::HeaderControl,    0),
    DATA("listoverride", Action::HeaderControl, 0),
    DATA("listtable", Action::HeaderControl,   0),
    DATA("listsimple", Action::HeaderControl,  0),
    DATA("levelnfc", Action::HeaderControl,    0),
    DATA("listname", Action::HeaderControl,    0),
    DATA("pntext",   Action::HeaderControl,    0),

    // Underline styles (RtfUnderlineStyle values)
    DATA("uld",        Action::SetUlStyle, RtfUnderlineStyle::DotLine),
    DATA("uldash",     Action::SetUlStyle, RtfUnderlineStyle::Dash),
    DATA("uldashd",    Action::SetUlStyle, RtfUnderlineStyle::DashDotLine),
    DATA("uldashdd",   Action::SetUlStyle, RtfUnderlineStyle::DashDotDotLine),
    DATA("uldb",       Action::SetUlStyle, RtfUnderlineStyle::Double),
    DATA("ulth",       Action::SetUlStyle, RtfUnderlineStyle::Thick),
    DATA("ulw",        Action::SetUlStyle, RtfUnderlineStyle::Word),

    // Capitalization (QFont::Capitalization values)
    DATA("caps",     Action::SetCapitalization, QFont::AllUppercase),
    DATA("caps0",    Action::SetCapitalization, QFont::MixedCase),
    DATA("scaps",    Action::SetCapitalization, QFont::SmallCaps),
    DATA("scaps0",   Action::SetCapitalization, QFont::MixedCase),

    // Paragraph break
    DATA("par",      Action::EmitParagraph,    0),

    // Header controls
    DATA("rtf",      Action::HeaderControl,    0),
    DATA("ansi",     Action::HeaderControl,    0),
    DATA("mac",      Action::HeaderControl,    0),
    DATA("pca",      Action::HeaderControl,    0),
    DATA("ucci",     Action::HeaderControl,    0),
    // \deffN: group-persistent per RTF 1.5/1.9.1 spec (pushed/popped with groups).
    DATA("deff",     Action::GroupPersistent,  0),
    DATA("deff0",    Action::GroupPersistent,  0),

    // Header metadata (roundtrip preservation)
    DATA("pard",     Action::HeaderMetadata,   0),
    DATA("plain",    Action::HeaderMetadata,   0),
    DATA("uc",       Action::HeaderMetadata,   0),
    DATA("deflang",  Action::HeaderMetadata,   0),
    DATA("viewkind", Action::HeaderMetadata,   0),
    DATA("ansicpg",  Action::HeaderMetadata,   0),
    DATA("fbidis",   Action::HeaderMetadata,   0),

    // Table controls
    DATA("colortbl", Action::TableControl,     0),
    DATA("fonttbl",  Action::TableControl,     0),
    DATA("red",      Action::TableControl,     0),
    DATA("green",    Action::TableControl,     0),
    DATA("blue",     Action::TableControl,     0),
    DATA("froman",   Action::TableControl,     0),
    DATA("fswiss",   Action::TableControl,     0),
    DATA("fmodern",  Action::TableControl,     0),
    DATA("fnil",     Action::TableControl,     0),
    DATA("fscript",  Action::TableControl,     0),
    DATA("fdecor",   Action::TableControl,     0),
    DATA("ftech",    Action::TableControl,     0),
    DATA("fbidi",    Action::TableControl,     0),
    DATA("fcharset", Action::TableControl,     0),
    // \fprqN (font pitch and quality) — recognized but not preserved.
    // Qt has no API to set font pitch; QFont::setFixedPitch() is a
    // matching hint, not a pitch property. Preserving \fprq would
    // be impossible since QFont::fixedPitch() reflects the underlying
    // font file, not the value we set.
    DATA("fprq",     Action::TableControl,     0),

    // Image controls (\pict)
    DATA("jpegblip", Action::TableControl,     0),
    DATA("pngblip",  Action::TableControl,     0),
    DATA("dibitmap", Action::TableControl,     0),
    DATA("picw",     Action::TableControl,     0),
    DATA("pich",     Action::TableControl,     0),
    DATA("picscalex",Action::TableControl,     0),
    DATA("picscaley",Action::TableControl,     0),
    DATA("picwgoal", Action::TableControl,     0),
    DATA("pichgoal", Action::TableControl,     0),
    DATA("piccropl", Action::TableControl,     0),
    DATA("piccropr", Action::TableControl,     0),
    DATA("piccropt", Action::TableControl,     0),
    DATA("piccropb", Action::TableControl,     0),
    DATA("pict",     Action::TableControl,     0),

    // Table structure
    DATA_TABLE("trowd",     TableCtrlWord::Trowd),
    DATA_TABLE("cellx",     TableCtrlWord::Cellx),
    DATA_TABLE("cell",      TableCtrlWord::Cell),
    DATA_TABLE("row",       TableCtrlWord::Row),
    DATA_TABLE("intbl",     TableCtrlWord::Intbl),
    DATA_TABLE("clshdn",    TableCtrlWord::ClShading),
    DATA_TABLE("clvertalt", TableCtrlWord::ClVertAlignTop),
    DATA_TABLE("clvertalc", TableCtrlWord::ClVertAlignCenter),
    DATA_TABLE("clvertalb", TableCtrlWord::ClVertAlignBottom),
    DATA_TABLE("clbrdrl",   TableCtrlWord::ClBorderLeft),
    DATA_TABLE("clbrdrt",   TableCtrlWord::ClBorderTop),
    DATA_TABLE("clbrdrr",   TableCtrlWord::ClBorderRight),
    DATA_TABLE("clbrdrb",   TableCtrlWord::ClBorderBottom),
    DATA_TABLE("brdrs",     TableCtrlWord::BrdrSolid),
    DATA_TABLE("brdrw",     TableCtrlWord::BrdrWidth),
    DATA_TABLE("brdrcf",    TableCtrlWord::BrdrColor),
    DATA_TABLE("clmrg",     TableCtrlWord::ClMerge),
    DATA_TABLE("brdrn",     TableCtrlWord::BrdrNone),
    DATA_TABLE("brdrd",     TableCtrlWord::BrdrDashed),
    DATA_TABLE("clpadl",    TableCtrlWord::ClPadLeft),
    DATA_TABLE("clpadt",    TableCtrlWord::ClPadTop),
    DATA_TABLE("clpadr",    TableCtrlWord::ClPadRight),
    DATA_TABLE("clpadb",    TableCtrlWord::ClPadBottom),
    DATA_TABLE("trpaddl",   TableCtrlWord::TrPadLeft),
    DATA_TABLE("trpadt",    TableCtrlWord::TrPadTop),
    DATA_TABLE("trpaddr",   TableCtrlWord::TrPadRight),
    DATA_TABLE("trpadb",    TableCtrlWord::TrPadBottom),
    DATA_TABLE("trql",      TableCtrlWord::TrAlignLeft),
    DATA_TABLE("trqc",      TableCtrlWord::TrAlignCenter),
    DATA_TABLE("trqr",      TableCtrlWord::TrAlignRight),
    DATA_TABLE("trleft",    TableCtrlWord::TrLeft),
    DATA_TABLE("trw",       TableCtrlWord::TrWidth),
    DATA_TABLE("trwwidth",  TableCtrlWord::TrWidthValue),
    DATA_TABLE("trftswidth", TableCtrlWord::TrWidthType),
    DATA_TABLE("clwwidth",  TableCtrlWord::ClWidthValue),
    DATA_TABLE("clftswidth", TableCtrlWord::ClWidthType),
    DATA_TABLE("trgaph",     TableCtrlWord::TrGap),
    DATA_TABLE("trbrdrl",   TableCtrlWord::TrBorderLeft),
    DATA_TABLE("trbrdrt",   TableCtrlWord::TrBorderTop),
    DATA_TABLE("trbrdrr",   TableCtrlWord::TrBorderRight),
    DATA_TABLE("trbrdrb",   TableCtrlWord::TrBorderBottom),
    // Paragraph borders: sides and the <brdrk> style set (shared with tables).
    DATA_TABLE("brdrt",     TableCtrlWord::ParaBorderTop),
    DATA_TABLE("brdrb",     TableCtrlWord::ParaBorderBottom),
    DATA_TABLE("brdrl",     TableCtrlWord::ParaBorderLeft),
    DATA_TABLE("brdrr",     TableCtrlWord::ParaBorderRight),
    DATA_TABLE("brdrdb",    TableCtrlWord::BrdrDouble),
    DATA_TABLE("brdrdot",   TableCtrlWord::BrdrDotted),
    DATA_TABLE("brdrhair",  TableCtrlWord::BrdrHairline),
    DATA_TABLE("brdrth",    TableCtrlWord::BrdrThick),
    DATA_TABLE("brdrsh",    TableCtrlWord::BrdrShadow),
    DATA_TABLE("brdrdash",  TableCtrlWord::BrdrDash),
    DATA_TABLE("brsp",      TableCtrlWord::BrdrSpacing),
    DATA_TABLE("box",       TableCtrlWord::ParaBorderBox),
    DATA_TABLE("brdrbtw",   TableCtrlWord::BrdrBetween),
    DATA_TABLE("brdrdashsm", TableCtrlWord::BrdrDashSmall),
    DATA_TABLE("brdrdashd",  TableCtrlWord::BrdrDashDot),
    DATA_TABLE("brdrdashdd", TableCtrlWord::BrdrDashDotDot),
    DATA_TABLE("brdrtriple", TableCtrlWord::BrdrTriple),
    DATA_TABLE("brdrtnthsg", TableCtrlWord::BrdrThickThinSmall),
    DATA_TABLE("brdrthtnsg", TableCtrlWord::BrdrThinThickSmall),
    DATA_TABLE("brdrtnthtnsg", TableCtrlWord::BrdrThinThickThinSmall),
    DATA_TABLE("brdrtnthmg", TableCtrlWord::BrdrThickThinMedium),
    DATA_TABLE("brdrthtnmg", TableCtrlWord::BrdrThinThickMedium),
    DATA_TABLE("brdrtnthtnmg", TableCtrlWord::BrdrThinThickThinMedium),
    DATA_TABLE("brdrtnthlg", TableCtrlWord::BrdrThickThinLarge),
    DATA_TABLE("brdrthtnlg", TableCtrlWord::BrdrThinThickLarge),
    DATA_TABLE("brdrtnthtnlg", TableCtrlWord::BrdrThinThickThinLarge),
    DATA_TABLE("brdrwavy",   TableCtrlWord::BrdrWavy),
    DATA_TABLE("brdrwavydb", TableCtrlWord::BrdrDoubleWavy),
    DATA_TABLE("brdrdashdotstr", TableCtrlWord::BrdrDashDotStr),
    DATA_TABLE("brdremboss", TableCtrlWord::BrdrEmboss),
    DATA_TABLE("brdrengrave", TableCtrlWord::BrdrEngrave),

    // Field controls — recognized in table, handled via string matching in ParseGroup
    DATA_FIELD("field"),
    DATA_FIELD("fldinst"),
    DATA_FIELD("fldrslt"),
    DATA_FIELD("fldrsltpar"),
    DATA_FIELD("fldrsltchr"),
    DATA_FIELD("flddirty"),
    DATA_FIELD("fldedit"),
    DATA_FIELD("fldlock"),

    // Special typographic characters (RE 2.0)
    DATA_SPECIAL("bullet",     0x2022),
    DATA_SPECIAL("emdash",     0x2014),
    DATA_SPECIAL("endash",     0x2013),
    DATA_SPECIAL("lquote",     0x2018),
    DATA_SPECIAL("rquote",     0x2019),
    DATA_SPECIAL("ldblquote",  0x201C),
    DATA_SPECIAL("rdblquote",  0x201D),
    DATA_SPECIAL("tab",        0x0009),
};

#undef DATA
#undef DATA_TABLE
#undef DATA_SPECIAL
#undef DATA_FIELD

const std::array rtfControlTable = std::to_array(rtfControlTableEntries);

namespace {

std::unordered_map<std::string, const RtfControl*> BuildControlMap() {
    std::unordered_map<std::string, const RtfControl*> map;
    map.reserve(rtfControlTable.size());
    for (const RtfControl& ctrl : rtfControlTable) {
        map[ctrl.keyword] = &ctrl;
    }
    return map;
}

} // namespace

const RtfControl* FindControl(const char* keyword) {
    static const std::unordered_map<std::string, const RtfControl*>& controlMap = BuildControlMap();
    auto it = controlMap.find(keyword);
    return (it != controlMap.end()) ? it->second : nullptr;
}

} // namespace Rte
