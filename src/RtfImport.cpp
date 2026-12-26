#include "RtfImport.h"

#include "RtfParser.h"
#include "RtfQtConversions.h"

#include <array>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextBlockFormat>
#include <QTextOption>
#include <QTextListFormat>
#include <QTextList>
#include <QTextTable>
#include <QTextTableFormat>
#include <QTextTableCell>
#include <QTextTableCellFormat>
#include <QFont>
#include <QColor>
#include <QImageReader>
#include <QBuffer>
#include <QVariant>

using namespace std;

namespace Rte {

namespace {

BorderValues GetBorderValues(const TableCellBorders& b, TableSide side) {
    const TableCellBorderMember& m = kBorderMembers.at(side);
    return { b.*(m.width), b.*(m.style), b.*(m.color) };
}

// minIdx: index threshold below which the color is treated as "auto"/absent
// (border colors use 1, since index 0 is the auto color).
QColor ResolveColor(int idx, const RtfDocument& doc, int minIdx = 0) {
    if (idx < minIdx) return QColor();
    const RtfColorEntry* col = ResolveColorEntry(idx, doc.colors);
    return col ? QColor(col->red, col->green, col->blue) : QColor();
}

QTextCharFormat BuildCharFormat(const RtfRunFormat& fmt, const RtfDocument& doc,
                                const QFont& defaultFont) {
    QTextCharFormat charFmt;

    if (fmt.fontSize == 0) {
        // \fs0: invisible text. Qt cannot store a 0-point size, so mark
        // the run with a property for export and use a sub-point size
        // for display.
        charFmt.setProperty(UserPropFontSizeZero, true);
        charFmt.setFontPointSize(0.1);
    } else if (fmt.fontSize > 0) {
        charFmt.setFontPointSize(fmt.fontSize / kHalfPtToPoint);
    }
    if (fmt.bold) {
        charFmt.setFontWeight(QFont::Bold);
    }
    if (fmt.italic) {
        charFmt.setFontItalic(true);
    }
    if (fmt.strikeOut) {
        charFmt.setFontStrikeOut(true);
    }

    if (fmt.fontIndex >= 0 &&
        fmt.fontIndex < static_cast<int>(doc.fonts.size())) {
        const RtfFontEntry& fontEntry =
            doc.fonts[static_cast<std::size_t>(fmt.fontIndex)];
        QString fam = QString::fromStdString(fontEntry.family);
        if (fontEntry.fcharset != 0) {
            charFmt.setProperty(UserPropFontCharset, fontEntry.fcharset);
        }
        if (!fam.isEmpty()) {
            QStringList families = {fam};
            // Symbol font is a Windows-only legacy font; on non-Windows OS it's
            // almost certainly missing, so add fallbacks that cover its glyph range.
            if (fam.toLower() == "symbol") {
                families << "Segoe UI Symbol" << "Noto Sans Symbols2" << "Libertinus Math"
                         << "Standard Symbols PS" << "DejaVu Sans" << "Noto Sans Math";
            }
            charFmt.setFontFamilies(families);
        }
    }

    QColor fgColor = ResolveColor(fmt.colorIndex, doc);
    if (fgColor.isValid()) charFmt.setForeground(fgColor);

    QColor bgColor = ResolveColor(fmt.bgColorIndex, doc);
    if (bgColor.isValid()) charFmt.setBackground(QBrush(bgColor));

    if (fmt.underline) {
        QTextCharFormat::UnderlineStyle qtUlStyle = QtUlStyleFor(fmt.underlineStyle);
        if (qtUlStyle == QTextCharFormat::SingleUnderline ||
            qtUlStyle == QTextCharFormat::NoUnderline) {
            charFmt.setFontUnderline(true);
        } else {
            charFmt.setUnderlineStyle(qtUlStyle);
        }
        int ulRaw = static_cast<int>(fmt.underlineStyle);
        if (ulRaw > static_cast<int>(RtfUnderlineStyle::SpellCheck))
            charFmt.setProperty(UserPropUlStyle, ulRaw);
    }
    if (fmt.ulColorIndex > 0) {
        QColor ulColor = ResolveColor(fmt.ulColorIndex, doc);
        if (ulColor.isValid()) {
            charFmt.setProperty(UserPropUlColorIndex, ColorToRgbString(ulColor));
        }
    }

    if (fmt.capitalization == QFont::AllUppercase) {
        charFmt.setFontCapitalization(QFont::AllUppercase);
    } else if (fmt.capitalization == QFont::SmallCaps) {
        charFmt.setFontCapitalization(QFont::SmallCaps);
    }

    if (fmt.kerning) {
        charFmt.setFontKerning(true);
    }
    if (fmt.expnd != 0) {
        double ptSize = fmt.fontSize > 0 ? fmt.fontSize / kHalfPtToPoint : defaultFont.pointSizeF();
        charFmt.setFontLetterSpacing(fmt.expnd / kExpndToEm * ptSize);
    }

    if (fmt.superscript) {
        charFmt.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
    } else if (fmt.subscript) {
        charFmt.setVerticalAlignment(QTextCharFormat::AlignSubScript);
    }

    if (fmt.protected_) {
        charFmt.setProperty(UserPropProtect, true);
    }
    if (fmt.upOffset != 0) {
        charFmt.setProperty(UserPropUpOffset, fmt.upOffset);
    }
    if (fmt.dnOffset != 0) {
        charFmt.setProperty(UserPropDnOffset, fmt.dnOffset);
    }
    if (fmt.langId != 0) {
        charFmt.setProperty(UserPropLangId, fmt.langId);
    }
    if (fmt.highlightIndex != 0) {
        charFmt.setProperty(UserPropHighlightIndex, fmt.highlightIndex);
    }
    if (fmt.isAnchor) {
        charFmt.setAnchor(true);
        charFmt.setAnchorHref(QString::fromStdString(fmt.anchorHref));
    }
    charFmt.setLayoutDirection(fmt.layoutDirection);

    return charFmt;
}

void InsertRuns(QTextCursor& cursor, const std::vector<RtfRun>& runs,
                        const RtfDocument& doc, const QFont& defaultFont) {
    for (const RtfRun& run : runs) {
        // Skip \pntext runs — content is structural list marker, not paragraph body
        if (run.format.inPntext) continue;
        QTextCharFormat charFmt = BuildCharFormat(run.format, doc, defaultFont);
        cursor.insertText(QString::fromUtf8(run.text.data(),
                                              static_cast<int>(run.text.size())),
                           charFmt);
    }
}

void BuildParagraph(QTextCursor& cursor, const RtfParagraph& para,
                          const RtfDocument& doc, const QFont& defaultFont,
                          int& prevListId, bool& inList, QTextList*& currentList) {
    QTextBlockFormat blockFmt;
    blockFmt.setAlignment(para.format.alignment);
    blockFmt.setLayoutDirection(para.format.layoutDirection);
    if (para.format.leftIndent != 0)
        blockFmt.setLeftMargin(TwipsToPoints(para.format.leftIndent));
    if (para.format.firstLineIndent != 0)
        blockFmt.setTextIndent(TwipsToPoints(para.format.firstLineIndent));
    if (para.format.rightIndent != 0)
        blockFmt.setRightMargin(TwipsToPoints(para.format.rightIndent));
    if (para.format.spaceBefore != 0)
        blockFmt.setTopMargin(TwipsToPoints(para.format.spaceBefore));
    if (para.format.spaceAfter != 0)
        blockFmt.setBottomMargin(TwipsToPoints(para.format.spaceAfter));
    if (para.format.lineHeight != 0) {
        // Negative \sl means "exactly" the absolute value; FixedHeight
        // stores only the magnitude, so the sign is kept in UserPropSlTwips.
        const int absTwips = para.format.lineHeight < 0 ? -para.format.lineHeight
                                                        : para.format.lineHeight;
        blockFmt.setLineHeight(TwipsToPoints(absTwips), QTextBlockFormat::FixedHeight);
    }
    if (!para.format.tabStops.empty()) {
        QList<QTextOption::Tab> tabs;
        for (const TabStop& ts : para.format.tabStops) {
            QTextOption::TabType type;
            switch (ts.alignment) {
            case Qt::AlignLeft:   type = QTextOption::LeftTab; break;
            case Qt::AlignHCenter: type = QTextOption::CenterTab; break;
            case Qt::AlignRight:  type = QTextOption::RightTab; break;
            case Qt::AlignJustify: type = QTextOption::LeftTab; break;
            default:              type = QTextOption::LeftTab; break;
            }
            tabs << QTextOption::Tab(TwipsToPoints(ts.position), type);
        }
        blockFmt.setTabPositions(tabs);
        const bool anyLeader = std::any_of(para.format.tabStops.begin(),
                                           para.format.tabStops.end(),
                                           [](const TabStop& ts) { return ts.leader != TabLeader::None; });
        if (anyLeader) {
            blockFmt.setProperty(UserPropParaTabLeaders,
                                 EncodeTabLeaders(para.format.tabStops));
        }
    }

    // Handle list insertion
    if (para.listId > 0 && (!inList || para.listId != prevListId)) {
        QTextListFormat listFmt;
        listFmt.setStyle(QtListStyleFor(para.listStyle));
        if (para.listIndent > 0) {
            listFmt.setIndent(static_cast<int>(TwipsToPoints(para.listIndent)));
        }
        currentList = cursor.insertList(listFmt);
        inList = true;
    } else if (para.listId > 0 && inList && para.listId == prevListId) {
        cursor.insertBlock();
        cursor.setBlockFormat(blockFmt);
        currentList->add(cursor.block());
    } else {
        inList = false;
        currentList = nullptr;
        cursor.insertBlock(blockFmt);
    }

    // Store per-paragraph group-persistent values as block properties
    QTextBlockFormat curFmt = cursor.blockFormat();
    curFmt.setProperty(UserPropParaDefaultFontIndex, para.defaultFontIndex);
    curFmt.setProperty(UserPropParaDefaultTabStopTwips, para.defaultTabStopTwips);
    if (!para.pntextRtf.empty()) {
        curFmt.setProperty(UserPropBlockPntextRtf, QString::fromLatin1(para.pntextRtf.c_str()));
        // Full character format in effect when the group opens (carried over).
        // Re-emitted before the group on export so the marker's effective
        // format is preserved.
        curFmt.setProperty(UserPropBlockPntextCharFormat,
                           QVariant::fromValue(BuildCharFormat(para.pntextOpenFormat, doc, defaultFont)));
        // The marker's own font family (first pntext run's font, which may
        // differ from the opening font) — used to re-map \f references in the
        // raw fragment.
        for (const RtfRun& run : para.runs) {
            if (!run.format.inPntext) continue;
            if (run.format.fontIndex >= 0 &&
                run.format.fontIndex < static_cast<int>(doc.fonts.size())) {
                const RtfFontEntry& fe = doc.fonts[static_cast<std::size_t>(run.format.fontIndex)];
                curFmt.setProperty(UserPropBlockPntextFontFamily, QString::fromStdString(fe.family));
                curFmt.setProperty(UserPropBlockPntextFontCharset, fe.fcharset);
            }
            break;
        }
    }
    if (para.format.slMult != 1) {
        curFmt.setProperty(UserPropSlMult, para.format.slMult);
    }
    if (para.format.lineHeight != 0) {
        curFmt.setProperty(UserPropSlTwips, para.format.lineHeight);
    }
    int paginationFlags = 0;
    if (para.format.keep) paginationFlags |= ParaPaginationKeep;
    if (para.format.keepNext) paginationFlags |= ParaPaginationKeepNext;
    if (para.format.noWidCtlPar) paginationFlags |= ParaPaginationNoWidCtlPar;
    if (para.format.noLine) paginationFlags |= ParaPaginationNoLine;
    if (paginationFlags != 0) {
        curFmt.setProperty(UserPropParaPaginationFlags, paginationFlags);
    }
    bool hasBorder = false;
    std::array<ParaBorderRgb, 4> borderRgbs{};
    for (size_t i = 0; i < para.format.borders.size(); ++i) {
        const ParaBorder& border = para.format.borders[i];
        hasBorder = hasBorder || border.style != BorderStyle::None;
        borderRgbs[i].style = border.style;
        borderRgbs[i].width = border.width;
        borderRgbs[i].color = ResolveColor(border.colorIndex, doc, 1);
        borderRgbs[i].spacing = border.spacing;
    }
    if (hasBorder) {
        curFmt.setProperty(UserPropParaBorders, EncodeParaBorders(borderRgbs));
    }
    if (para.format.borderBetween) {
        curFmt.setProperty(UserPropParaBorderBetween, true);
    }
    if (para.format.shading != -1 || para.format.fillColorIndex != -1 ||
        para.format.backColorIndex != -1 ||
        para.format.shadingPattern != ParaShadingPattern::None) {
        curFmt.setProperty(UserPropParaShading,
            EncodeParaShading(para.format.shading,
                              ResolveColor(para.format.fillColorIndex, doc, 1),
                              ResolveColor(para.format.backColorIndex, doc, 1),
                              para.format.shadingPattern));
    }
    cursor.setBlockFormat(curFmt);
    prevListId = para.listId;

    InsertRuns(cursor, para.runs, doc, defaultFont);
}

void BuildImage(QTextCursor& cursor, const RtfImage& img,
                        QTextDocument* document, int& imgCounter) {
    cursor.insertBlock();

    // Size priority per dimension: \picwgoal/\pichgoal (twips) win over
    // \picw/\pich (pixels at 96 dpi, scaled by \picscalex/\picscaley),
    // which win over the image's natural size.
    qreal naturalWidth = 0, naturalHeight = 0;
    QByteArray imageData = VectorToByteArray(img.data);
    QBuffer buffer(&imageData);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    QSize size = reader.size();
    if (size.isValid() && size.width() > 0 && size.height() > 0) {
        naturalWidth = size.width() * kDpiToPoints;
        naturalHeight = size.height() * kDpiToPoints;
    }

    qreal widthPx = (img.picwgoal > 0) ? TwipsToPoints(img.picwgoal)
        : (img.picw > 0) ? img.picw * kDpiToPoints * img.picscalex / 100.0
        : naturalWidth * img.picscalex / 100.0;
    qreal heightPx = (img.pichgoal > 0) ? TwipsToPoints(img.pichgoal)
        : (img.pich > 0) ? img.pich * kDpiToPoints * img.picscaley / 100.0
        : naturalHeight * img.picscaley / 100.0;

    if (widthPx <= 0) widthPx = 100;
    if (heightPx <= 0) heightPx = 100;

    // Register image as resource
    ++imgCounter;
    const char* ext = ImageFormatExtension(img.format);
    QString name = QString("rtfimage://%1.%2").arg(imgCounter).arg(ext);
    document->addResource(QTextDocument::ImageResource, QUrl(name), QVariant::fromValue(VectorToByteArray(img.data)));

    // Store original RTF hex string and format for byte-identical roundtrip
    if (!img.rtfPictHex.empty()) {
        QString propName = QString("rtfPictHex://img%1").arg(imgCounter);
        document->setProperty(qPrintable(propName),
                               QVariant::fromValue(QString::fromLatin1(img.rtfPictHex.c_str())));
        QString fmtPropName = QString("rtfImageFormat://img%1").arg(imgCounter);
        document->setProperty(qPrintable(fmtPropName),
                               QVariant::fromValue(QString(ext)));
    }

    QTextImageFormat imgFmt;
    imgFmt.setName(name);
    imgFmt.setWidth(widthPx);
    imgFmt.setHeight(heightPx);
    cursor.insertImage(imgFmt);
}

using DoubleSetter = void (QTextTableCellFormat::*)(double);
using BorderStyleSetter = void (QTextTableCellFormat::*)(QTextFrameFormat::BorderStyle);
using BorderBrushSetter = void (QTextTableCellFormat::*)(const QBrush&);

constexpr std::array<DoubleSetter, 4> kPadSetters = {{
    &QTextTableCellFormat::setLeftPadding, &QTextTableCellFormat::setTopPadding,
    &QTextTableCellFormat::setRightPadding, &QTextTableCellFormat::setBottomPadding,
}};

constexpr std::array<DoubleSetter, 4> kBorderSetters = {{
    &QTextTableCellFormat::setLeftBorder, &QTextTableCellFormat::setTopBorder,
    &QTextTableCellFormat::setRightBorder, &QTextTableCellFormat::setBottomBorder,
}};

constexpr std::array<BorderStyleSetter, 4> kBorderStyleSetters = {{
    &QTextTableCellFormat::setLeftBorderStyle, &QTextTableCellFormat::setTopBorderStyle,
    &QTextTableCellFormat::setRightBorderStyle, &QTextTableCellFormat::setBottomBorderStyle,
}};

constexpr std::array<BorderBrushSetter, 4> kBorderBrushSetters = {{
    &QTextTableCellFormat::setLeftBorderBrush, &QTextTableCellFormat::setTopBorderBrush,
    &QTextTableCellFormat::setRightBorderBrush, &QTextTableCellFormat::setBottomBorderBrush,
}};

void ApplyBorderToCellFormat(QTextTableCellFormat& cellFmt, TableSide side,
                                      int width, BorderStyle style, int colorIdx, const RtfDocument& doc) {
    if (width <= 0 || style == BorderStyle::None) return;
    const QTextFrameFormat::BorderStyle qtStyle = QtBorderStyleFor(style);
    double borderPt = HalfPointsToPoints(width);
    QColor color = ResolveColor(colorIdx, doc, 1);
    (cellFmt.*(kBorderSetters.at(side)))(borderPt);
    (cellFmt.*(kBorderStyleSetters.at(side)))(qtStyle);
    if (color.isValid()) (cellFmt.*(kBorderBrushSetters.at(side)))(QBrush(color));
}

double ComputeEffectivePadding(int cellPad, int rowPad) {
    int eff = EffectiveCellPadding(cellPad, rowPad);
    return eff > 0 ? TwipsToPoints(eff) : 0.0;
}

void FlushTableRows(QTextCursor& cursor, std::vector<const RtfTableRowEntry*>& tableRows,
                              const RtfDocument& doc, const QFont& defaultFont) {
    if (tableRows.empty()) return;

    // Use first row's cellxPositions for column widths
    int colCount = static_cast<int>(tableRows[0]->cellxPositions.size());
    int rowCount = static_cast<int>(tableRows.size());
    if (colCount == 0 || rowCount == 0) {
        tableRows.clear();
        return;
    }

    QTextTableFormat tableFmt;
    tableFmt.setBorderStyle(QTextFrameFormat::BorderStyle_None);
    tableFmt.setCellSpacing(0);

    // Table alignment from first row
    Qt::Alignment align = tableRows[0]->tableAlignment;
    tableFmt.setAlignment(align);

    // Set column widths from \cellx positions
    QVector<QTextLength> constraints;
    for (int c = 0; c < colCount; ++c) {
        int width = (c == 0) ? tableRows[0]->cellxPositions[0] :
            tableRows[0]->cellxPositions[static_cast<std::size_t>(c)] -
            tableRows[0]->cellxPositions[static_cast<std::size_t>(c - 1)];
        constraints.append(QTextLength(QTextLength::FixedLength,
            TwipsToPoints(std::max(0, width))));
    }
    tableFmt.setColumnWidthConstraints(constraints);

    // Per-row \trleft / \trw / \trwWidth / \trgaph values: Qt has no field
    // for them, so they are carried on the table format for export.
    {
        std::vector<std::optional<int>> oLeftPositions;
        std::vector<std::optional<int>> oBareWidths;
        std::vector<std::optional<int>> oRowGaps;
        std::vector<PreferredWidth> preferredWidths;
        for (const RtfTableRowEntry* rowEntry : tableRows) {
            oLeftPositions.push_back(rowEntry->oTableLeftPosition);
            oBareWidths.push_back(rowEntry->oTableWidth);
            oRowGaps.push_back(rowEntry->oRowGap);
            preferredWidths.push_back(rowEntry->tablePreferredWidth);
        }
        tableFmt.setProperty(UserPropTableRowLeftPositions, EncodeRowInts(oLeftPositions));
        tableFmt.setProperty(UserPropTableRowBareWidths, EncodeRowInts(oBareWidths));
        tableFmt.setProperty(UserPropTableRowPreferredWidths, EncodeRowPreferredWidths(preferredWidths));
        tableFmt.setProperty(UserPropTableRowGaps, EncodeRowInts(oRowGaps));
    }

    QTextTable* qtTable = cursor.insertTable(rowCount, colCount, tableFmt);

    for (int r = 0; r < rowCount; ++r) {
        const RtfTableRowEntry* rowEntry = tableRows[static_cast<std::size_t>(r)];
        for (int c = 0; c < colCount; ++c) {
            QTextTableCell cell = qtTable->cellAt(r, c);
            QTextCursor cellCursor = cell.firstCursorPosition();

            QTextTableCellFormat cellFmt;
            if (c < static_cast<int>(rowEntry->cells.size())) {
                const auto& [runs, cellData] =
                    rowEntry->cells[static_cast<std::size_t>(c)];
                switch (cellData.vertAlign) {
                    case 1: cellFmt.setVerticalAlignment(QTextCharFormat::AlignMiddle); break;
                    case 2: cellFmt.setVerticalAlignment(QTextCharFormat::AlignBottom); break;
                    default: cellFmt.setVerticalAlignment(QTextCharFormat::AlignTop); break;
                }

                // Cell shading — Qt has no cell background API; store for roundtrip
                if (cellData.shadingColor >= 0) {
                    QColor shading = ResolveColor(cellData.shadingColor, doc);
                    if (shading.isValid()) {
                        cellFmt.setProperty(UserPropCellShading, ColorToRgbString(shading));
                    }
                }

                // Cell preferred width (\clwWidth/\clftsWidth) — Qt has no
                // field for it; carry it on the cell format for export.
                if (cellData.preferredWidth.value >= 0 && cellData.preferredWidth.type >= 0) {
                    cellFmt.setProperty(UserPropCellPreferredWidthValue, cellData.preferredWidth.value);
                    cellFmt.setProperty(UserPropCellPreferredWidthType, cellData.preferredWidth.type);
                }

                // Apply padding — cell padding takes precedence, fall back to row padding
                for (TableSide side : kTableSides) {
                    double effPad = ComputeEffectivePadding(cellData.padding[side], rowEntry->rowPadding[side]);
                    if (effPad > 0) (cellFmt.*(kPadSetters.at(side)))(effPad);
                }

                // Apply cell borders
                TableCellBorders nb = NormalizeCellBorders(cellData.borders, rowEntry->rowBorders);
                for (TableSide side : kTableSides) {
                    auto [w, s, col] = GetBorderValues(nb, side);
                    ApplyBorderToCellFormat(cellFmt, side, w, s, col, doc);
                }

                InsertRuns(cellCursor, runs, doc, defaultFont);
            } else {
                // Empty cell — apply row borders
                for (TableSide side : kTableSides) {
                    auto [w, s, col] = GetBorderValues(rowEntry->rowBorders, side);
                    ApplyBorderToCellFormat(cellFmt, side, w, s, col, doc);
                }
            }
            cell.setFormat(cellFmt);
        }
    }

    // Move cursor after the table frame
    cursor.movePosition(QTextCursor::End);

    tableRows.clear();
}

void BuildDocument(QTextDocument* document, const RtfDocument& doc) {
    document->clear();

    QFont defaultFont;
    if (!doc.fonts.empty()) {
        int fi = doc.defaultFontIndex;
        if (fi < 0 || fi >= static_cast<int>(doc.fonts.size())) fi = 0;
        defaultFont.setFamily(
            QString::fromStdString(doc.fonts[static_cast<std::size_t>(fi)].family));
    }
    defaultFont.setPointSizeF(12);
    document->setDefaultFont(defaultFont);

    QTextCursor cursor(document);
    int imgCounter = 0;
    int prevListId = 0;
    bool inList = false;
    QTextList* currentList = nullptr;
    std::vector<const RtfTableRowEntry*> tableRows;

    for (const std::variant<RtfParagraph, RtfTableRowEntry, RtfImage>& elem : doc.elements) {
        std::visit([&](const auto& element) {
            using T = std::decay_t<decltype(element)>;
            if constexpr (std::is_same_v<T, RtfParagraph>) {
                FlushTableRows(cursor, tableRows, doc, defaultFont);
                BuildParagraph(cursor, element, doc, defaultFont,
                               prevListId, inList, currentList);
            } else if constexpr (std::is_same_v<T, RtfTableRowEntry>) {
                tableRows.push_back(&element);
            } else if constexpr (std::is_same_v<T, RtfImage>) {
                FlushTableRows(cursor, tableRows, doc, defaultFont);
                BuildImage(cursor, element, document, imgCounter);
            }
        }, elem);
    }

    FlushTableRows(cursor, tableRows, doc, defaultFont);
}

} // namespace

void ImportRtf(QTextDocument* document, const std::string& rtf, int codePage) {
    RtfDocument doc = RtfParser{}.Parse(rtf, codePage);
    BuildDocument(document, doc);

    // Store metadata for roundtrip
    if (doc.defaultLangId != 0)
        document->setProperty(UserPropMetaDefaultLangId, doc.defaultLangId);
    if (doc.viewKind != 0)
        document->setProperty(UserPropMetaViewKind, doc.viewKind);
    if (doc.ucByteCount != 1)
        document->setProperty(UserPropMetaUcByteCount, doc.ucByteCount);
    if (doc.defaultTabStopTwips != kDefaultTabStopTwips)
        document->setProperty(UserPropMetaDefaultTabStopTwips, doc.defaultTabStopTwips);
    if (doc.firstBidi)
        document->setProperty(UserPropMetaFbidis, true);
    if (doc.oCodePage.has_value())
        document->setProperty(UserPropMetaCodePage, *doc.oCodePage);
}

} // namespace Rte
