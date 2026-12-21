#include "RtfParser.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, std::size_t size) {
    if (data == nullptr || size == 0 || size > (1u << 20)) {
        return 0;
    }
    try {
        Rte::RtfParser{}.Parse(
            std::string(reinterpret_cast<const char*>(data), size));
    } catch (...) {
        // Parse errors are expected; only crashes / sanitizer findings matter.
    }
    return 0;
}
