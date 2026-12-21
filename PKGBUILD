# Maintainer: F1729

pkgname=qt-rtf-editor
_pkgbasename=QtRtfEditor
pkgrel=1

pkgver() {
  local repo_root
  repo_root="$(dirname "${BASH_SOURCE[0]}")"
  grep 'VERSION' "$repo_root/CMakeLists.txt" | grep -v 'cmake_minimum_required' | grep -oE '[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?' | head -n 1
}
pkgdesc='QTextEdit subclass with partial RTF support'
arch=('x86_64' 'aarch64')
url='https://github.com/Fritz1729/QtRtfEditor'
license=('LGPL-3.0-only')
depends=('qt6-base')
makedepends=('cmake' 'ninja' 'qt6-base')
checkdepends=('qt6-base')
source=()
sha256sums=()

prepare() {
  local repo_root
  repo_root="$(dirname "${BASH_SOURCE[0]}")"

  # Create a clean source tarball from the repository root.
  tar -czf archive.tar.gz \
    --exclude='.git' \
    --exclude='3rdparty' \
    --exclude='tmp' \
    --exclude='Testing' \
    --exclude='pkg' \
    --exclude='build' \
    --exclude='*.tar.gz' \
    --exclude='*.pkg.tar.zst' \
    --exclude='.qtrtfeditor_recent.txt' \
    --exclude='.opencode' \
    --exclude='RTF_COVERAGE_PLAN.md' \
    --exclude='documentation' \
    -C "$repo_root" .

  # Extract into a directory outside the repo to avoid name collision with src/.
  mkdir -p "$srcdir"
  tar -xzf archive.tar.gz -C "$srcdir" --strip-components=1
  rm archive.tar.gz

  # Remove demo; keep tests/ for check() phase.
  rm -rf "${srcdir:?}/demo"

  # Replace root CMakeLists.txt with a minimal build-only version.
  # Also replace src/CMakeLists.txt with the library-specific version
  # (the seed tarball contains the root project file there).
  _cmake_ver=$(grep 'VERSION' "$repo_root/CMakeLists.txt" | grep -v 'cmake_minimum_required' | grep -oE '[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?' | head -n 1)
  cat > "${srcdir}/CMakeLists.txt" << CMAKE
cmake_minimum_required(VERSION 3.16)
project(QtRtfEditor
     VERSION ${_cmake_ver}
    DESCRIPTION "QTextEdit subclass with partial RTF support"
    HOMEPAGE_URL https://github.com/Fritz1729/QtRtfEditor
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_subdirectory(src)

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(CTest)
    add_subdirectory(tests)
endif()
CMAKE

  # Create cmake config file (needed by src/CMakeLists.txt).
  mkdir -p "${srcdir}/src/cmake"
  cat > "${srcdir}/src/cmake/QtRtfEditorConfig.cmake.in" << 'CMAKE'
@PACKAGE_INIT@

include(CMakeFindDependencyMacro)
find_dependency(Qt6 REQUIRED COMPONENTS Widgets)

include("${CMAKE_CURRENT_LIST_DIR}/QtRtfEditorTargets.cmake")

check_required_components(QtRtfEditor)
CMAKE

  # Library-specific CMakeLists.txt.
  cat > "${srcdir}/src/CMakeLists.txt" << 'CMAKE'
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
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(EXPORT QtRtfEditorTargets
    NAMESPACE QtRtfEditor::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QtRtfEditor
)
CMAKE
}

build() {
  rm -rf "$srcdir/build"
  cmake -B build -S "$srcdir" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_SHARED_LIBS=ON \
    -DBUILD_TESTING=ON \
    -G Ninja
  cmake --build build
}

check() {
  ctest --test-dir build --output-on-failure
}

package() {
  cmake --install build --prefix "${pkgdir}/usr"
  install -Dm644 "${srcdir}/LICENSE" "${pkgdir}/usr/share/licenses/${pkgname}/LICENSE"
  install -Dm644 "${srcdir}/licenses/LGPL-3.0-only.txt" "${pkgdir}/usr/share/licenses/${pkgname}/LGPL-3.0-only.txt"
  install -Dm644 "${srcdir}/licenses/GPL-3.0-only.txt" "${pkgdir}/usr/share/licenses/${pkgname}/GPL-3.0-only.txt"
}
