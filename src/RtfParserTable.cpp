#include "RtfParserTable.h"
#include "RtfParserContext.h"

#include <stdexcept>

namespace Rte {

namespace {

static_assert(static_cast<int>(RtfControl::TableCtrlWord::ClVertAlignCenter) -
              static_cast<int>(RtfControl::TableCtrlWord::ClVertAlignTop) == 1);
static_assert(static_cast<int>(RtfControl::TableCtrlWord::ClVertAlignBottom) -
              static_cast<int>(RtfControl::TableCtrlWord::ClVertAlignCenter) == 1);

constexpr TableSide CtrlWordToSide(RtfControl::TableCtrlWord ctrl) {
    if (ctrl == RtfControl::TableCtrlWord::ClBorderLeft ||
        ctrl == RtfControl::TableCtrlWord::ClPadLeft ||
        ctrl == RtfControl::TableCtrlWord::TrPadLeft ||
        ctrl == RtfControl::TableCtrlWord::TrBorderLeft) {
        return Side_Left;
    }
    if (ctrl == RtfControl::TableCtrlWord::ClBorderTop ||
        ctrl == RtfControl::TableCtrlWord::ClPadTop ||
        ctrl == RtfControl::TableCtrlWord::TrPadTop ||
        ctrl == RtfControl::TableCtrlWord::TrBorderTop) {
        return Side_Top;
    }
    if (ctrl == RtfControl::TableCtrlWord::ClBorderRight ||
        ctrl == RtfControl::TableCtrlWord::ClPadRight ||
        ctrl == RtfControl::TableCtrlWord::TrPadRight ||
        ctrl == RtfControl::TableCtrlWord::TrBorderRight) {
        return Side_Right;
    }
    if (ctrl == RtfControl::TableCtrlWord::ClBorderBottom ||
        ctrl == RtfControl::TableCtrlWord::ClPadBottom ||
        ctrl == RtfControl::TableCtrlWord::TrPadBottom ||
        ctrl == RtfControl::TableCtrlWord::TrBorderBottom) {
        return Side_Bottom;
    }
    return Side_Undefined;
}

} // namespace

bool TableParser::InTable() const { return _inTable; }
bool TableParser::InCell() const { return _inCell; }

void TableParser::Reset() {
    _inTable = false;
    _inRow = false;
    _inCell = false;
    _currentCellIndex = 0;
    _currentRow = {};
    _currentCellRuns.clear();
    _currentCellFormat = {};
    ResetPendingBorder();
}

void TableParser::HandleControl(RtfControl::TableCtrlWord ctrl, int arg) {
    switch (ctrl) {
    case RtfControl::TableCtrlWord::Trowd:
        if (_inRow) {
            throw std::runtime_error("nested tables are not supported");
        }
        if (!_inTable) {
            _inTable = true;
        }
        _inRow = true;
        _inCell = false;
        _currentCellIndex = 0;
        _currentCellRuns.clear();
        _currentCellFormat = {};
        ResetPendingBorder();
        _currentRow = {};
        _currentRow.tableAlignment = Qt::AlignLeft;
        break;

    case RtfControl::TableCtrlWord::Cellx:
        if (arg >= 0) {
            _currentRow.cellxPositions.push_back(arg);
        }
        break;

    case RtfControl::TableCtrlWord::Intbl:
        _inCell = true;
        _currentCellRuns.clear();
        break;

    case RtfControl::TableCtrlWord::Cell:
        if (_inCell) {
            CloseCell();
            // \cell ends the current cell and starts the next one; only
            // \row or a new \trowd leaves cell state. A stray \cell while
            // not in a cell (ragged input) stays a no-op.
            _inCell = true;
        }
        _currentCellIndex++;
        _currentCellFormat = {};
        ResetPendingBorder();
        break;

    case RtfControl::TableCtrlWord::Row:
        // Only close a cell that actually accumulated runs: after a \cell the
        // next cell is open but still empty, and \row must not add a phantom.
        if (_inCell && !_currentCellRuns.empty()) {
            CloseCell();
        }
        _inCell = false;
        ApplyPendingBorder();
        EmitTableRow();
        _inRow = false;
        _currentCellIndex = 0;
        ResetPendingBorder();
        break;

    case RtfControl::TableCtrlWord::ClShading:
        if (arg >= 0) {
            _currentCellFormat.shadingColor = arg;
        }
        break;

    case RtfControl::TableCtrlWord::ClVertAlignTop:
    case RtfControl::TableCtrlWord::ClVertAlignCenter:
    case RtfControl::TableCtrlWord::ClVertAlignBottom:
        _currentCellFormat.vertAlign = static_cast<int>(ctrl) -
            static_cast<int>(RtfControl::TableCtrlWord::ClVertAlignTop);
        break;

    case RtfControl::TableCtrlWord::ClBorderLeft:
    case RtfControl::TableCtrlWord::ClBorderTop:
    case RtfControl::TableCtrlWord::ClBorderRight:
    case RtfControl::TableCtrlWord::ClBorderBottom:
        BeginBorderSide(CtrlWordToSide(ctrl), false);
        break;

    case RtfControl::TableCtrlWord::BrdrSolid:
        _pendingBorder.style = BorderStyle::Solid;
        break;

    case RtfControl::TableCtrlWord::BrdrWidth:
        if (arg >= 0) _pendingBorder.width = arg;
        break;

    case RtfControl::TableCtrlWord::BrdrColor:
        if (arg >= 0) _pendingBorder.color = arg;
        break;

    case RtfControl::TableCtrlWord::ClMerge:
        break;

    case RtfControl::TableCtrlWord::BrdrNone:
        _pendingBorder.style = BorderStyle::None;
        break;

    case RtfControl::TableCtrlWord::BrdrDashed:
    case RtfControl::TableCtrlWord::BrdrDash:
        _pendingBorder.style = BorderStyle::Dashed;
        break;

    case RtfControl::TableCtrlWord::BrdrDouble:
        _pendingBorder.style = BorderStyle::Double;
        break;

    case RtfControl::TableCtrlWord::BrdrDotted:
        _pendingBorder.style = BorderStyle::Dotted;
        break;

    case RtfControl::TableCtrlWord::BrdrHairline:
        _pendingBorder.style = BorderStyle::Hairline;
        break;

    case RtfControl::TableCtrlWord::BrdrThick:
        _pendingBorder.style = BorderStyle::Thick;
        break;

    case RtfControl::TableCtrlWord::BrdrShadow:
        _pendingBorder.style = BorderStyle::Shadow;
        break;

    case RtfControl::TableCtrlWord::BrdrDashSmall:
        _pendingBorder.style = BorderStyle::DashSmall;
        break;

    case RtfControl::TableCtrlWord::BrdrDashDot:
        _pendingBorder.style = BorderStyle::DashDot;
        break;

    case RtfControl::TableCtrlWord::BrdrDashDotDot:
        _pendingBorder.style = BorderStyle::DashDotDot;
        break;

    case RtfControl::TableCtrlWord::BrdrTriple:
        _pendingBorder.style = BorderStyle::Triple;
        break;

    case RtfControl::TableCtrlWord::BrdrThickThinSmall:
        _pendingBorder.style = BorderStyle::ThickThinSmall;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickSmall:
        _pendingBorder.style = BorderStyle::ThinThickSmall;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickThinSmall:
        _pendingBorder.style = BorderStyle::ThinThickThinSmall;
        break;

    case RtfControl::TableCtrlWord::BrdrThickThinMedium:
        _pendingBorder.style = BorderStyle::ThickThinMedium;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickMedium:
        _pendingBorder.style = BorderStyle::ThinThickMedium;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickThinMedium:
        _pendingBorder.style = BorderStyle::ThinThickThinMedium;
        break;

    case RtfControl::TableCtrlWord::BrdrThickThinLarge:
        _pendingBorder.style = BorderStyle::ThickThinLarge;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickLarge:
        _pendingBorder.style = BorderStyle::ThinThickLarge;
        break;

    case RtfControl::TableCtrlWord::BrdrThinThickThinLarge:
        _pendingBorder.style = BorderStyle::ThinThickThinLarge;
        break;

    case RtfControl::TableCtrlWord::BrdrWavy:
        _pendingBorder.style = BorderStyle::Wavy;
        break;

    case RtfControl::TableCtrlWord::BrdrDoubleWavy:
        _pendingBorder.style = BorderStyle::DoubleWavy;
        break;

    case RtfControl::TableCtrlWord::BrdrDashDotStr:
        _pendingBorder.style = BorderStyle::DashDotStr;
        break;

    case RtfControl::TableCtrlWord::BrdrEmboss:
        _pendingBorder.style = BorderStyle::Emboss;
        break;

    case RtfControl::TableCtrlWord::BrdrEngrave:
        _pendingBorder.style = BorderStyle::Engrave;
        break;

    // Paragraph border segments and spacing have no table-border meaning.
    case RtfControl::TableCtrlWord::ParaBorderTop:
    case RtfControl::TableCtrlWord::ParaBorderBottom:
    case RtfControl::TableCtrlWord::ParaBorderLeft:
    case RtfControl::TableCtrlWord::ParaBorderRight:
    case RtfControl::TableCtrlWord::ParaBorderBox:
    case RtfControl::TableCtrlWord::BrdrBetween:
    case RtfControl::TableCtrlWord::BrdrSpacing:
        break;

    case RtfControl::TableCtrlWord::ClPadLeft:
    case RtfControl::TableCtrlWord::ClPadTop:
    case RtfControl::TableCtrlWord::ClPadRight:
    case RtfControl::TableCtrlWord::ClPadBottom:
        if (arg >= 0) {
            _currentCellFormat.padding[CtrlWordToSide(ctrl)] = arg;
        }
        break;

    case RtfControl::TableCtrlWord::TrPadLeft:
    case RtfControl::TableCtrlWord::TrPadTop:
    case RtfControl::TableCtrlWord::TrPadRight:
    case RtfControl::TableCtrlWord::TrPadBottom:
        if (arg >= 0) {
            _currentRow.rowPadding[CtrlWordToSide(ctrl)] = arg;
        }
        break;

    case RtfControl::TableCtrlWord::TrAlignLeft:
        _currentRow.tableAlignment = Qt::AlignLeft;
        break;
    case RtfControl::TableCtrlWord::TrAlignCenter:
        _currentRow.tableAlignment = Qt::AlignHCenter;
        break;
    case RtfControl::TableCtrlWord::TrAlignRight:
        _currentRow.tableAlignment = Qt::AlignRight;
        break;

    case RtfControl::TableCtrlWord::TrLeft:
        // Offsets may be negative (e.g. \trleft-158 in the RTF 1.8 examples).
        _currentRow.oTableLeftPosition = arg;
        break;

    case RtfControl::TableCtrlWord::TrWidth:
        if (arg >= 0) _currentRow.oTableWidth = arg;
        break;

    case RtfControl::TableCtrlWord::TrGap:
        if (arg >= 0) _currentRow.oRowGap = arg;
        break;

    case RtfControl::TableCtrlWord::TrWidthValue:
        if (arg >= 0) _currentRow.tablePreferredWidth.value = arg;
        break;

    case RtfControl::TableCtrlWord::TrWidthType:
        if (arg >= 0) _currentRow.tablePreferredWidth.type = arg;
        break;

    case RtfControl::TableCtrlWord::ClWidthValue:
        if (arg >= 0) _currentCellFormat.preferredWidth.value = arg;
        break;

    case RtfControl::TableCtrlWord::ClWidthType:
        if (arg >= 0) _currentCellFormat.preferredWidth.type = arg;
        break;

    case RtfControl::TableCtrlWord::TrBorderLeft:
    case RtfControl::TableCtrlWord::TrBorderTop:
    case RtfControl::TableCtrlWord::TrBorderRight:
    case RtfControl::TableCtrlWord::TrBorderBottom:
        BeginBorderSide(CtrlWordToSide(ctrl), true);
        break;
    }
}

void TableParser::CloseCell() {
    ApplyPendingBorder();
    AddCurrentCellToRow();
}

void TableParser::FlushOnParagraph() {
    if (_inTable && _inRow) {
        EmitTableRow();
    }
    Reset();
}

void TableParser::FlushOnEof() {
    if (_inCell && !_currentCellRuns.empty()) {
        CloseCell();
    }
    if (_inRow) {
        EmitTableRow();
    }
    Reset();
}

void TableParser::ApplyPendingBorder() {
    if (_pendingBorder.side == Side_Undefined) return;
    TableCellBorders& borders = _pendingBorder.isRow ? _currentRow.rowBorders : _currentCellFormat.borders;
    BorderStyle style = _pendingBorder.style;
    if (style == BorderStyle::None && _pendingBorder.width > 0) style = BorderStyle::Solid;
    const TableCellBorderMember& members = kBorderMembers.at(_pendingBorder.side);
    borders.*(members.width) = _pendingBorder.width;
    borders.*(members.color) = _pendingBorder.color;
    borders.*(members.style) = style;
    ResetPendingBorder();
}

void TableParser::ResetPendingBorder() {
    _pendingBorder = PendingBorder{};
}

void TableParser::BeginBorderSide(TableSide side, bool isRow) {
    ApplyPendingBorder();
    _pendingBorder.side = side;
    _pendingBorder.style = BorderStyle::None;
    _pendingBorder.width = 0;
    _pendingBorder.color = 0;
    _pendingBorder.isRow = isRow;
}

void TableParser::AddCurrentCellToRow() {
    while (_currentRow.cells.size() <= _currentCellIndex) {
        _currentRow.cells.push_back({{}, {}});
    }
    _currentRow.cells[_currentCellIndex] =
        {std::move(_currentCellRuns), _currentCellFormat};
    _currentCellRuns.clear();
    _currentCellFormat = {};
}

void TableParser::EmitTableRow() {
    if (TableRowHasNonWhitespaceContent(_currentRow)) {
        _doc.elements.emplace_back(std::move(_currentRow));
    }
    _currentRow = {};
}

std::vector<RtfRun>& TableParser::MutableCellRuns() {
    return _currentCellRuns;
}

} // namespace Rte
