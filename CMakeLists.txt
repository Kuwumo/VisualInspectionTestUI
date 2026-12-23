cmake_minimum_required(VERSION 3.20)
project(VisualInspectionTestUI VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.11 REQUIRED COMPONENTS Widgets Network)

qt_add_executable(VisualInspectionTestUI WIN32
    src/main.cpp
    src/ProtocolClient.h
    src/ProtocolClient.cpp
    src/MainWindow.h
    src/MainWindow.cpp
)

target_link_libraries(VisualInspectionTestUI PRIVATE Qt6::Widgets Qt6::Network)
target_compile_options(VisualInspectionTestUI PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

set_target_properties(VisualInspectionTestUI PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

if(WIN32)
    add_custom_command(TARGET VisualInspectionTestUI POST_BUILD
        COMMAND Qt6::windeployqt
            "$<IF:$<CONFIG:Debug>,--debug,--release>"
            "$<TARGET_FILE:VisualInspectionTestUI>"
        COMMENT "Deploying Qt runtime and plugins"
        VERBATIM
    )
endif()
