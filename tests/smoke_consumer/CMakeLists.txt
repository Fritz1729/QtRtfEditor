cmake_minimum_required(VERSION 3.21)

project(QtRtfEditorSmokeConsumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(QtRtfEditor REQUIRED)

add_executable(smoke_consumer main.cpp)

target_link_libraries(smoke_consumer PRIVATE
    QtRtfEditor::QtRtfEditor
    Qt6::Widgets
)
