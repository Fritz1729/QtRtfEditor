#include "RtfCharset.h"
#include "RtfInputReader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>

namespace Rte {

namespace {

constexpr std::array<int, 0x100> kSymbolTable = {{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x20AC, 0x03D2, 0x2032, 0x2264, 0x2044, 0x221E, 0x0192, 0x2663,
    0x2666, 0x2665, 0x2660, 0x2194, 0x2190, 0x2191, 0x2192, 0x2193,
    0x00B0, 0x00B1, 0x2033, 0x2265, 0x00D7, 0x221D, 0x2202, 0x2022,
    0x00F7, 0x2260, 0x2261, 0x2248, 0x2026, 0xFFFD, 0xFFFD, 0x21B5,
    0x2135, 0x2111, 0x211C, 0x2118, 0x2297, 0x2295, 0x2205, 0x2229,
    0x222A, 0x2283, 0x2287, 0x2284, 0x2282, 0x2286, 0x2208, 0x2209,
    0x2220, 0x2207, 0x00AE, 0x00A9, 0x2122, 0x220F, 0x221A, 0x22C5,
    0x00AC, 0x2227, 0x2228, 0x21D4, 0x21D0, 0x21D1, 0x21D2, 0x21D3,
    0x25CA, 0x2329, 0x00AE, 0x00A9, 0x2122, 0x2211, 0x239B, 0x239C,
    0x239D, 0x23A1, 0x23A2, 0x23A3, 0x23A7, 0x23A8, 0x23A9, 0x23AA,
    0x232A, 0x222B, 0x2320, 0xFFFD, 0x2321, 0x239E, 0x239F, 0x23A0,
    0x23A4, 0x23A5, 0x23A6, 0x23AB, 0x23AC, 0x23AD,
    0, 0
}};

// Maps the non-identity Windows-1252 range 0x80-0x9F. 0xA0-0xFF are identity.
constexpr std::array<int, 32> kCp1252Table = {{
    0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
    0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
}};

} // namespace

int MapSymbolByte(int byte) {
    if (byte < 0 || byte > 0xFF) return byte;
    int cp = kSymbolTable[static_cast<std::size_t>(byte)];
    return cp == 0 ? byte : cp;
}

int MapCp1252Byte(int byte) {
    // Only 0x80-0x9F need mapping; 0xA0-0xFF (and below 0x80) are identity.
    if (byte < 0x80 || byte > 0x9F) return byte;
    return kCp1252Table[static_cast<std::size_t>(byte - 0x80)];
}

int MapHexByteToCodepoint(int byte, int fcharset, int codePage, const std::string& fontFamily) {
    if (fcharset == 2) {
        std::string lower = fontFamily;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                        [](char c) { return ToLowerAscii(c); });
        if (lower == "symbol") {
            return MapSymbolByte(byte);
        }
        // Font declared as Symbol charset but family name is not "Symbol" —
        // fall through to codepage-based decoding
    }
    if (byte < 0x80) return byte;
    if (codePage == 1252) {
        return MapCp1252Byte(byte);
    }
    return byte;
}

} // namespace Rte
