# tests/CMakeLists.txt

find_package(Qt6 REQUIRED COMPONENTS Test Widgets)

set(TEST_LIBS
    QtRtfEditor::QtRtfEditor
    QtRtfEditor::Internal
    Qt6::Test
)

# ── test_protected_ranges ──

add_executable(test_protected_ranges
    TestProtectedRanges.cpp
)

target_link_libraries(test_protected_ranges PRIVATE ${TEST_LIBS})
add_test(NAME test_protected_ranges COMMAND test_protected_ranges)

# ── test_parser: parser-only tests (RtfParser, no comparator/editor) ──

add_executable(test_parser
    TestParser.cpp
)

target_link_libraries(test_parser PRIVATE ${TEST_LIBS})
add_test(NAME test_parser COMMAND test_parser)

# ── test_rtf_structural: atomic unit tests for CompareRtf() ──

add_executable(test_rtf_structural
    TestSemanticComparison.cpp
    RtfCompare.cpp
    RtfCompare.h
)

target_link_libraries(test_rtf_structural PRIVATE ${TEST_LIBS})
add_test(NAME test_rtf_structural COMMAND test_rtf_structural)

# ── test_roundtrip: data-driven, iterates over TestData/*.rtf ──

add_executable(test_roundtrip
    TestRoundtrip.cpp
    RtfCompare.cpp
    RtfCompare.h
)

target_link_libraries(test_roundtrip PRIVATE ${TEST_LIBS})
add_test(NAME test_roundtrip COMMAND test_roundtrip ${CMAKE_CURRENT_SOURCE_DIR}/TestData)

set_tests_properties(test_protected_ranges test_parser test_rtf_structural test_roundtrip
    PROPERTIES TIMEOUT 15)

# Install smoke test: external consumer against the installed package only.
# The script installs the current build to a scratch prefix, then configures,
# builds, and runs tests/smoke_consumer with find_package.
if(BUILD_SHARED_LIBS)
    set(_rte_install_smoke_shared ON)
else()
    set(_rte_install_smoke_shared OFF)
endif()

add_test(NAME install_smoke
    COMMAND ${CMAKE_COMMAND}
        -DQT_RTF_EDITOR_SOURCE_DIR=${CMAKE_SOURCE_DIR}
        -DQT_RTF_EDITOR_BINARY_DIR=${CMAKE_BINARY_DIR}
        -DQT_RTF_EDITOR_CONFIG=$<CONFIG>
        -DQT_RTF_EDITOR_SHARED=${_rte_install_smoke_shared}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/install_smoke.cmake
)
set_tests_properties(install_smoke PROPERTIES TIMEOUT 300)

# ── fuzz_parse: libFuzzer target for RtfParser (Clang only) ──

option(BUILD_FUZZING "Build the libFuzzer target" OFF)
if(BUILD_FUZZING)
    add_executable(fuzz_parse fuzz_parse.cpp)
    target_link_libraries(fuzz_parse PRIVATE QtRtfEditor::Internal)
    target_compile_options(fuzz_parse PRIVATE
        -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all)
    target_link_options(fuzz_parse PRIVATE
        -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all)
endif()
