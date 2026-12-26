#include "RtfExportContext.h"

#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextList>

using namespace std;

namespace Rte {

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
        EmitParaFormattingIfNeeded(out, blockFmt, lastParaFmt, lastParaFmtSet, colorList);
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

    EmitParaFormattingIfNeeded(out, blockFmt, lastParaFmt, lastParaFmtSet, colorList);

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
            const FontKey famKey{pntextFam.toStdString(),
                blockFmt.property(UserPropBlockPntextFontCharset).toInt()};
            auto it = fontMap.find(famKey);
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
    cur.fontSize = charFmt.property(UserPropFontSizeZero).toBool()
        ? 0 : static_cast<int>(ptSize * kHalfPtToPoint);

    QString fam;
    QStringList fFams = charFmt.fontFamilies().toStringList();
    fam = fFams.isEmpty() ? QString() : fFams.first();
    if (fam.isEmpty()) fam = defaultFont.family();
    const FontKey famKey{fam.toStdString(),
        charFmt.property(UserPropFontCharset).toInt()};
    auto fIt = fontMap.find(famKey);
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
    // Qt reports an unset layout direction as a sentinel value, not LTR.
    cur.layoutDirection = (charFmt.layoutDirection() == Qt::RightToLeft)
        ? Qt::RightToLeft : Qt::LeftToRight;
    cur.protected_ = charFmt.property(UserPropProtect).toBool();
    cur.upOffset = charFmt.property(UserPropUpOffset).toInt();
    cur.dnOffset = charFmt.property(UserPropDnOffset).toInt();
    cur.langId = charFmt.property(UserPropLangId).toInt();
    cur.highlightIndex = charFmt.property(UserPropHighlightIndex).toInt();
    QColor ulCol = ParseRgbString(charFmt.property(UserPropUlColorIndex).toString());
    if (ulCol.isValid())
        cur.ulColorIndex = LookupColorIndex(ulCol, colorList);
    qreal spacing = charFmt.fontLetterSpacing();
    if (spacing != 0) {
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
    if (cur.layoutDirection != lastEmitted.layoutDirection) {
        out << (cur.layoutDirection == Qt::RightToLeft ? "\\rtlch " : "\\ltrch ");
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

} // namespace Rte
