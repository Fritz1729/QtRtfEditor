#pragma once

#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace Rte {

[[nodiscard]] constexpr bool IsAlpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

[[nodiscard]] constexpr bool IsDigit(char c) {
    return std::isdigit(static_cast<unsigned char>(c));
}

[[nodiscard]] constexpr bool IsWhitespace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

[[nodiscard]] constexpr bool IsPrintable(char c) {
    return c >= ' ' && c <= '~';
}

[[nodiscard]] constexpr char ToLowerAscii(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

[[nodiscard]] constexpr bool IsHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

[[nodiscard]] constexpr uint8_t HexCharValue(char c) {
    if (!IsHexDigit(c)) throw std::runtime_error(std::string("invalid hex character: ") + c);
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
    if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
    return static_cast<uint8_t>(c - 'a' + 10);
}

class InputReader {
    std::string_view _input;
    size_t _pos = 0;
    size_t _iterations = 0;
    static constexpr size_t kMaxIterations = 10'000'000;

public:
    InputReader() = default;
    explicit InputReader(std::string_view input) : _input(input) {}

    // DoS guard: bounds the work a single parse can do. Call once per loop step.
    void CheckIteration() {
        if (++_iterations > kMaxIterations) throw std::runtime_error("parser iteration limit");
    }

    [[nodiscard]] bool IsEof() const { return _pos >= _input.size(); }
    [[nodiscard]] size_t Pos() const { return _pos; }
    [[nodiscard]] char Peek() const {
        if (IsEof()) throw std::runtime_error("Peek at end of input");
        return _input[_pos];
    }
    [[nodiscard]] constexpr bool PeekIs(char c, size_t offset = 0) const {
        return _pos + offset < _input.size() && _input[_pos + offset] == c;
    }

    [[nodiscard]] constexpr bool PeekIs(std::string_view s) const {
        if (_pos + s.size() > _input.size()) return false;
        return _input.compare(_pos, s.size(), s) == 0;
    }

    template<typename Pred>
    [[nodiscard]] constexpr bool PeekIf(Pred pred, size_t offset = 0) const {
        return _pos + offset < _input.size() ? pred(_input[_pos + offset]) : false;
    }

    char Advance();
    void AdvanceBy(size_t n);
    bool AdvanceIf(char c);

    void SkipAs(char expected);

    bool ConsumeMatch(std::string_view s);

    int ParseInt();
    int ReadDecimalDigits();
    std::pair<std::string, int> ReadControlWord();

    void ConsumeControlDelimiter(bool hasArg);
    void SkipWhitespace();
    void SkipDigits();

    [[nodiscard]] std::string Substring(size_t start, size_t end) const {
        return std::string(_input.substr(start, end - start));
    }

    // Returns the destination word of a {\*\word ...} group, or empty string.
    // Input position is preserved (lookahead only).
    [[nodiscard]] std::string ReadStarDestWord();

private:
    static int AccumulateDecimalDigit(int value, int digit);
    [[nodiscard]] bool Matches(std::string_view s) const;
};

} // namespace Rte
