# =====================================================================
#  up4date (was 4GE UPDATER) - a small tray app (Windows): keeps the latest 4GE + 4TUNE test builds (GitHub Releases "4ge-latest") installed in
#  C:\Program Files\Common Files\VST3, silently, in the background. The 4GE look + the sonicsystems badge.
#  Built by .github/workflows/build-4ge-updater.yml; JUCE 8.0.10 like the plugins.
# =====================================================================
cmake_minimum_required(VERSION 3.22)
project(FourGEUpdater VERSION 2.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(SHARED "${CMAKE_CURRENT_LIST_DIR}/../../../Shared")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/JUCE" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_gui_app(FourGEUpdater PRODUCT_NAME "up4date" COMPANY_NAME "sonicsystems" VERSION 2.0.0
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/up4date_icon.png")   # "u4d": white letters, a red 4 (owner 2026-12-04) - the exe, the shortcut, the window
juce_add_binary_data(FourGEUpdaterData SOURCES
    ${SHARED}/Resources/Fonts/BarlowSemiCondensed-Medium.ttf
    ${SHARED}/Resources/Fonts/BarlowSemiCondensed-Bold.ttf
    Resources/up4date_icon.png)
target_sources(FourGEUpdater PRIVATE Source/Main.cpp)
# the updater's own build (CI = the commit sha; a local build = "dev" and never replaces itself)
set(UPDATER_BUILD "dev" CACHE STRING "4GE Updater build id (CI: the commit sha)")
target_include_directories(FourGEUpdater PRIVATE ${SHARED}/Source)
target_compile_definitions(FourGEUpdater PRIVATE JUCE_WEB_BROWSER=0 $<$<NOT:$<PLATFORM_ID:Windows>>:JUCE_USE_CURL=0> JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:FourGEUpdater,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:FourGEUpdater,JUCE_VERSION>" JUCE_DISPLAY_SPLASH_SCREEN=0
    UPDATER_BUILD="${UPDATER_BUILD}")
target_link_libraries(FourGEUpdater PRIVATE FourGEUpdaterData juce::juce_gui_extra juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(MSVC)
    # writing into Program Files needs administrator rights: the app always asks Windows for them (the logon task runs it with
    # the highest rights, so there is no prompt in the background)
    target_link_options(FourGEUpdater PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()
