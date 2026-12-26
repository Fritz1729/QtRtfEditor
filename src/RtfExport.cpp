#include "RtfExport.h"
#include "RtfInputReader.h"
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


string ExportRtf(const QTextDocument& document) {
    ostringstream out;

    QFont defaultFont = document.defaultFont();

    // Read default tab stop twips (stored during import)
    int defaultTabStopTwips = document.property(UserPropMetaDefaultTabStopTwips).toInt();
    if (defaultTabStopTwips <= 0) defaultTabStopTwips = kDefaultTabStopTwips;

    DocumentResources res;
    CollectDocumentResources(document, defaultFont, res);
    CollectTableCellColors(document.rootFrame(), res.colorList);

    out << "{\\rtf1\\ansi";
    QVariant codePageVar = document.property(UserPropMetaCodePage);
    if (codePageVar.isValid()) {
        out << "\\ansicpg" << codePageVar.toInt();
    }
    out << "\\deff" << res.defaultFontIdx;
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
    vector<FontKey> fontByIndex(res.fontMap.size());
    for (const auto& [key, fontIdx] : res.fontMap) {
        fontByIndex[static_cast<size_t>(fontIdx)] = key;
    }
    for (size_t i = 0; i < fontByIndex.size(); ++i) {
        const string& family = fontByIndex[i].family;
        fonttblOut << "{\\f" << i;
        string lower = family;
        transform(lower.begin(), lower.end(), lower.begin(),
                        [](char c) { return ToLowerAscii(c); });
        auto it = typeHints.find(lower);
        if (it != typeHints.end()) {
            fonttblOut << it->second;
        } else {
            fonttblOut << "\\fnil";
        }
        fonttblOut << "\\fcharset" << fontByIndex[i].fcharset << " " << family << ";}";
    }
    fonttblOut << "}";

    // Emit fonttbl only if it contains fonts other than Qt's default
    string defaultFamily = QFont().family().toStdString();
    bool hasNonDefaultFont = false;
    for (const auto& [key, _] : res.fontMap) {
        if (key.family != defaultFamily) {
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
    if (document.property(UserPropMetaFbidis).toBool()) {
        out << "\\fbidis ";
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
            // The table group restores the stream state on close, so the
            // paragraph-format state must survive the table unchanged:
            // cell blocks must not leak their format into the next block.
            QTextBlockFormat lastParaFmtBefore = exportCtx.lastParaFmt;
            bool lastParaFmtSetBefore = exportCtx.lastParaFmtSet;
            ExportTable(out, table, res.colorList, exportCtx);
            exportCtx.lastParaFmt = lastParaFmtBefore;
            exportCtx.lastParaFmtSet = lastParaFmtSetBefore;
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
