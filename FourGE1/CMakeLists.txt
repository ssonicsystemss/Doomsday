cmake_minimum_required(VERSION 3.22)
project(FourGE1 VERSION 1.0.0)
include(${CMAKE_CURRENT_SOURCE_DIR}/../Shared/cmake/Doomsday.cmake)

# 4GE v1.0 - the REBUILD (owner 2026-12-20, FourGE/REBUILD_SPEC_V2.md): a modular kick design system on LANES (32 slots).
# Builds as "4GE" (4GE.vst3) - up4date delivers it as an update of 4GE once it replaces the old one (FourGE/REBUILD_V1.md 5);
# NEW plugin code: the old 4GE (code Fg5K) ships beside it as "4GE OLD" so old FL projects keep their kicks.
doomsday_plugin(FourGE1 FLAT
    NAME "4GE"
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
