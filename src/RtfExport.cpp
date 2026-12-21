#include "RtfExport.h"
#include "RtfQtConversions.h"
#include "RtfExportContext.h"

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
#include <ranges>
#include <sstream>

using namespace std;

namespace Rte {

namespace {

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

    const RtfImageFormat imageFormat = ImageFormatFromString(fmt.toStdString());
    const QString blipTag = ImageFormatBlipTag(imageFormat);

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
    if (imageFormat == RtfImageFormat::Jpeg) {
        encFormat = "JPEG";
    } else if (imageFormat == RtfImageFormat::Bmp) {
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
    vector<pair<const QTextList*, RtfListStyle>> lists;
    int defaultFontIdx = 0;
};

// Pre-scan the document to collect the fonts, colors, and lists it uses.
void CollectDocumentResources(const QTextDocument& document, const QFont& defaultFont,
                              DocumentResources& res) {
    int idx = 0;
    string defFamily = defaultFont.family().toStdString();
    res.fontMap[defFamily] = idx;
    res.defaultFontIdx = idx;

    struct ResourceCollector {
        DocumentResources& res;
        int& idx;

        void AddFont(const QString& family) {
            if (family.isEmpty()) return;
            const string key = family.toStdString();
            if (res.fontMap.find(key) == res.fontMap.end())
                res.fontMap[key] = ++idx;
        }

        // Collects the font family and colors a character format contributes.
        void CollectFormatResources(const QTextCharFormat& cf) {
            const QStringList fFams = cf.fontFamilies().toStringList();
            if (!fFams.isEmpty()) AddFont(fFams.first());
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
        collector.AddFont(block.blockFormat().property(UserPropBlockPntextFontFamily).toString());
        QVariant pntextCfVar = block.blockFormat().property(UserPropBlockPntextCharFormat);
        if (pntextCfVar.isValid() && pntextCfVar.canConvert<QTextCharFormat>())
            collector.CollectFormatResources(pntextCfVar.value<QTextCharFormat>());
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
        for (size_t i = 0; i < lists.size(); ++i) {
            if (lists[i].first == list) {
                out << "{\\listid" << i + 1 << "\\listlevel0";
                inListGroup = true;
                break;
            }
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

    for (const RunFormatIntField& field : kRunFormatIntFields) {
        if (!field.member) continue;
        if (field.member == &RtfRunFormat::fontSize) {
            if (firstRun || cur.fontSize != lastEmitted.fontSize)
                out << field.onTag << cur.fontSize << ' ';
        } else if (cur.*field.member != lastEmitted.*field.member) {
            out << field.onTag << cur.*field.member << ' ';
        }
    }
    for (const RunFormatBoolField& field : kRunFormatBoolFields) {
        if (cur.*field.member && !(lastEmitted.*field.member))
            out << field.onTag << ' ';
    }
    if (cur.underlineStyle != RtfUnderlineStyle::NoUnderline && cur.underlineStyle != lastEmitted.underlineStyle)
        out << UnderlineStyleTag(cur.underlineStyle) << ' ';
    if (cur.capitalization != QFont::MixedCase && cur.capitalization != lastEmitted.capitalization) {
        if (cur.capitalization == QFont::AllUppercase) out << "\\caps ";
        if (cur.capitalization == QFont::SmallCaps) out << "\\scaps ";
    }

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

    if (!res.lists.empty()) {
        out << "{\\listtable";
        for (size_t i = 0; i < res.lists.size(); ++i) {
            out << "\\list\\listid" << i + 1
                << "\\listsimple1\\listlevel{\\levelnfc"
                << static_cast<int>(RtfLevelNfcFor(res.lists[i].second)) << "}";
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
        out, document, defaultFont, res.fontMap, res.colorList, res.bgColorList, res.lists,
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
