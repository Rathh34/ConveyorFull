cmake_minimum_required(VERSION 3.24)
project(Conveyor C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Dependencies, fetched at configure time so the project builds with nothing but CLion/CMake installed
include(FetchContent)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SFML
    URL https://github.com/SFML/SFML/archive/refs/tags/3.0.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# Only the sources are used, pointing SOURCE_SUBDIR at a missing folder skips its own CMakeLists
FetchContent_Declare(imgui_sfml
    URL https://github.com/SFML/imgui-sfml/archive/refs/tags/v3.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake
)

# Single header, its CMakeLists only trips CMake 4 deprecation warnings
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake
)

FetchContent_MakeAvailable(SFML imgui imgui_sfml doctest)

find_package(OpenGL REQUIRED)

# imgui ships no CMake, the core plus the SFML backend
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_sfml_SOURCE_DIR}/imgui-SFML.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_sfml_SOURCE_DIR})
target_compile_definitions(imgui PUBLIC IMGUI_USER_CONFIG="imconfig-SFML.h")
target_link_libraries(imgui PUBLIC SFML::Graphics OpenGL::GL)

add_library(doctest INTERFACE)
target_include_directories(doctest INTERFACE ${doctest_SOURCE_DIR})

if(MSVC)
    set(CONVEYOR_WARNINGS /W4 /permissive-)
else()
    set(CONVEYOR_WARNINGS -Wall -Wextra -pedantic)
endif()

# ConveyorCore, STL only so the same sources drop into Unreal
add_library(ConveyorCore STATIC
    ConveyorCore/include/ConveyorCore/Types.h
    ConveyorCore/include/ConveyorCore/Network.h
    ConveyorCore/include/ConveyorCore/Simulation.h
    ConveyorCore/include/ConveyorCore/Actions.h
    ConveyorCore/include/ConveyorCore/Layout.h
    ConveyorCore/include/ConveyorCore/Factory.h
    ConveyorCore/src/Network.cpp
    ConveyorCore/src/Simulation.cpp
    ConveyorCore/src/Layout.cpp
    ConveyorCore/src/Factory.cpp
)
target_include_directories(ConveyorCore PUBLIC ConveyorCore/include)
target_compile_options(ConveyorCore PRIVATE ${CONVEYOR_WARNINGS})

# App
add_executable(Conveyor
    app/src/main.cpp
    app/src/Scenarios.h
    app/src/Scenarios.cpp
    app/src/View.h
    app/src/View.cpp
)
target_link_libraries(Conveyor PRIVATE ConveyorCore imgui)
target_compile_options(Conveyor PRIVATE ${CONVEYOR_WARNINGS})

# Tests
enable_testing()
add_executable(ConveyorTests
    tests/src/TestMain.cpp
    tests/src/TestUtils.h
    tests/src/TypesTests.cpp
    tests/src/NetworkTests.cpp
    tests/src/SimulationTests.cpp
    tests/src/ConservationTests.cpp
    tests/src/JunctionTests.cpp
    tests/src/SaturationTests.cpp
    tests/src/ScriptTests.cpp
    tests/src/HashTests.cpp
    tests/src/DeterminismTests.cpp
    tests/src/LayoutTests.cpp
    tests/src/FactoryTests.cpp
    tests/src/LockstepTests.cpp
    tests/src/WeightedMergerTests.cpp
)
target_link_libraries(ConveyorTests PRIVATE ConveyorCore doctest)
# Real std headers instead of doctest's forward declarations, recent MSVC warns on those
target_compile_definitions(ConveyorTests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
target_compile_options(ConveyorTests PRIVATE ${CONVEYOR_WARNINGS})
add_test(NAME ConveyorTests COMMAND ConveyorTests)

# Bench
add_executable(ConveyorBench
    bench/src/main.cpp
)
target_link_libraries(ConveyorBench PRIVATE ConveyorCore)
target_compile_options(ConveyorBench PRIVATE ${CONVEYOR_WARNINGS})
