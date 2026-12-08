cmake_minimum_required(VERSION 3.21)
project(StudentProjectDesk VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

option(DESK_COVERAGE "Enable Clang source-based test coverage" OFF)
if(DESK_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "DESK_COVERAGE requires Clang")
    endif()
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Sql Widgets)
add_library(desk_core src/model.cpp src/service.cpp src/store.cpp src/demo.cpp)
target_include_directories(desk_core PUBLIC src)
target_link_libraries(desk_core PUBLIC Qt6::Core Qt6::Sql)

add_library(desk_widgets src/window.cpp src/forms.cpp)
target_link_libraries(desk_widgets PUBLIC desk_core Qt6::Widgets)
qt_add_resources(desk_widgets embedded_style
    PREFIX "/desk"
    BASE src
    FILES src/desk.qss src/chevron.png
)

add_executable(StudentProjectDesk MACOSX_BUNDLE WIN32 src/main.cpp)
target_link_libraries(StudentProjectDesk PRIVATE desk_widgets)
set_target_properties(StudentProjectDesk PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Учебные проекты"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.coursework.studentprojectdesk"
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_executable(desk_tests tests/desk_tests.cpp)
    set_target_properties(desk_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(desk_tests PRIVATE desk_core Qt6::Test)
    add_test(NAME desk_core COMMAND desk_tests)
    add_executable(window_tests tests/window_tests.cpp)
    set_target_properties(window_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(window_tests PRIVATE desk_widgets Qt6::Test)
    add_test(NAME desk_window COMMAND window_tests)
    set_tests_properties(desk_window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 25)
endif()

find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)
if(Doxygen_FOUND)
    set(DOXYGEN_PROJECT_NAME "Student Project Desk")
    set(DOXYGEN_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/docs")
    set(DOXYGEN_GENERATE_LATEX NO)
    set(DOXYGEN_DOTFILE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/docs")
    set(DOXYGEN_DOT_IMAGE_FORMAT svg)
    set(DOXYGEN_QUIET YES)
    set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
    set(DOXYGEN_USE_MDFILE_AS_MAINPAGE "${CMAKE_CURRENT_SOURCE_DIR}/docs/architecture.md")
    doxygen_add_docs(docs src docs/architecture.md COMMENT "Generate Doxygen documentation")
endif()
