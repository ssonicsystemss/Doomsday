cmake_minimum_required(VERSION 3.22)
project(FourGE1 VERSION 1.0.0)
include(${CMAKE_CURRENT_SOURCE_DIR}/../Shared/cmake/Doomsday.cmake)

# 4GE v1.0 - the REBUILD (owner 2026-12-20, FourGE/REBUILD_SPEC_V2.md): a modular kick design system on LANES (32 slots).
# Normal builds use 4GE. The opt-in beta uses a separate bundle so the released 4GE is never overwritten.
# NEW plugin code: the old 4GE (code Fg5K) ships beside it as "4GE OLD" so old FL projects keep their kicks.
option(FOURGE1_BETA "Build the side-by-side 4GE BETA VST3" OFF)
set(FOURGE1_NAME "4GE")
if(FOURGE1_BETA)
    set(FOURGE1_NAME "4GE BETA")
endif()
doomsday_plugin(FourGE1 FLAT
    NAME "${FOURGE1_NAME}"
    CODE Fg1L
    VENDOR "sonicsystems"
    CATEGORIES Instrument Drum
    SOURCES Source/PluginProcessor.cpp Source/GUI/PluginEditor.cpp Source/Core/Params.cpp
    TEST Tests/RenderTest.cpp)

# RenderTest creates multiple large processor fixtures in its full suite; keep MSVC's
# default 1 MiB executable stack from becoming the reason a DSP regression cannot run.
if(MSVC AND TARGET RenderTest)
    target_link_options(RenderTest PRIVATE /STACK:33554432)
endif()
