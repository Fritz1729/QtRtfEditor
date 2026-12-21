# QtRtfEditor — CMakeLists.txt (Library)
#
# Two targets:
#  - QtRtfEditorInternal: parser, import, export, types and conversions.
#    Object library, never installed; its objects are merged into
#    QtRtfEditor, and in-repo consumers (tests) link it directly.
#  - QtRtfEditor: the installed public API, only RichTextEdit.
#    Public headers are RichTextEdit.h and RteExport.h, installed under
#    ${CMAKE_INSTALL_INCLUDEDIR}/RichTextEdit and included as
#    <RichTextEdit/RichTextEdit.h>.

set(_rte_lib_type STATIC)
if(BUILD_SHARED_LIBS)
    set(_rte_lib_type SHARED)
endif()

# --- Internal implementation (not installed) ---

add_library(QtRtfEditorInternal OBJECT
    RtfExport.h
    RtfExport.cpp
    RtfExportContext.h
    RtfExportContext.cpp
    RtfExportResources.cpp
    RtfExportImages.cpp
    RtfExportTables.cpp
    RtfExportBlocks.cpp
    RtfTypes.h
    RtfQtConversions.h
    RtfParser.h
    RtfParserContext.h
    RtfParserContext.cpp
    RtfParser.cpp
    RtfParserTable.h
    RtfParserTable.cpp
    RtfParserColortbl.cpp
    RtfParserFonttbl.cpp
    RtfParserListtable.cpp
    RtfParserPict.cpp
    RtfInputReader.h
    RtfInputReader.cpp
    RtfCharset.h
    RtfCharset.cpp
    RtfControl.h
    RtfControl.cpp
    RtfImport.h
    RtfImport.cpp
)

add_library(QtRtfEditor::Internal ALIAS QtRtfEditorInternal)

target_include_directories(QtRtfEditorInternal
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
)

target_link_libraries(QtRtfEditorInternal
    PUBLIC
        Qt6::Widgets
)

set_target_properties(QtRtfEditorInternal PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

# --- Public facade (installed) ---

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/RichTextEdit.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/RichTextEdit/RichTextEdit.h"
    COPYONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/RteExport.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/RichTextEdit/RteExport.h"
    COPYONLY
)

add_library(QtRtfEditor ${_rte_lib_type}
    RichTextEdit.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/include/RichTextEdit/RichTextEdit.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/RichTextEdit/RteExport.h"
)

# The generated header is a copy of src/RichTextEdit.h; moc only the
# original (found via RichTextEdit.cpp's directory).
set_source_files_properties(
    "${CMAKE_CURRENT_BINARY_DIR}/include/RichTextEdit/RichTextEdit.h"
    PROPERTIES SKIP_AUTOMOC ON
)

add_library(QtRtfEditor::QtRtfEditor ALIAS QtRtfEditor)

target_include_directories(QtRtfEditor
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(QtRtfEditor
    PUBLIC
        Qt6::Widgets
)

# Merge the internal objects into the facade; linking the object library
# would put it in the exported link interface. Internal include dirs are
# still needed to compile RichTextEdit.cpp.
target_include_directories(QtRtfEditor
    PRIVATE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
)
target_sources(QtRtfEditor PRIVATE $<TARGET_OBJECTS:QtRtfEditorInternal>)

target_compile_definitions(QtRtfEditor
    PRIVATE RTE_BUILD_LIBRARY
)

if(NOT _rte_lib_type STREQUAL "SHARED")
    target_compile_definitions(QtRtfEditor
        INTERFACE RTE_STATIC
    )
endif()

set_target_properties(QtRtfEditor PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

# --- Installation ---

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/RichTextEdit.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RteExport.h"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/RichTextEdit
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QtRtfEditorConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QtRtfEditorConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QtRtfEditor
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QtRtfEditorConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QtRtfEditorConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QtRtfEditorConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QtRtfEditor
)

install(TARGETS QtRtfEditor
    EXPORT QtRtfEditorTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(EXPORT QtRtfEditorTargets
    NAMESPACE QtRtfEditor::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QtRtfEditor
)
