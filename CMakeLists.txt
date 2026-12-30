cmake_minimum_required(VERSION 3.21)
project(FileCensus VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8 /permissive-)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

option(BUILD_GUI "Build Qt 6 Widgets GUI application" ON)

# Core library (pure C++17, zero Qt dependency, zero network, strictly read-only metadata)
add_library(filecensus_core STATIC
    src/core/ScanTypes.h
    src/core/CategoryConfig.h
    src/core/CategoryConfig.cpp
    src/core/ScanEngine.h
    src/core/ScanEngine.cpp
    src/core/ReportExporter.h
    src/core/ReportExporter.cpp
)
target_include_directories(filecensus_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(filecensus_core PUBLIC
    FILECENSUS_VERSION="${PROJECT_VERSION}"
)

# Console CLI executable (Milestone 1)
add_executable(filecensus_cli
    src/cli/main.cpp
)
target_link_libraries(filecensus_cli PRIVATE filecensus_core)

# Copy default categories.json next to binaries
add_custom_command(TARGET filecensus_cli POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/config/categories.json"
        "$<TARGET_FILE_DIR:filecensus_cli>/categories.json"
)

# Qt 6 GUI executable (Milestones 3-6)
if(BUILD_GUI)
    find_package(Qt6 COMPONENTS Widgets LinguistTools QUIET)
    if(Qt6_FOUND)
        qt_standard_project_setup(I18N_SOURCE_LANGUAGE en)

        set(GUI_SOURCES
            src/gui/main.cpp
            src/gui/MainWindow.h
            src/gui/MainWindow.cpp
            src/gui/ScanWorker.h
            src/gui/ScanWorker.cpp
            src/gui/RootListWidget.h
            src/gui/RootListWidget.cpp
            src/gui/ResultModels.h
            src/gui/ResultModels.cpp
        )
        if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc")
            list(APPEND GUI_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc")
        endif()

        qt_add_executable(FileCensus WIN32 ${GUI_SOURCES})
        qt_add_translations(FileCensus
            TS_FILES translations/filecensus_zh_CN.ts
            RESOURCE_PREFIX "/i18n"
        )
        target_link_libraries(FileCensus PRIVATE
            filecensus_core
            Qt6::Widgets
        )
        add_custom_command(TARGET FileCensus POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/config/categories.json"
                "$<TARGET_FILE_DIR:FileCensus>/categories.json"
        )
    else()
        message(STATUS "Qt6 Widgets/LinguistTools not found; skipping GUI target (set CMAKE_PREFIX_PATH to Qt6 kit to enable).")
    endif()
endif()
