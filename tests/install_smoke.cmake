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

_run(${_consumer} -S "${QT_RTF_EDITOR_SOURCE_DIR}/tests/smoke_consumer"
        -B "${_consumer_build}"
        -DCMAKE_BUILD_TYPE=${QT_RTF_EDITOR_CONFIG}
        -DQtRtfEditor_DIR=${_prefix}/lib/cmake/QtRtfEditor)

_run(${_consumer} --build "${_consumer_build}" --config "${QT_RTF_EDITOR_CONFIG}")

set(_env "QT_QPA_PLATFORM=offscreen")

if(CMAKE_HOST_WIN32)
    set(_exe "${_consumer_build}/Release/smoke_consumer.exe")
else()
    set(_exe "${_consumer_build}/smoke_consumer")
endif()

_run(${CMAKE_COMMAND} -E env ${_env} "${_exe}")
