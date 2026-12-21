#include "RtfInputReader.h"

#include <limits>
#include <stdexcept>

namespace Rte {

int InputReader::AccumulateDecimalDigit(int value, int digit) {
    if (value > (std::numeric_limits<int>::max() - digit) / 10)
        throw std::runtime_error("integer overflow in RTF input");
    return value * 10 + digit;
}

char InputReader::Advance() {
    if (IsEof()) throw std::runtime_error("Advance at end of input");
    return _input[_pos++];
}

void InputReader::AdvanceBy(size_t n) {
    if (n > _input.size() - _pos)
        throw std::runtime_error("AdvanceBy past end of input");
    _pos += n;
}

bool InputReader::AdvanceIf(char c) {
    if (_pos < _input.size() && _input[_pos] == c) { _pos++; return true; }
    return false;
}

bool InputReader::Matches(std::string_view s) const {
    if (_pos + s.size() > _input.size()) return false;
    if (_input.compare(_pos, s.size(), s) != 0) return false;
    if (_pos + s.size() < _input.size() && IsWordChar(_input[_pos + s.size()])) return false;
    return true;
}

bool InputReader::ConsumeMatch(std::string_view s) {
    if (Matches(s)) {
        _pos += s.size();
        return true;
    }
    return false;
}

int InputReader::ParseInt() {
    return ReadDecimalDigits();
}

int InputReader::ReadDecimalDigits() {
    int value = 0;
    while (!IsEof() && IsDigit(_input[_pos])) {
        value = AccumulateDecimalDigit(value, _input[_pos] - '0');
        ++_pos;
    }
    return value;
}

std::pair<std::string, int> InputReader::ReadControlWord() {
    std::string word;
    int arg = 0;
    bool hasArg = false;
    while (!IsEof() && (IsWordChar(_input[_pos]) || IsDigit(_input[_pos]))) {
        if (_input[_pos] >= '0' && _input[_pos] <= '9') {
            arg = AccumulateDecimalDigit(arg, _input[_pos] - '0');
            hasArg = true;
        } else {
            word += static_cast<char>(static_cast<unsigned char>(_input[_pos]) | 0x20);
        }
        _pos++;
    }
    return {word, hasArg ? arg : -1};
}

void InputReader::ConsumeControlDelimiter(bool hasArg) {
    if (hasArg && !IsEof() && !IsWordChar(_input[_pos]) && _input[_pos] != '\\' &&
            _input[_pos] != '}' && _input[_pos] != '{') {
        _pos++;
    } else if (!hasArg && !IsEof() && _input[_pos] == ' ') {
        _pos++;
    }
}

void InputReader::SkipAs(char expected) {
    if (IsEof() || _input[_pos] != expected) {
        throw std::runtime_error(std::string("unexpected input, expected '") + expected + "'");
    }
    _pos++;
}

void InputReader::SkipWhitespace() {
    while (!IsEof() && IsWhitespace(_input[_pos])) {
        _pos++;
    }
}

void InputReader::SkipDigits() {
    while (!IsEof() && IsDigit(_input[_pos])) {
        _pos++;
    }
}

std::string InputReader::ReadStarDestWord() {
    if (!PeekIs("\\*")) return {};
    size_t saved = Pos();
    AdvanceBy(2);
    SkipWhitespace();
    std::string word;
    if (!IsEof() && PeekIs('\\')) {
        Advance();
        SkipWhitespace();
        if (!IsEof() && IsWordChar(Peek())) {
            auto [w, a] = ReadControlWord();
            word = w;
        }
    }
    _pos = saved;
    return word;
}

} // namespace Rte
