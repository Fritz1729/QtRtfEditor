#include "RtfParser.h"
#include "RtfParserContext.h"
#include "RtfParserTable.h"

#include "RtfCharset.h"
#include "RtfControl.h"
#include "RtfInputReader.h"

#include "RtfTypes.h"

#include <algorithm>
#include <iterator>
#include <cctype>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <cstddef>
#include <utility>

using namespace std;

namespace Rte {

// Control words of a \pntext fragment, in order, with arguments. Literal
// text (the example number/bullet) is skipped: two fragments with the same
// control words but different literals are the same marker.
static vector<string> PntextControlWords(const string& frag) {
    vector<string> words;
    size_t i = 0;
    while (i < frag.size()) {
        if (frag[i] != '\\') {
            ++i;
            continue;
        }
        size_t start = i;
        ++i;
        if (i < frag.size() && frag[i] == '\'' && i + 2 < frag.size()) {
            i += 3; // \'XX hex escape
        } else if (i < frag.size() && IsAlpha(frag[i])) {
            while (i < frag.size() && IsAlpha(frag[i])) ++i;
            if (i < frag.size() && frag[i] == '-') ++i;
            while (i < frag.size() && IsDigit(frag[i])) ++i;
        } else if (i < frag.size()) {
            ++i; // single-character escape such as \\ or \{
        }
        words.push_back(frag.substr(start, i - start));
    }
    return words;
}

// Keep the format field tables in sync with the control word enums.
static_assert(kRunFormatBoolFields.size() == static_cast<std::size_t>(RtfControl::CharProp::COUNT));
static_assert(kRunFormatIntFields.size() == static_cast<std::size_t>(RtfControl::CharSetProp::COUNT));
static_assert(kParagraphFormatFields.size() == static_cast<std::size_t>(RtfControl::ParaProp::COUNT));

RtfDocument RtfParser::Parse(const string& rtf, int codePage) {
    _doc = RtfDocument{};
    _effectiveCodePage = codePage;
    _input = InputReader(rtf);
    _literalText.clear();
    _tableParser.Reset();
    _currentParagraph = RtfParagraph{};
    _scopes = FormatScopes{};
    _list = ListState{};
    _fieldAnchorHref.clear();
    _pendingParaBorder = PendingParaBorder{};
    _groupDepth = 0;

    Parse();
    FinalizeRun();
    // Flush current paragraph if it has content
    Rte::FlushCurrentParagraph(_doc, _currentParagraph, _scopes, _list);
    // Remove trailing empty paragraphs and table rows from elements
    RemoveTrailingEmptyElements();

    return _doc;
}

void RtfParser::SkipGroup() {
    // The group's own "{" has already been consumed by the caller.
    Rte::SkipGroup(_input);
}

// Border words shared by paragraph and table borders. Outside a table they
// build a paragraph border segment; inside a table the TableParser owns them.
static bool IsParaBorderCtrl(const RtfControl& ctrl) {
    if (ctrl.action != RtfControl::Action::TableControlWord) return false;
    switch (ctrl.value.tableCtrlWord) {
        case RtfControl::TableCtrlWord::ParaBorderTop:
        case RtfControl::TableCtrlWord::ParaBorderBottom:
        case RtfControl::TableCtrlWord::ParaBorderLeft:
        case RtfControl::TableCtrlWord::ParaBorderRight:
        case RtfControl::TableCtrlWord::BrdrSolid:
        case RtfControl::TableCtrlWord::BrdrWidth:
        case RtfControl::TableCtrlWord::BrdrColor:
        case RtfControl::TableCtrlWord::BrdrNone:
        case RtfControl::TableCtrlWord::BrdrDashed:
        case RtfControl::TableCtrlWord::BrdrDouble:
        case RtfControl::TableCtrlWord::BrdrDotted:
        case RtfControl::TableCtrlWord::BrdrHairline:
        case RtfControl::TableCtrlWord::BrdrThick:
        case RtfControl::TableCtrlWord::BrdrShadow:
        case RtfControl::TableCtrlWord::BrdrDash:
        case RtfControl::TableCtrlWord::BrdrSpacing:
        case RtfControl::TableCtrlWord::ParaBorderBox:
        case RtfControl::TableCtrlWord::BrdrBetween:
        case RtfControl::TableCtrlWord::BrdrDashSmall:
        case RtfControl::TableCtrlWord::BrdrDashDot:
        case RtfControl::TableCtrlWord::BrdrDashDotDot:
        case RtfControl::TableCtrlWord::BrdrTriple:
        case RtfControl::TableCtrlWord::BrdrThickThinSmall:
        case RtfControl::TableCtrlWord::BrdrThinThickSmall:
        case RtfControl::TableCtrlWord::BrdrThinThickThinSmall:
        case RtfControl::TableCtrlWord::BrdrThickThinMedium:
        case RtfControl::TableCtrlWord::BrdrThinThickMedium:
        case RtfControl::TableCtrlWord::BrdrThinThickThinMedium:
        case RtfControl::TableCtrlWord::BrdrThickThinLarge:
        case RtfControl::TableCtrlWord::BrdrThinThickLarge:
        case RtfControl::TableCtrlWord::BrdrThinThickThinLarge:
        case RtfControl::TableCtrlWord::BrdrWavy:
        case RtfControl::TableCtrlWord::BrdrDoubleWavy:
        case RtfControl::TableCtrlWord::BrdrDashDotStr:
        case RtfControl::TableCtrlWord::BrdrEmboss:
        case RtfControl::TableCtrlWord::BrdrEngrave:
            return true;
        case RtfControl::TableCtrlWord::Trowd:
        case RtfControl::TableCtrlWord::Cellx:
        case RtfControl::TableCtrlWord::Cell:
        case RtfControl::TableCtrlWord::Row:
        case RtfControl::TableCtrlWord::Intbl:
        case RtfControl::TableCtrlWord::ClShading:
        case RtfControl::TableCtrlWord::ClVertAlignTop:
        case RtfControl::TableCtrlWord::ClVertAlignCenter:
        case RtfControl::TableCtrlWord::ClVertAlignBottom:
        case RtfControl::TableCtrlWord::ClBorderLeft:
        case RtfControl::TableCtrlWord::ClBorderTop:
        case RtfControl::TableCtrlWord::ClBorderRight:
        case RtfControl::TableCtrlWord::ClBorderBottom:
        case RtfControl::TableCtrlWord::ClMerge:
        case RtfControl::TableCtrlWord::ClPadLeft:
        case RtfControl::TableCtrlWord::ClPadTop:
        case RtfControl::TableCtrlWord::ClPadRight:
        case RtfControl::TableCtrlWord::ClPadBottom:
        case RtfControl::TableCtrlWord::TrPadLeft:
        case RtfControl::TableCtrlWord::TrPadTop:
        case RtfControl::TableCtrlWord::TrPadRight:
        case RtfControl::TableCtrlWord::TrPadBottom:
        case RtfControl::TableCtrlWord::TrAlignLeft:
        case RtfControl::TableCtrlWord::TrAlignCenter:
        case RtfControl::TableCtrlWord::TrAlignRight:
        case RtfControl::TableCtrlWord::TrLeft:
        case RtfControl::TableCtrlWord::TrWidth:
        case RtfControl::TableCtrlWord::TrWidthValue:
        case RtfControl::TableCtrlWord::TrWidthType:
        case RtfControl::TableCtrlWord::ClWidthValue:
        case RtfControl::TableCtrlWord::ClWidthType:
        case RtfControl::TableCtrlWord::TrBorderLeft:
        case RtfControl::TableCtrlWord::TrBorderTop:
        case RtfControl::TableCtrlWord::TrBorderRight:
        case RtfControl::TableCtrlWord::TrBorderBottom:
            return false;
        default:
            return false;
    }
}

static TableSide ParaBorderSideFor(RtfControl::TableCtrlWord ctrl) {
    switch (ctrl) {
        case RtfControl::TableCtrlWord::ParaBorderTop: return Side_Top;
        case RtfControl::TableCtrlWord::ParaBorderBottom: return Side_Bottom;
        case RtfControl::TableCtrlWord::ParaBorderLeft: return Side_Left;
        case RtfControl::TableCtrlWord::ParaBorderRight: return Side_Right;
        case RtfControl::TableCtrlWord::Trowd:
        case RtfControl::TableCtrlWord::Cellx:
        case RtfControl::TableCtrlWord::Cell:
        case RtfControl::TableCtrlWord::Row:
        case RtfControl::TableCtrlWord::Intbl:
        case RtfControl::TableCtrlWord::ClShading:
        case RtfControl::TableCtrlWord::ClVertAlignTop:
        case RtfControl::TableCtrlWord::ClVertAlignCenter:
        case RtfControl::TableCtrlWord::ClVertAlignBottom:
        case RtfControl::TableCtrlWord::ClBorderLeft:
        case RtfControl::TableCtrlWord::ClBorderTop:
        case RtfControl::TableCtrlWord::ClBorderRight:
        case RtfControl::TableCtrlWord::ClBorderBottom:
        case RtfControl::TableCtrlWord::BrdrSolid:
        case RtfControl::TableCtrlWord::BrdrWidth:
        case RtfControl::TableCtrlWord::BrdrColor:
        case RtfControl::TableCtrlWord::ClMerge:
        case RtfControl::TableCtrlWord::BrdrNone:
        case RtfControl::TableCtrlWord::BrdrDashed:
        case RtfControl::TableCtrlWord::ClPadLeft:
        case RtfControl::TableCtrlWord::ClPadTop:
        case RtfControl::TableCtrlWord::ClPadRight:
        case RtfControl::TableCtrlWord::ClPadBottom:
        case RtfControl::TableCtrlWord::TrPadLeft:
        case RtfControl::TableCtrlWord::TrPadTop:
        case RtfControl::TableCtrlWord::TrPadRight:
        case RtfControl::TableCtrlWord::TrPadBottom:
        case RtfControl::TableCtrlWord::TrAlignLeft:
        case RtfControl::TableCtrlWord::TrAlignCenter:
        case RtfControl::TableCtrlWord::TrAlignRight:
        case RtfControl::TableCtrlWord::TrLeft:
        case RtfControl::TableCtrlWord::TrWidth:
        case RtfControl::TableCtrlWord::TrWidthValue:
        case RtfControl::TableCtrlWord::TrWidthType:
        case RtfControl::TableCtrlWord::ClWidthValue:
        case RtfControl::TableCtrlWord::ClWidthType:
        case RtfControl::TableCtrlWord::TrBorderLeft:
        case RtfControl::TableCtrlWord::TrBorderTop:
        case RtfControl::TableCtrlWord::TrBorderRight:
        case RtfControl::TableCtrlWord::TrBorderBottom:
        case RtfControl::TableCtrlWord::BrdrDouble:
        case RtfControl::TableCtrlWord::BrdrDotted:
        case RtfControl::TableCtrlWord::BrdrHairline:
        case RtfControl::TableCtrlWord::BrdrThick:
        case RtfControl::TableCtrlWord::BrdrShadow:
        case RtfControl::TableCtrlWord::BrdrDash:
        case RtfControl::TableCtrlWord::BrdrSpacing:
        case RtfControl::TableCtrlWord::ParaBorderBox:
        case RtfControl::TableCtrlWord::BrdrBetween:
        case RtfControl::TableCtrlWord::BrdrDashSmall:
        case RtfControl::TableCtrlWord::BrdrDashDot:
        case RtfControl::TableCtrlWord::BrdrDashDotDot:
        case RtfControl::TableCtrlWord::BrdrTriple:
        case RtfControl::TableCtrlWord::BrdrThickThinSmall:
        case RtfControl::TableCtrlWord::BrdrThinThickSmall:
        case RtfControl::TableCtrlWord::BrdrThinThickThinSmall:
        case RtfControl::TableCtrlWord::BrdrThickThinMedium:
        case RtfControl::TableCtrlWord::BrdrThinThickMedium:
        case RtfControl::TableCtrlWord::BrdrThinThickThinMedium:
        case RtfControl::TableCtrlWord::BrdrThickThinLarge:
        case RtfControl::TableCtrlWord::BrdrThinThickLarge:
        case RtfControl::TableCtrlWord::BrdrThinThickThinLarge:
        case RtfControl::TableCtrlWord::BrdrWavy:
        case RtfControl::TableCtrlWord::BrdrDoubleWavy:
        case RtfControl::TableCtrlWord::BrdrDashDotStr:
        case RtfControl::TableCtrlWord::BrdrEmboss:
        case RtfControl::TableCtrlWord::BrdrEngrave:
            return Side_Undefined;
        default:
            return Side_Undefined;
    }
}

void RtfParser::FlushPendingParaBorder() {
    if (!_pendingParaBorder.active) return;
    BorderStyle style = _pendingParaBorder.style;
    if (style == BorderStyle::None && _pendingParaBorder.width > 0)
        style = BorderStyle::Solid;
    if (style != BorderStyle::None) {
        const auto writeBorder = [&](ParaBorder& border) {
            border.style = style;
            border.width = _pendingParaBorder.width;
            border.colorIndex = _pendingParaBorder.colorIndex;
            border.spacing = _pendingParaBorder.spacing;
        };
        if (_pendingParaBorder.allSides) {
            for (ParaBorder& border : _scopes.para.borders) writeBorder(border);
        } else if (_pendingParaBorder.side != Side_Undefined) {
            writeBorder(_scopes.para.borders[static_cast<size_t>(_pendingParaBorder.side)]);
        }
    }
    _pendingParaBorder = PendingParaBorder{};
}

void RtfParser::HandleParaBorderCtrl(RtfControl::TableCtrlWord ctrl, int arg) {
    if (ctrl == RtfControl::TableCtrlWord::BrdrBetween) {
        FlushPendingParaBorder();
        _scopes.para.borderBetween = true;
        return;
    }
    const TableSide side = ParaBorderSideFor(ctrl);
    if (side != Side_Undefined || ctrl == RtfControl::TableCtrlWord::ParaBorderBox) {
        FlushPendingParaBorder();
        _pendingParaBorder.active = true;
        _pendingParaBorder.side = side;
        _pendingParaBorder.allSides = (ctrl == RtfControl::TableCtrlWord::ParaBorderBox);
        _pendingParaBorder.style = BorderStyle::None;
        _pendingParaBorder.width = 0;
        _pendingParaBorder.colorIndex = 0;
        _pendingParaBorder.spacing = 0;
        return;
    }
    if (!_pendingParaBorder.active) return;
    switch (ctrl) {
        case RtfControl::TableCtrlWord::BrdrSolid: _pendingParaBorder.style = BorderStyle::Solid; break;
        case RtfControl::TableCtrlWord::BrdrDouble: _pendingParaBorder.style = BorderStyle::Double; break;
        case RtfControl::TableCtrlWord::BrdrDotted: _pendingParaBorder.style = BorderStyle::Dotted; break;
        case RtfControl::TableCtrlWord::BrdrHairline: _pendingParaBorder.style = BorderStyle::Hairline; break;
        case RtfControl::TableCtrlWord::BrdrThick: _pendingParaBorder.style = BorderStyle::Thick; break;
        case RtfControl::TableCtrlWord::BrdrShadow: _pendingParaBorder.style = BorderStyle::Shadow; break;
        case RtfControl::TableCtrlWord::BrdrDashed:
        case RtfControl::TableCtrlWord::BrdrDash: _pendingParaBorder.style = BorderStyle::Dashed; break;
        case RtfControl::TableCtrlWord::BrdrNone: _pendingParaBorder.style = BorderStyle::None; break;
        case RtfControl::TableCtrlWord::BrdrDashSmall: _pendingParaBorder.style = BorderStyle::DashSmall; break;
        case RtfControl::TableCtrlWord::BrdrDashDot: _pendingParaBorder.style = BorderStyle::DashDot; break;
        case RtfControl::TableCtrlWord::BrdrDashDotDot: _pendingParaBorder.style = BorderStyle::DashDotDot; break;
        case RtfControl::TableCtrlWord::BrdrTriple: _pendingParaBorder.style = BorderStyle::Triple; break;
        case RtfControl::TableCtrlWord::BrdrThickThinSmall: _pendingParaBorder.style = BorderStyle::ThickThinSmall; break;
        case RtfControl::TableCtrlWord::BrdrThinThickSmall: _pendingParaBorder.style = BorderStyle::ThinThickSmall; break;
        case RtfControl::TableCtrlWord::BrdrThinThickThinSmall: _pendingParaBorder.style = BorderStyle::ThinThickThinSmall; break;
        case RtfControl::TableCtrlWord::BrdrThickThinMedium: _pendingParaBorder.style = BorderStyle::ThickThinMedium; break;
        case RtfControl::TableCtrlWord::BrdrThinThickMedium: _pendingParaBorder.style = BorderStyle::ThinThickMedium; break;
        case RtfControl::TableCtrlWord::BrdrThinThickThinMedium: _pendingParaBorder.style = BorderStyle::ThinThickThinMedium; break;
        case RtfControl::TableCtrlWord::BrdrThickThinLarge: _pendingParaBorder.style = BorderStyle::ThickThinLarge; break;
        case RtfControl::TableCtrlWord::BrdrThinThickLarge: _pendingParaBorder.style = BorderStyle::ThinThickLarge; break;
        case RtfControl::TableCtrlWord::BrdrThinThickThinLarge: _pendingParaBorder.style = BorderStyle::ThinThickThinLarge; break;
        case RtfControl::TableCtrlWord::BrdrWavy: _pendingParaBorder.style = BorderStyle::Wavy; break;
        case RtfControl::TableCtrlWord::BrdrDoubleWavy: _pendingParaBorder.style = BorderStyle::DoubleWavy; break;
        case RtfControl::TableCtrlWord::BrdrDashDotStr: _pendingParaBorder.style = BorderStyle::DashDotStr; break;
        case RtfControl::TableCtrlWord::BrdrEmboss: _pendingParaBorder.style = BorderStyle::Emboss; break;
        case RtfControl::TableCtrlWord::BrdrEngrave: _pendingParaBorder.style = BorderStyle::Engrave; break;
        case RtfControl::TableCtrlWord::BrdrWidth:
            if (arg >= 0) _pendingParaBorder.width = arg;
            break;
        case RtfControl::TableCtrlWord::BrdrColor:
            if (arg >= 0) _pendingParaBorder.colorIndex = arg;
            break;
        case RtfControl::TableCtrlWord::BrdrSpacing:
            if (arg >= 0) _pendingParaBorder.spacing = arg;
            break;
        // Sides, \box and \brdrbtw are handled before this switch; all
        // remaining table words have no paragraph-border meaning.
        case RtfControl::TableCtrlWord::Trowd:
        case RtfControl::TableCtrlWord::Cellx:
        case RtfControl::TableCtrlWord::Cell:
        case RtfControl::TableCtrlWord::Row:
        case RtfControl::TableCtrlWord::Intbl:
        case RtfControl::TableCtrlWord::ClShading:
        case RtfControl::TableCtrlWord::ClVertAlignTop:
        case RtfControl::TableCtrlWord::ClVertAlignCenter:
        case RtfControl::TableCtrlWord::ClVertAlignBottom:
        case RtfControl::TableCtrlWord::ClBorderLeft:
        case RtfControl::TableCtrlWord::ClBorderTop:
        case RtfControl::TableCtrlWord::ClBorderRight:
        case RtfControl::TableCtrlWord::ClBorderBottom:
        case RtfControl::TableCtrlWord::ClMerge:
        case RtfControl::TableCtrlWord::ClPadLeft:
        case RtfControl::TableCtrlWord::ClPadTop:
        case RtfControl::TableCtrlWord::ClPadRight:
        case RtfControl::TableCtrlWord::ClPadBottom:
        case RtfControl::TableCtrlWord::TrPadLeft:
        case RtfControl::TableCtrlWord::TrPadTop:
        case RtfControl::TableCtrlWord::TrPadRight:
        case RtfControl::TableCtrlWord::TrPadBottom:
        case RtfControl::TableCtrlWord::TrAlignLeft:
        case RtfControl::TableCtrlWord::TrAlignCenter:
        case RtfControl::TableCtrlWord::TrAlignRight:
        case RtfControl::TableCtrlWord::TrLeft:
        case RtfControl::TableCtrlWord::TrWidth:
        case RtfControl::TableCtrlWord::TrWidthValue:
        case RtfControl::TableCtrlWord::TrWidthType:
        case RtfControl::TableCtrlWord::ClWidthValue:
        case RtfControl::TableCtrlWord::ClWidthType:
        case RtfControl::TableCtrlWord::TrBorderLeft:
        case RtfControl::TableCtrlWord::TrBorderTop:
        case RtfControl::TableCtrlWord::TrBorderRight:
        case RtfControl::TableCtrlWord::TrBorderBottom:
        case RtfControl::TableCtrlWord::ParaBorderTop:
        case RtfControl::TableCtrlWord::ParaBorderBottom:
        case RtfControl::TableCtrlWord::ParaBorderLeft:
        case RtfControl::TableCtrlWord::ParaBorderRight:
        case RtfControl::TableCtrlWord::ParaBorderBox:
        case RtfControl::TableCtrlWord::BrdrBetween:
            break;
    }
}

void RtfParser::Dispatch(const RtfControl& ctrl, int arg) {
    if (!IsParaBorderCtrl(ctrl)) FlushPendingParaBorder();
    switch (ctrl.action) {
    case RtfControl::Action::ToggleCharProp: {
        FinalizeRun();
        // arg < 0 = no argument provided → treat as on
        bool on = (arg >= 0) ? (arg != 0) : true;
        const auto idx = static_cast<std::size_t>(std::to_underlying(ctrl.value.charProp));
        if (idx < kRunFormatBoolFields.size())
            _scopes.format.*kRunFormatBoolFields[idx].member = on;
        // Enabling superscript disables subscript.
        if (ctrl.value.charProp == RtfControl::CharProp::Superscript && on)
            _scopes.format.subscript = false;
        break;
    }
    case RtfControl::Action::SetCharProp: {
        FinalizeRun();
        if (arg < 0) break;
        const auto idx = static_cast<std::size_t>(std::to_underlying(ctrl.value.charSetProp));
        if (idx >= kRunFormatIntFields.size()) break;
        const RunFormatIntField& field = kRunFormatIntFields[idx];
        if (field.member) {
            _scopes.format.*field.member = arg;
        } else if (strcmp(ctrl.keyword, "listid") == 0) {
            _list.listId = arg;
            auto it = _list.listIdToStyle.find(arg);
            _list.listStyle = (it != _list.listIdToStyle.end()) ? it->second : RtfListStyle::Number;
        }
        break;
    }
    case RtfControl::Action::SetParaProp: {
        const auto idx = static_cast<std::size_t>(std::to_underlying(ctrl.value.paraProp));
        if (idx >= kParagraphFormatFields.size()) break;
        const ParagraphFormatField& field = kParagraphFormatFields[idx];
        switch (field.kind) {
        case ParaFieldKind::Member:
            if (!field.nonNegativeOnly || arg >= 0)
                _scopes.para.*field.member = arg;
            break;
        case ParaFieldKind::TabStop:
            if (arg >= 0) {
                _scopes.para.tabStops.emplace_back(arg, _scopes.tabAlign, _scopes.tabLeader);
                _scopes.tabAlign = Qt::AlignLeft;
                _scopes.tabLeader = TabLeader::None;
            }
            break;
        case ParaFieldKind::ListLevel:
            if (arg >= 0) _list.listLevel = arg;
            break;
        }
        break;
    }
    case RtfControl::Action::SetParaFlag: {
        const bool on = (arg >= 0) ? (arg != 0) : true;
        switch (ctrl.value.paraFlag) {
        case RtfControl::ParaFlag::Keep: _scopes.para.keep = on; break;
        case RtfControl::ParaFlag::KeepNext: _scopes.para.keepNext = on; break;
        case RtfControl::ParaFlag::NoWidCtlPar: _scopes.para.noWidCtlPar = on; break;
        case RtfControl::ParaFlag::NoLine: _scopes.para.noLine = on; break;
        case RtfControl::ParaFlag::COUNT:
        default: break;
        }
        break;
    }
    case RtfControl::Action::SetParaShadingPattern: {
        _scopes.para.shadingPattern =
            static_cast<ParaShadingPattern>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::SetParaDirection: {
        _scopes.para.layoutDirection = static_cast<Qt::LayoutDirection>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::SetCharDirection: {
        FinalizeRun();
        _scopes.format.layoutDirection = static_cast<Qt::LayoutDirection>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::ClearSuperSub: {
        FinalizeRun();
        _scopes.format.superscript = false;
        _scopes.format.subscript = false;
        break;
    }
    case RtfControl::Action::SetAlignment: {
        _scopes.para.alignment = static_cast<Qt::Alignment>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::SetTabAlign: {
        _scopes.tabAlign = static_cast<Qt::Alignment>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::SetTabLeader: {
        _scopes.tabLeader = static_cast<TabLeader>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::SetUlStyle: {
        FinalizeRun();
        const RtfUnderlineStyle style = static_cast<RtfUnderlineStyle>(ctrl.value.raw);
        if (style == RtfUnderlineStyle::NoUnderline) {
            _scopes.format.underlineStyle = RtfUnderlineStyle::NoUnderline;
            _scopes.format.underline = false;
        } else if (style == RtfUnderlineStyle::Single && arg == 0) {
            _scopes.format.underlineStyle = RtfUnderlineStyle::NoUnderline;
            _scopes.format.underline = false;
        } else {
            _scopes.format.underlineStyle = style;
            _scopes.format.underline = (style != RtfUnderlineStyle::NoUnderline);
        }
        break;
    }
    case RtfControl::Action::SetCapitalization: {
        FinalizeRun();
        _scopes.format.capitalization = static_cast<QFont::Capitalization>(ctrl.value.raw);
        break;
    }
    case RtfControl::Action::EmitParagraph:
        if (_tableParser.InCell()) {
            FinalizeRun();
        } else {
            HandleParagraph();
        }
        return;

    case RtfControl::Action::HeaderControl:
        break;
    case RtfControl::Action::HeaderMetadata:
        if (strcmp(ctrl.keyword, "pard") == 0) {
            _scopes.para = ParagraphFormat{};
            ResetListAndTabState(_scopes, _list);
            return;
        }
        if (strcmp(ctrl.keyword, "plain") == 0) {
            FinalizeRun();
            _scopes.format = RtfRunFormat{};
            return;
        }
        if (strcmp(ctrl.keyword, "uc") == 0) {
            _scopes.uc = (arg >= 0) ? arg : 1;
            _doc.ucByteCount = _scopes.uc;
            return;
        }
        if (strcmp(ctrl.keyword, "deflang") == 0) {
            if (arg >= 0) _doc.defaultLangId = arg;
            return;
        }
        if (strcmp(ctrl.keyword, "viewkind") == 0) {
            if (arg >= 0) _doc.viewKind = arg;
            return;
        }
        if (strcmp(ctrl.keyword, "ansicpg") == 0) {
            if (arg >= 0) {
                _effectiveCodePage = arg;
                _doc.oCodePage = arg;
            }
            return;
        }
        if (strcmp(ctrl.keyword, "fbidis") == 0) {
            _doc.firstBidi = true;
            return;
        }
        break;
    case RtfControl::Action::TableControl:
        break;
    case RtfControl::Action::TableControlWord:
        if (!_tableParser.InTable() && IsParaBorderCtrl(ctrl)) {
            HandleParaBorderCtrl(ctrl.value.tableCtrlWord, arg);
            return;
        }
        if (ctrl.value.tableCtrlWord == RtfControl::TableCtrlWord::Trowd) {
            if (!_tableParser.InTable()) {
                FinalizeRun();
                if (ParagraphHasNonWhitespaceContent(_currentParagraph)) {
                    Rte::FlushCurrentParagraph(_doc, _currentParagraph, _scopes, _list);
                }
            }
        } else if (ctrl.value.tableCtrlWord == RtfControl::TableCtrlWord::Intbl) {
            FinalizeRun();
        } else if (ctrl.value.tableCtrlWord == RtfControl::TableCtrlWord::Cell
                 || ctrl.value.tableCtrlWord == RtfControl::TableCtrlWord::Row) {
            if (_tableParser.InCell()) {
                FinalizeRun();
            }
        }
        _tableParser.HandleControl(ctrl.value.tableCtrlWord, arg);
        return;
    case RtfControl::Action::GroupPersistent:
        if (strcmp(ctrl.keyword, "deff") == 0) {
            if (arg >= 0) _scopes.deff = arg;
        } else if (strcmp(ctrl.keyword, "deftab") == 0) {
            if (arg >= 0) _scopes.deftab = arg;
        }
        break;
    case RtfControl::Action::FieldControl:
        break;
    case RtfControl::Action::SpecialChar:
        AppendUtf8(ctrl.value.specialChar);
        break;
    case RtfControl::Action::Unknown:
        break;
    }
}

void RtfParser::HandleParagraph() {
    if (_tableParser.InTable()) {
        _tableParser.FlushOnParagraph();
    }
    FinalizeRun();
    Rte::FlushCurrentParagraph(_doc, _currentParagraph, _scopes, _list);
    // Create paragraph for content that follows.
    // \par resets tab stops and list state (paragraph-local) but preserves
    // alignment, indents, and spacing (which persist across paragraphs).
    _currentParagraph = {};
    _scopes.para.tabStops.clear();
    ResetListAndTabState(_scopes, _list);
}

void RtfParser::RemoveTrailingEmptyElements() {
    while (!_doc.elements.empty()) {
        bool hasText = visit([](const auto& elem) -> bool {
            using T = decay_t<decltype(elem)>;
            if constexpr (is_same_v<T, RtfParagraph>) return ParagraphHasNonWhitespaceContent(elem);
            else if constexpr (is_same_v<T, RtfTableRowEntry>) return TableRowHasNonWhitespaceContent(elem);
            else return true;
        }, _doc.elements.back());
        if (!hasText) _doc.elements.pop_back();
        else break;
    }
}

void RtfParser::Parse() {
    while (!_input.IsEof()) {
        _input.CheckIteration();
        char c = _input.Peek();
        if (c == '{') {
            ParseGroup();
        } else if (c == '}') {
            // Group closing — handled by ParseGroup
            break;
        } else if (c == '\\') {
            ParseControl();
        } else if (IsPrintable(c)) {
            AccumulateLiteral(c);
        } else {
            _input.Advance();
        }
    }
    // Flush pending table row at end of input (outermost parse only)
    if (_tableParser.InTable() && _input.IsEof()) {
        _tableParser.FlushOnEof();
    }
    if (_groupDepth == 0) FlushPendingParaBorder();
}

void RtfParser::ParseGroup() {
    _input.SkipAs('{');
    {
        ParserScope scope{*this};

        _input.SkipWhitespace();
        if (_input.ConsumeMatch("\\colortbl")) {
            _input.SkipDigits();
            _input.SkipWhitespace();
            ParseColortbl(_input, _doc);
            return;
        }
        if (_input.ConsumeMatch("\\fonttbl")) {
            _input.SkipDigits();
            _input.SkipWhitespace();
            ParseFonttbl(_input, _doc);
            return;
        }

        if (_input.ConsumeMatch("\\listtable")) {
            _input.SkipWhitespace();
            ParseListtable(_input, _list);
            return;
        }

        if (_input.ConsumeMatch("\\pict")) {
            _input.SkipWhitespace();
            ParsePict(_input, _doc, _currentParagraph, _scopes, _list);
            return;
        }

        if (_input.ConsumeMatch("\\field")) {
            _input.SkipWhitespace();
            ParseField();
            return;
        }

        if (_input.ConsumeMatch("\\pntext")) {
            // A fresh ParserScope is active, so the current format is the state
            // carried into the group. Snapshot it for export (the marker's inline
            // changes stay in the raw fragment; only this opening state is lost
            // otherwise).
            _currentParagraph.pntextOpenFormat = _scopes.format;
            // Some writers emit \pntext twice for one paragraph (once before
            // \pard, once inside it), differing only in the example literal.
            // Such a duplicate is dropped below; the last group wins.
            bool hadPrev = !_currentParagraph.pntextRtf.empty();
            string prevFrag = _currentParagraph.pntextRtf;
            size_t prevRunCount = _currentParagraph.runs.size();
            bool onlyPntextRuns = std::all_of(_currentParagraph.runs.begin(),
                                              _currentParagraph.runs.end(),
                                              [](const RtfRun& run) { return run.format.inPntext; });
            // Capture raw RTF fragment for roundtrip preservation, then parse content normally
            _input.SkipDigits();
            _input.SkipWhitespace();
            size_t fragStart = _input.Pos();
            _scopes.format.inPntext = true;
            Parse();
            FinalizeRun();
            _scopes.format.inPntext = false;
            string frag = _input.Substring(fragStart, _input.Pos());
            if (hadPrev && onlyPntextRuns && PntextControlWords(frag) == PntextControlWords(prevFrag)) {
                _currentParagraph.runs.erase(_currentParagraph.runs.begin(),
                                             _currentParagraph.runs.begin() + static_cast<std::ptrdiff_t>(prevRunCount));
            }
            _currentParagraph.pntextRtf = frag;
            _input.SkipAs('}');
            return;
        }

        // Check for star-prefixed (destination) group: {\*\word ...}
        // RTF spec: unknown destinations starting with \* are silently ignored
        string destWord = _input.ReadStarDestWord();
        if (!destWord.empty() && !FindControl(destWord.c_str())) {
            SkipGroup();
            return;
        }

        // Unknown group — parse contents normally
        Parse();
    }

    _input.SkipAs('}');
}

void RtfParser::PushState() {
    _scopes.enterScope();
}

void RtfParser::RestoreState() {
    FinalizeRun();
    FlushPendingParaBorder();
    // Save document-level group-persistent values when exiting outermost group
    if (_groupDepth == 1) {
        _doc.defaultFontIndex = _scopes.deff;
        _doc.defaultTabStopTwips = _scopes.deftab;
    }
    _scopes.leaveScope();
    if (_groupDepth > 0) _groupDepth--;
}

void RtfParser::ParseControl() {
    _input.SkipAs('\\');

    if (_input.IsEof())
        throw std::runtime_error("unexpected end of input after '\\'");

    char c = _input.Peek();

    if (IsDigit(c)) {
        _input.SkipAs(c);
    } else if (c == '{') {
        _input.SkipAs('{');
        _literalText += '{';
    } else if (c == '}') {
        _input.SkipAs('}');
        _literalText += '}';
    } else if (c == '\\') {
        // Escaped literal backslash.
        // RTF spec: \ followed by { or } produces the literal character
        // (e.g. backslash-brace), handled as single units so { doesn't
        // start a group.
        _literalText += '\\';
        if (_input.PeekIs('{', 1)) {
            _literalText += '{';
            _input.AdvanceBy(2);
        } else if (_input.PeekIs('}', 1)) {
            _literalText += '}';
            _input.AdvanceBy(2);
        } else {
            _input.SkipAs('\\');
        }
    } else if (c == 't') {
        // Tab character — only if not followed by more word chars (\trowd etc.)
        if (_input.IsEof() || !_input.PeekIf(IsAlpha, 1)) {
            _input.SkipAs('t');
            _literalText += static_cast<char>(9);
            // Consume space delimiter for \t
            if (!_input.IsEof() && _input.PeekIs(' ')) _input.SkipAs(' ');
        } else {
            ParseControlWord();
            // ParseControlWord already consumes the delimiter
        }
    } else if (c == '~') {
        // Non-breaking space
        _input.SkipAs('~');
        AppendUtf8(0x00A0);
    } else if (c == '\'') {
        // Hex escape: \\'hh — charset-aware decoding
        _input.SkipAs('\'');
        int val = 0;
        for (int h = 0; h < 2; ++h) {
            val = val * 16 + HexCharValue(_input.Advance());
        }
        int fcharset = 0;
        string fontFamily;
        int fi = _scopes.format.fontIndex;
        if (fi >= 0 && fi < ssize(_doc.fonts)) {
            fcharset = _doc.fonts[static_cast<size_t>(fi)].fcharset;
            fontFamily = _doc.fonts[static_cast<size_t>(fi)].family;
        }
        AppendUtf8(static_cast<uint32_t>(MapHexByteToCodepoint(val, fcharset, _effectiveCodePage, fontFamily)));
    } else if ((c == 'u' || c == 'U') && !_input.IsEof() && (_input.PeekIf(IsDigit, 1) || _input.PeekIs('-', 1))) {
        // Unicode escape: \uNNN? (only if 'u' is immediately followed by digit)
        ParseUnicodeEscape();
    } else {
        ParseControlWord();
    }
}

void RtfParser::ParseControlWord() {
    auto [word, arg] = ParseControlWordWithArg(_input);
    if (word.empty()) {
        // Consume lone \* — RTF star modifier, no-op when not followed by a control word
        _input.AdvanceIf('*');
        return;
    }
    ProcessControlWord(word, arg);
}

void RtfParser::ParseUnicodeEscape() {
    // Guard at entry already verified current char is 'u' or 'U'
    _input.Advance();
    bool negative = false;
    if (!_input.IsEof() && _input.PeekIs('-')) {
        negative = true;
        _input.SkipAs('-');
    }
    int val = _input.ReadDecimalDigits();
    if (negative) val = -val;

    // Convert UTF-16 to UTF-8
    int cp = val;
    if (cp < 0) cp += 65536;  // normalize negative UTF-16 values
    if (cp < 0 || cp > 0x10FFFF)
        throw std::runtime_error("invalid unicode escape");
    if (cp >= 0xD800 && cp <= 0xDBFF) {
        // High surrogate — the low surrogate follows in the next \u. When
        // the next \u is not immediate, this escape's \ucN fallback bytes
        // come first and must be skipped before looking for it.
        if (!_input.PeekIs("\\u")) {
            for (int i = 0; i < _scopes.uc && !_input.IsEof(); ++i) {
                _input.Advance();
            }
        }
        if (!_input.PeekIs("\\u"))
            throw std::runtime_error("unpaired high surrogate in unicode escape");
        _input.AdvanceBy(2);
        bool lowNegative = false;
        if (!_input.IsEof() && _input.PeekIs('-')) {
            lowNegative = true;
            _input.SkipAs('-');
        }
        if (!_input.PeekIf(IsDigit))
            throw std::runtime_error("invalid low surrogate in unicode escape");
        int low = _input.ReadDecimalDigits();
        if (lowNegative) low = -low;
        if (low < 0) low += 65536;  // normalize negative UTF-16 values
        if (low < 0xDC00 || low > 0xDFFF)
            throw std::runtime_error("invalid low surrogate in unicode escape");
        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
        throw std::runtime_error("unpaired low surrogate in unicode escape");
    }
    AppendUtf8(static_cast<uint32_t>(cp));

    // Skip \ucN fallback bytes (alternate ANSI encoding after \uXXXX)
    // RTF spec: \ucN sets how many bytes follow \uNNNN for backward compat
    for (int i = 0; i < _scopes.uc && !_input.IsEof(); ++i) {
        _input.Advance();
    }
}

void RtfParser::ParseField() {
    // {\field{\*\fldinst HYPERLINK "URL"}{\*\fldrslt display text}}
    _fieldAnchorHref.clear();

    while (!_input.IsEof() && !_input.PeekIs('}')) {
        _input.CheckIteration();

        if (_input.PeekIs('{')) {
            _input.SkipAs('{');

            // Check for star-prefixed sub-group: {\*\word ...}
            _input.SkipWhitespace();
            if (_input.PeekIs("\\*")) {
                string destWord = _input.ReadStarDestWord();
                if (destWord == "fldinst") {
                    ParseFldInst();
                } else if (destWord == "fldrslt") {
                    ParseFldRslt();
                } else {
                    SkipGroup();
                }
            } else {
                SkipGroup();
            }
        } else if (_input.PeekIs('\\')) {
            // Control word at field level — skip
            ParseControl();
            while (!_input.IsEof() && !_input.PeekIs('}') && IsWhitespace(_input.Peek())) {
                _input.Advance();
            }
        } else {
            _input.Advance();
        }
    }

    _input.SkipAs('}');
    string savedText = _literalText;
    bool savedIsAnchor = _scopes.format.isAnchor;
    string savedHref = _scopes.format.anchorHref;
    _literalText.clear();

    // Finalize accumulated text with anchor format
    if (!savedText.empty()) {
        RtfRunFormat runFmt = _scopes.format;
        if (savedIsAnchor) {
            runFmt.isAnchor = true;
            runFmt.anchorHref = savedHref;
        }
        AppendRun(savedText, runFmt);
    }

    _fieldAnchorHref.clear();
}

void RtfParser::ParseFldInst() {
    // {\*\fldinst HYPERLINK "URL"}
    // Collect instruction text to extract HYPERLINK target
    string inst;
    while (!_input.IsEof() && !_input.PeekIs('}')) {
        _input.CheckIteration();
        if (_input.PeekIs('\\')) {
            _input.SkipAs('\\');
            if (!_input.IsEof()) {
                char c = _input.Peek();
                if (c == '\\') { _input.SkipAs('\\'); inst += '\\'; }
                else if (c == '{') { _input.SkipAs('{'); inst += '{'; }
                else if (c == '}') { _input.SkipAs('}'); inst += '}'; }
                else if (c == '_') {
                    // RTF escape: \_ produces literal space
                    _input.SkipAs('_');
                    inst += ' ';
                }
                else {
                    // Control word in instruction — read it
                    auto [w, _] = _input.ReadControlWord();
                    inst += w;
                }
            }
        } else {
            inst += _input.Advance();
        }
    }
    _input.SkipAs('}');
    // Also handle HYPERLINK \\bkmk3 Name (internal bookmark reference)
    string lowerInst;
    lowerInst.reserve(inst.size());
    transform(inst.begin(), inst.end(), back_inserter(lowerInst),
        [](char c) { return ToLowerAscii(c); });

    size_t hyperlinkPos = lowerInst.find("hyperlink");
    if (hyperlinkPos != string::npos) {
        size_t afterHyperlink = hyperlinkPos + 9;
        // Skip whitespace
        while (afterHyperlink < inst.size() && inst[afterHyperlink] == ' ') afterHyperlink++;
        if (afterHyperlink < inst.size()) {
            if (inst[afterHyperlink] == '"') {
                // Quoted URL: HYPERLINK "https://..."
                size_t start = afterHyperlink + 1;
                size_t end = inst.find('"', start);
                if (end != string::npos) {
                    string rawUrl = inst.substr(start, end - start);
                    // Unescape RTF escapes in URL
                    _fieldAnchorHref = UnescapeRtfString(rawUrl);
                }
            } else if (inst[afterHyperlink] == '\\') {
                // Internal bookmark: HYPERLINK \bkmk3 Name
                // For now, treat \bkmk as bookmark reference
                size_t skip = afterHyperlink + 1;
                while (skip < inst.size() && IsAlpha(inst[skip])) skip++;
                while (skip < inst.size() && (inst[skip] == ' ' || inst[skip] == '_')) skip++;
                _fieldAnchorHref = string("#") + inst.substr(skip);
            } else {
                // Unquoted URL — rare but possible
                size_t start = afterHyperlink;
                size_t end = start;
                while (end < inst.size() && inst[end] != ' ' && inst[end] != '\t') end++;
                _fieldAnchorHref = inst.substr(start, end - start);
            }
        }
    }
}

void RtfParser::ParseFldRslt() {
    // {\*\fldrslt display text}
    // Parse content as normal text, but apply anchor format to all runs
    if (!_fieldAnchorHref.empty()) {
        _scopes.format.isAnchor = true;
        _scopes.format.anchorHref = _fieldAnchorHref;
    }

    // Parse content normally
    Parse();

    _input.SkipAs('}');
}

string RtfParser::UnescapeRtfString(const string& s) {
    string result;
    result.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char next = s[i + 1];
            if (next == '\\' || next == '{' || next == '}') {
                result += next;
                i += 2;
            } else if (next == '_') {
                result += ' ';
                i += 2;
            } else {
                result += s[i++];
            }
        } else {
            result += s[i++];
        }
    }
    return result;
}

void RtfParser::ProcessControlWord(const string& word, int arg) {
    // Table group markers (should have been caught in parseGroup)
    if (word == "colortbl" || word == "fonttbl") return;
    // Star prefix: only meaningful as part of destination {\*\word}
    if (word == "*") return;

    const RtfControl* ctrl = FindControl(word.c_str());
    if (ctrl) {
        Dispatch(*ctrl, arg);
    } else {
        // Unknown tag — record for preservation
        RecordUnknownTag(_doc, word, arg);
    }
}

void RtfParser::AccumulateLiteral(char c) {
    _literalText += c;
    _input.Advance();
}

void RtfParser::AppendRun(std::string text, const RtfRunFormat& format) {
    if (_tableParser.InCell()) {
        _tableParser.MutableCellRuns().emplace_back(std::move(text), format);
    } else {
        _currentParagraph.runs.emplace_back(std::move(text), format);
    }
}

void RtfParser::FinalizeRun() {
    if (_literalText.empty()) return;
    AppendRun(std::move(_literalText), _scopes.format);
}

void RtfParser::AppendUtf8(uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        throw std::runtime_error("invalid unicode codepoint");
    if (cp < 0x80) {
        _literalText += static_cast<char>(cp);
    } else if (cp < 0x800) {
        _literalText += static_cast<char>(0xC0 | (cp >> 6));
        _literalText += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        _literalText += static_cast<char>(0xE0 | (cp >> 12));
        _literalText += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        _literalText += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        _literalText += static_cast<char>(0xF0 | (cp >> 18));
        _literalText += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        _literalText += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        _literalText += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

} // namespace Rte
