#include "RtfExportContext.h"

#include <QTextBlock>
#include <QTextTable>
#include <QTextTableCell>
#include <QTextTableFormat>

using namespace std;

namespace Rte {

void ExportTable(ostringstream& out, QTextTable* table, const vector<QColor>& colorList,
                 BlockExportContext& exportCtx) {
    QTextTableFormat tableFmt = table->format();
    QVector<QTextLength> constraints = tableFmt.columnWidthConstraints();
    int colCount = table->columns();
    int rowCount = table->rows();

    if (colCount <= 0 || rowCount <= 0) return;

    // Compute cumulative \cellx positions
    vector<int> cellxPositions;
    int cumulative = 0;
    for (int c = 0; c < colCount; ++c) {
        // columnWidthConstraints() may be shorter than columns()
        double width = (c < constraints.size())
            ? constraints[static_cast<size_t>(c)].value(QTextLength::FixedLength)
            : 0.0;
        cumulative += PointsToTwips(std::max(0.0, width));
        cellxPositions.push_back(cumulative);
    }

    const std::vector<std::optional<int>> oRowLeftPositions =
        DecodeRowInts(tableFmt.property(UserPropTableRowLeftPositions).toString(), rowCount);
    const std::vector<std::optional<int>> oRowBareWidths =
        DecodeRowInts(tableFmt.property(UserPropTableRowBareWidths).toString(), rowCount);
    const std::vector<std::optional<int>> oRowGaps =
        DecodeRowInts(tableFmt.property(UserPropTableRowGaps).toString(), rowCount);
    const std::vector<PreferredWidth> rowPreferredWidths =
        DecodeRowPreferredWidths(tableFmt.property(UserPropTableRowPreferredWidths).toString(), rowCount);

    // Each row is wrapped in { ... }: the parser restores the format state
    // on the closing }, so every row starts from the state that was in
    // effect when the table began. Reset the carried state to that entry
    // state before each row and once more after the last row, so the block
    // following the table exports against it too.
    RtfRunFormat carriedOverFormatBefore = exportCtx.carriedOverFormat;
    QTextBlockFormat lastParaFmtBefore = exportCtx.lastParaFmt;
    bool lastParaFmtSetBefore = exportCtx.lastParaFmtSet;

    for (int r = 0; r < rowCount; ++r) {
        exportCtx.carriedOverFormat = carriedOverFormatBefore;
        exportCtx.lastParaFmt = lastParaFmtBefore;
        exportCtx.lastParaFmtSet = lastParaFmtSetBefore;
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

        // Per-row \trleft / \trw / \trwWidth / \trgaph (carried on the
        // table format)
        if (oRowLeftPositions[static_cast<size_t>(r)].has_value())
            out << "\\trleft" << *oRowLeftPositions[static_cast<size_t>(r)];
        if (oRowBareWidths[static_cast<size_t>(r)].has_value())
            out << "\\trw" << *oRowBareWidths[static_cast<size_t>(r)];
        if (oRowGaps[static_cast<size_t>(r)].has_value())
            out << "\\trgaph" << *oRowGaps[static_cast<size_t>(r)];
        const PreferredWidth& preferred = rowPreferredWidths[static_cast<size_t>(r)];
        if (preferred.value >= 0 && preferred.type >= 0) {
            out << "\\trwWidth" << preferred.value << "\\trftsWidth" << preferred.type;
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

            // Emit cell preferred width (\clwWidth/\clftsWidth, stored as
            // properties — Qt has no field for it)
            QVariant clWidthValue = cell.format().property(UserPropCellPreferredWidthValue);
            QVariant clWidthType = cell.format().property(UserPropCellPreferredWidthType);
            if (clWidthValue.isValid() && clWidthType.isValid()) {
                out << "\\clwWidth" << clWidthValue.toInt()
                    << "\\clftsWidth" << clWidthType.toInt() << ' ';
            }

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

    exportCtx.carriedOverFormat = carriedOverFormatBefore;
    exportCtx.lastParaFmt = lastParaFmtBefore;
    exportCtx.lastParaFmtSet = lastParaFmtSetBefore;
}

} // namespace Rte
