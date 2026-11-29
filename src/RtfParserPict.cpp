#include "RtfParserContext.h"

namespace Rte {

namespace {

void ParsePictControl(InputReader& input, RtfImage& img) {
    input.SkipAs('\\');

    if (input.IsEof()) return;

    char c = input.Peek();
    if (IsWordChar(c)) {
        auto [word, arg] = input.ReadControlWord();
        bool hasArg = arg >= 0;
        if (word.empty()) return;

        // Known pict control words
        const RtfImageFormat fmt = ImageFormatFromBlipTag(word);
        if (fmt != RtfImageFormat::Unknown) {
            img.format = fmt;
            return;
        }
        if (word == "picw" && hasArg) { img.picw = arg; }
        else if (word == "pich" && hasArg) { img.pich = arg; }
        else if (word == "picwgoal" && hasArg) { img.picwgoal = arg; }
        else if (word == "pichgoal" && hasArg) { img.pichgoal = arg; }
        else if (word == "picscalex" && hasArg) { img.picscalex = arg; }
        else if (word == "picscaley" && hasArg) { img.picscaley = arg; }
        else if (word == "piccropl" && hasArg) { img.piccropl = arg; }
        else if (word == "piccropr" && hasArg) { img.piccropr = arg; }
        else if (word == "piccropt" && hasArg) { img.piccropt = arg; }
        else if (word == "piccropb" && hasArg) { img.piccropb = arg; }
        // Unknown pict control words are silently ignored
        return;
    }

    // Skip other control symbols (digits, etc.)
    if (IsDigit(c)) {
        input.Advance();
    }
}

std::vector<uint8_t> HexToBytes(const std::string& hex) {
    std::vector<uint8_t> result;
    result.reserve(hex.size() / 2);
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        result.push_back(Rte::HexCharValue(hex[i]) << 4 | Rte::HexCharValue(hex[i + 1]));
    }
    return result;
}

} // namespace

void ParsePict(InputReader& input, RtfDocument& doc, RtfParagraph& currentParagraph,
               FormatScopes& scopes, ListState& list) {
    // {\pict\pngblip\picw500\pich500\picscalex500\picwgoal250 <hex-data>}
    // Collect hex-encoded image data between control words
    RtfImage img;

    while (!input.IsEof() && !input.PeekIs('}')) {
        input.CheckIteration();
        if (input.PeekIs('\\')) {
            ParsePictControl(input, img);
            // Skip whitespace after control words
            while (!input.IsEof() && !input.PeekIs('}') && IsWhitespace(input.Peek())) {
                input.Advance();
            }
        } else {
            // Hex data — but skip any non-hex characters (whitespace, etc.)
            char c = input.Peek();
            // Only collect uppercase/lowercase hex digits
            if (IsHexDigit(c)) {
                img.rtfPictHex += c;
            }
            input.Advance();
        }
    }

    input.SkipAs('}');
    if (img.format != RtfImageFormat::Unknown && !img.rtfPictHex.empty()) {
        img.data = HexToBytes(img.rtfPictHex);
        FlushCurrentParagraph(doc, currentParagraph, scopes, list);
        doc.elements.push_back(std::move(img));
    }
}

} // namespace Rte
