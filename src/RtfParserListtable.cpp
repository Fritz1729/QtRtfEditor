#include "RtfParserContext.h"
#include "RtfQtConversions.h"

namespace Rte {

namespace {

void ParseListtableControl(InputReader& input,
                           int& listId, RtfListStyle& listStyle,
                           std::map<int, RtfListStyle>& listIdToStyle) {
    input.SkipAs('\\');
    if (input.IsEof()) return;

    auto [word, arg] = input.ReadControlWord();
    bool hasArg = arg >= 0;

    if (word == "list" || word == "listoverride") {
        if (listId > 0 && listStyle != RtfListStyle::None) {
            listIdToStyle[listId] = listStyle;
        }
        listId = 0;
        listStyle = RtfListStyle::None;
    } else if (word == "listid" && hasArg) {
        listId = arg;
        listStyle = RtfListStyle::None;
    } else if (word == "listlevel") {
        // \listlevel opens a group {\listlevel ... \levelnfcN ...}
        input.SkipWhitespace();
        if (!input.IsEof() && input.PeekIs('{')) {
            input.SkipAs('{');
            while (!input.IsEof() && !input.PeekIs('}')) {
                input.CheckIteration();
                if (input.PeekIs('\\')) {
                    input.SkipAs('\\');
                    auto [innerWord, innerArg] = input.ReadControlWord();
                    if (innerWord == "levelnfc" && innerArg >= 0) {
                        if (listId > 0) {
                            listStyle = RtfListStyleFor(static_cast<RtfLevelNfc>(innerArg));
                            listIdToStyle[listId] = listStyle;
                        }
                    }
                } else {
                    input.Advance();
                }
            }
            input.SkipAs('}');
        }
    } else if (word == "listname") {
        // Destination with a quoted string argument — skip it as a whole so
        // quotes, braces and backslashes inside the name stay literal
        while (!input.IsEof() && !input.PeekIs('"')) input.Advance();
        if (input.IsEof()) return;
        input.Advance();  // opening quote
        while (!input.IsEof() && !input.PeekIs('"')) input.Advance();
        if (input.IsEof()) return;
        input.Advance();  // closing quote
    }
}

} // namespace

void ParseListtable(InputReader& input, ListState& list) {
    int currentListId = 0;
    RtfListStyle currentListStyle = RtfListStyle::None;

    while (!input.IsEof() && !input.PeekIs('}')) {
        input.CheckIteration();
        if (input.PeekIs('{')) {
            input.SkipAs('{');
            while (!input.IsEof() && !input.PeekIs('}')) {
                input.CheckIteration();
                if (input.PeekIs('\\')) {
                    ParseListtableControl(input, currentListId, currentListStyle, list.listIdToStyle);
                } else {
                    input.Advance();
                }
            }
            input.SkipAs('}');
        } else if (input.PeekIs('\\')) {
            ParseListtableControl(input, currentListId, currentListStyle, list.listIdToStyle);
        } else {
            input.Advance();
        }
    }
    input.SkipAs('}');
}

} // namespace Rte
