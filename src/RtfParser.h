#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

#include "RtfTypes.h"
#include "RtfParserTable.h"
#include "RtfParserContext.h"

namespace Rte {

struct RtfControl;

/**
 * @brief Recursive-descent RTF parser.
 *
 * Single-pass tokenizer with group-aware scope management. Construct, call
 * Parse(), read the result. The parser is stateful and reusable: each Parse()
 * resets all internal state.
 */
class RtfParser {
public:
    /**
     * @brief Parse an RTF string into a structural representation.
     * @param rtf      RTF string (UTF-8).
     * @param codePage Default code page for ANSI hex escapes (default 1252).
     */
    RtfDocument Parse(const std::string& rtf, int codePage = 1252);

private:
    static constexpr int kMaxGroupDepth = 256;

    struct ParserScope {
        RtfParser& parser;
        ParserScope(RtfParser& p) : parser(p) {
            if (p._groupDepth >= kMaxGroupDepth)
                throw std::runtime_error("parser group nesting limit");
            p._groupDepth++;
            p.PushState();
        }
        ~ParserScope() { parser.RestoreState(); }
    };

    void SkipGroup();
    void Dispatch(const RtfControl& ctrl, int arg);
    void HandleParagraph();
    void RemoveTrailingEmptyElements();
    void Parse();
    void ParseGroup();
    void PushState();
    void RestoreState();
    void ParseControl();
    void ParseControlWord();
    void ParseUnicodeEscape();
    void ParseField();
    void ParseFldInst();
    void ParseFldRslt();
    void ProcessControlWord(const std::string& word, int arg);
    void AccumulateLiteral(char c);
    void AppendRun(std::string text, const RtfRunFormat& format);
    void FinalizeRun();
    void AppendUtf8(uint32_t cp);
    static std::string UnescapeRtfString(const std::string& s);

    // A paragraph border segment being accumulated: a side tag starts it,
    // style/width/spacing/color attributes follow until the next segment
    // or any other control word (see FlushPendingParaBorder).
    struct PendingParaBorder {
        bool active = false;
        TableSide side = Side_Undefined;  // ignored when allSides (\box)
        bool allSides = false;
        BorderStyle style = BorderStyle::None;
        int width = 0;
        int colorIndex = 0;
        int spacing = 0;
    };

    void FlushPendingParaBorder();
    void HandleParaBorderCtrl(RtfControl::TableCtrlWord ctrl, int arg);

    RtfDocument _doc;
    TableParser _tableParser{_doc};
    RtfParagraph _currentParagraph;
    InputReader _input;
    std::string _literalText;
    FormatScopes _scopes;
    ListState _list;

    // Group nesting depth for document-level save
    int _groupDepth = 0;

    // Field parsing state
    std::string _fieldAnchorHref;

    PendingParaBorder _pendingParaBorder;

    // Code page in effect for hex-escape decoding: the Parse() argument,
    // updated when \ansicpg is seen. RtfDocument::oCodePage records only
    // an explicit \ansicpg.
    int _effectiveCodePage = 1252;
};

} // namespace Rte
