#pragma once

#include <array>
#include <cstdint>

namespace Rte {

/**
 * @brief RTF control word descriptor and dispatch action.
 *
 * Each entry maps a lowercase keyword to an action type and, where
 * applicable, a property or parameter index.
 */
struct RtfControl {
    const char* keyword;

    enum class Action : uint8_t {
        ToggleCharProp,
        SetCharProp,
        SetParaProp,
        SetParaFlag,
        SetParaShadingPattern,
        SetParaDirection,
        SetCharDirection,
        ClearSuperSub,
        SetAlignment,
        SetUlStyle,
        SetCapitalization,
        EmitParagraph,
        HeaderControl,
        HeaderMetadata,
        TableControl,
        SetTabAlign,
        SetTabLeader,
        TableControlWord,
        GroupPersistent,
        FieldControl,
        SpecialChar,
        Unknown,
    };

    enum class CharProp : uint8_t {
        Bold, Italic, Subscript, Superscript, Strike, Kerning,
        Protect,
        COUNT,
    };
    enum class ParaProp : uint8_t {
        LeftIndent, FirstLineIndent, RightIndent, SpaceBefore, SpaceAfter,
        LineHeight, SlMult, TabStop, ListLevel,
        Shading, FillColorIndex, BackColorIndex,
        COUNT,
    };
    enum class ParaFlag : uint8_t {
        Keep, KeepNext, NoWidCtlPar, NoLine,
        COUNT,
    };
    enum class CharSetProp : uint8_t {
        FontIndex, FontSize, ColorIndex, BgColorIndex, UpOffset,
        DnOffset, Expnd, ListId, UlColorIndex, HighlightIndex, LangId,
        COUNT,
    };
    enum class TableCtrlWord : uint8_t {
        Trowd, Cellx, Cell, Row, Intbl,
        ClShading, ClVertAlignTop, ClVertAlignCenter, ClVertAlignBottom,
        ClBorderLeft, ClBorderTop, ClBorderRight, ClBorderBottom,
        BrdrSolid, BrdrWidth, BrdrColor, ClMerge,
        BrdrNone, BrdrDashed,
        ClPadLeft, ClPadTop, ClPadRight, ClPadBottom,
        TrPadLeft, TrPadTop, TrPadRight, TrPadBottom,
        TrAlignLeft, TrAlignCenter, TrAlignRight,
        TrLeft, TrWidth, TrWidthValue, TrWidthType, TrGap,
        ClWidthValue, ClWidthType,
        TrBorderLeft, TrBorderTop, TrBorderRight, TrBorderBottom,
        // Paragraph border segments and styles. Shared with table borders
        // (same <brdrk> set); routed to paragraph handling when not in a table.
        ParaBorderTop, ParaBorderBottom, ParaBorderLeft, ParaBorderRight,
        BrdrDouble, BrdrDotted, BrdrHairline, BrdrThick, BrdrShadow,
        BrdrDash, BrdrSpacing,
        ParaBorderBox, BrdrBetween,
        BrdrDashSmall, BrdrDashDot, BrdrDashDotDot, BrdrTriple,
        BrdrThickThinSmall, BrdrThinThickSmall, BrdrThinThickThinSmall,
        BrdrThickThinMedium, BrdrThinThickMedium, BrdrThinThickThinMedium,
        BrdrThickThinLarge, BrdrThinThickLarge, BrdrThinThickThinLarge,
        BrdrWavy, BrdrDoubleWavy, BrdrDashDotStr, BrdrEmboss, BrdrEngrave,
    };

    Action action;

    union Value {
        int raw;
        CharProp charProp;
        CharSetProp charSetProp;
        ParaProp paraProp;
        ParaFlag paraFlag;
        TableCtrlWord tableCtrlWord;
        uint32_t specialChar;
    };

    Value value;
};

/**
 * @brief Look up a control by keyword. O(1) via static unordered_map.
 * @return Pointer to the control entry, or nullptr if not found.
 */
const RtfControl* FindControl(const char* keyword);

} // namespace Rte
