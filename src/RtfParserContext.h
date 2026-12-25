#pragma once

#include "RtfInputReader.h"
#include "RtfTypes.h"

#include <QtGlobal>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Rte {

// The group-persistent formatting values. A plain aggregate so that a scope
// snapshot is just a copy of this type.
struct FormatScopesState {
    RtfRunFormat format{};
    ParagraphFormat para{};
    Qt::Alignment tabAlign = Qt::AlignLeft;
    TabLeader tabLeader = TabLeader::None;
    int deff = 0;
    int deftab = kDefaultTabStopTwips;  // RTF 1.9.1 spec default: 720 twips (0.5 inch)
    int uc = 1;                         // RTF spec default: 1 fallback byte after \uXXXX
};

/**
 * @brief All scope-pushed formatting state, tracked as one unit.
 *
 * Groups the per-group scopes so entering/leaving a group touches a single
 * object instead of six independent stacks. The values live in the base
 * class; snapshots are stored separately so only the values are saved.
 */
struct FormatScopes : FormatScopesState {
    void enterScope() { _stack.push_back(static_cast<FormatScopesState&>(*this)); }
    void leaveScope() {
        if (!_stack.empty()) {
            static_cast<FormatScopesState&>(*this) = std::move(_stack.back());
            _stack.pop_back();
        }
    }

private:
    std::vector<FormatScopesState> _stack;
};

/**
 * @brief List state accumulated during parsing: current list id/level/style,
 * whether the first paragraph has been flushed, and the listtable id->style map.
 */
struct ListState {
    int listId = 0;
    int listLevel = 0;
    RtfListStyle listStyle = RtfListStyle::None;
    bool paragraphFlushed = false;
    std::map<int, RtfListStyle> listIdToStyle;
};

void SkipGroup(InputReader& input);
bool HasNonWhitespaceText(const std::vector<RtfRun>& runs);
bool ParagraphHasNonWhitespaceContent(const RtfParagraph& p);
bool TableRowHasNonWhitespaceContent(const RtfTableRowEntry& row);
void RecordUnknownTag(RtfDocument& doc, const std::string& word, int arg);
void ResetListAndTabState(FormatScopes& scopes, ListState& list);
std::pair<std::string, int> ParseControlWordWithArg(InputReader& input);

void FlushCurrentParagraph(RtfDocument& doc, RtfParagraph& currentParagraph,
                           FormatScopes& scopes, ListState& list);

void ParseColortbl(InputReader& input, RtfDocument& doc);
void ParseFonttbl(InputReader& input, RtfDocument& doc);
void ParseListtable(InputReader& input, ListState& list);
void ParsePict(InputReader& input, RtfDocument& doc, RtfParagraph& currentParagraph,
                FormatScopes& scopes, ListState& list);

} // namespace Rte
