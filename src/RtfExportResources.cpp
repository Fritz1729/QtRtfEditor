#include "RtfExportContext.h"

#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTable>

using namespace std;

namespace Rte {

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

// Pre-scan the document to collect the fonts, colors, and lists it uses.
void CollectDocumentResources(const QTextDocument& document, const QFont& defaultFont,
                              DocumentResources& res) {
    int idx = 0;
    string defFamily = defaultFont.family().toStdString();
    res.fontMap[FontKey{defFamily, 0}] = idx;
    res.defaultFontIdx = idx;

    struct ResourceCollector {
        DocumentResources& res;
        int& idx;

        void AddFont(const QString& family, int fcharset) {
            if (family.isEmpty()) return;
            const FontKey key{family.toStdString(), fcharset};
            if (res.fontMap.find(key) == res.fontMap.end())
                res.fontMap[key] = ++idx;
        }

        // Collects the font family and colors a character format contributes.
        void CollectFormatResources(const QTextCharFormat& cf) {
            const QStringList fFams = cf.fontFamilies().toStringList();
            if (!fFams.isEmpty())
                AddFont(fFams.first(), cf.property(UserPropFontCharset).toInt());
            const QColor fg = cf.foreground().color();
            if (!(fg.red() == 0 && fg.green() == 0 && fg.blue() == 0))
                CollectColor(fg, res.colorList);
            const QBrush bgBrush = cf.background();
            if (bgBrush.style() != Qt::NoBrush)
                CollectColor(bgBrush.color(), res.bgColorList);
            const QColor ulCol = ParseRgbString(cf.property(UserPropUlColorIndex).toString());
            if (ulCol.isValid())
                CollectColor(ulCol, res.colorList);
        }
    } collector{res, idx};

    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        // Collect lists
        if (block.textList()) {
            const QTextList* list = block.textList();
            if (!std::ranges::contains(std::views::keys(res.lists), list)) {
                res.lists.emplace_back(list, RtfListStyleFor(list->format().style()));
            }
        }

        QTextBlock::iterator it = block.begin();
        while (it != block.end()) {
            QTextFragment frag = it.fragment();
            if (!frag.isValid()) { it++; continue; }
            collector.CollectFormatResources(frag.charFormat());
            it++;
        }

        // Collect fonts/colors from pntext content (not in document fragments):
        // the marker's own font, plus the opening format's font and colors.
        collector.AddFont(block.blockFormat().property(UserPropBlockPntextFontFamily).toString(),
                          block.blockFormat().property(UserPropBlockPntextFontCharset).toInt());
        QVariant pntextCfVar = block.blockFormat().property(UserPropBlockPntextCharFormat);
        if (pntextCfVar.isValid() && pntextCfVar.canConvert<QTextCharFormat>())
            collector.CollectFormatResources(pntextCfVar.value<QTextCharFormat>());

        // Paragraph border/shading colors live only in block-format
        // properties; collect them so \colortbl covers them too.
        if (block.blockFormat().hasProperty(UserPropParaBorders)) {
            for (const ParaBorderRgb& border :
                    DecodeParaBorders(block.blockFormat().property(UserPropParaBorders).toString())) {
                if (border.color.isValid()) CollectColor(border.color, res.colorList);
            }
        }
        if (block.blockFormat().hasProperty(UserPropParaShading)) {
            int shading = -1;
            QColor fillColor, backColor;
            ParaShadingPattern pattern = ParaShadingPattern::None;
            DecodeParaShading(block.blockFormat().property(UserPropParaShading).toString(),
                              shading, fillColor, backColor, pattern);
            if (fillColor.isValid()) CollectColor(fillColor, res.colorList);
            if (backColor.isValid()) CollectColor(backColor, res.colorList);
        }
    }
}

} // namespace Rte
