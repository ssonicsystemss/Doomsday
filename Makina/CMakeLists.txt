cmake_minimum_required(VERSION 3.22)
project(Makina VERSION 0.1.0)
include(${CMAKE_CURRENT_SOURCE_DIR}/../Shared/cmake/Doomsday.cmake)

# MAKINA - synthesizer for the Makina genre. DSP + presets: Claude. The window here is a plain TEST window; the final GUI comes from ChatGPT.
if(MSVC)
    add_compile_options(/utf-8)
endif()
doomsday_plugin(Makina
    NAME "MAKINA"
    CODE Mkna
    VENDOR "sonicsystems"
    CATEGORIES Instrument Synth
    FLAT
    SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp
    TEST Tests/RenderTest.cpp)
