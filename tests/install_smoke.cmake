# Install smoke test: install the built tree to a scratch prefix, then
# configure, build, and run tests/smoke_consumer against the installed
# package only (find_package). Proves the installed header layout and
# imported target work for an external consumer.
# Required -D variables: QT_RTF_EDITOR_SOURCE_DIR, QT_RTF_EDITOR_BINARY_DIR.
# Optional: QT_RTF_EDITOR_CONFIG (default Release).

if(NOT DEFINED QT_RTF_EDITOR_SOURCE_DIR OR NOT DEFINED QT_RTF_EDITOR_BINARY_DIR)
    message(FATAL_ERROR "QT_RTF_EDITOR_SOURCE_DIR and QT_RTF_EDITOR_BINARY_DIR are required")
endif()

if(NOT DEFINED QT_RTF_EDITOR_CONFIG)
    set(QT_RTF_EDITOR_CONFIG Release)
endif()

set(_prefix "${QT_RTF_EDITOR_BINARY_DIR}/install-smoke")
set(_consumer_build "${QT_RTF_EDITOR_BINARY_DIR}/install-smoke-build")
set(_consumer "${CMAKE_COMMAND}")

function(_run)
    message(STATUS "install-smoke: ${ARGN}")
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE _result
        OUTPUT_VARIABLE _out
        ERROR_VARIABLE _err
    )
    if(NOT _result EQUAL 0)
        message(STATUS "${_out}")
        message(STATUS "${_err}")
        message(FATAL_ERROR "install-smoke command failed (${_result}): ${ARGN}")
    endif()
endfunction()

_run(${_consumer} --install "${QT_RTF_EDITOR_BINARY_DIR}"
        --prefix "${_prefix}" --config "${QT_RTF_EDITOR_CONFIG}")

# Match the MSVC runtime library of the built library (root CMakeLists.txt
# forces static CRT for static builds); otherwise the consumer defaults to
# the dynamic CRT and linking fails with LNK2038.
set(_consumer_args -S "${QT_RTF_EDITOR_SOURCE_DIR}/tests/smoke_consumer"
        -B "${_consumer_build}"
        -DCMAKE_BUILD_TYPE=${QT_RTF_EDITOR_CONFIG}
        -DQtRtfEditor_DIR=${_prefix}/lib/cmake/QtRtfEditor)
if(CMAKE_HOST_WIN32)
    set(_crt "MultiThreaded")
    if(QT_RTF_EDITOR_CONFIG STREQUAL "Debug")
        string(APPEND _crt "Debug")
    endif()
    if(QT_RTF_EDITOR_SHARED)
        string(APPEND _crt "DLL")
    endif()
    list(APPEND _consumer_args -DCMAKE_MSVC_RUNTIME_LIBRARY=${_crt})
endif()

_run(${_consumer} ${_consumer_args})

_run(${_consumer} --build "${_consumer_build}" --config "${QT_RTF_EDITOR_CONFIG}")

set(_env "QT_QPA_PLATFORM=offscreen")

if(CMAKE_HOST_WIN32)
    set(_exe_dir "${_consumer_build}/${QT_RTF_EDITOR_CONFIG}")
    set(_exe "${_exe_dir}/smoke_consumer.exe")
    # The consumer exe needs the installed library DLL next to it. Where
    # install(TARGETS) puts a Windows DLL (bin/, lib/, or a config
    # subfolder of either) is generator-dependent, so search the whole
    # prefix recursively. Static builds install no DLL at all.
    file(GLOB_RECURSE _prefix_dlls "${_prefix}/*.dll")
    if(QT_RTF_EDITOR_SHARED AND NOT _prefix_dlls MATCHES "QtRtfEditor")
        file(GLOB_RECURSE _prefix_files "${_prefix}/*")
        message(FATAL_ERROR
            "install-smoke: QtRtfEditor.dll not found under ${_prefix}:\n"
            "  ${_prefix_files}")
    endif()
    foreach(_dll IN LISTS _prefix_dlls)
        file(COPY "${_dll}" DESTINATION "${_exe_dir}")
    endforeach()
    # Also place the Qt DLLs next to the exe so startup does not depend on
    # the CI Test step having put $QTDIR/bin on PATH.
    if(DEFINED ENV{QTDIR} AND NOT "$ENV{QTDIR}" STREQUAL "")
        file(GLOB _qt_dlls "$ENV{QTDIR}/bin/*.dll")
        foreach(_dll IN LISTS _qt_dlls)
            file(COPY "${_dll}" DESTINATION "${_exe_dir}")
        endforeach()
        list(APPEND _env "PATH=$ENV{QTDIR}/bin\\;$ENV{PATH}")
    endif()
else()
    set(_exe "${_consumer_build}/smoke_consumer")
endif()

_run(${CMAKE_COMMAND} -E env ${_env} "${_exe}")
