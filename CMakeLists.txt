cmake_minimum_required(VERSION 3.22)
project(WavejackersHitGen VERSION 3.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
  if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary" FORCE)
  endif()
endif()
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # statik CRT: kullanıcıda ekstra kurulum gerekmez
endif()

# JUCE: -DHITGEN_JUCE_DIR=<yol> verilirse oradan, yoksa GitHub'dan 8.0.10 indirilir
set(HITGEN_JUCE_DIR "" CACHE PATH "Local JUCE checkout")
if(HITGEN_JUCE_DIR)
  add_subdirectory(${HITGEN_JUCE_DIR} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# RTNeural (sinir ağı çıkarımı): -DHITGEN_USE_RTNEURAL=ON ile açılır; kapalıyken NeuralBassProcessor bypass eder.
option(HITGEN_USE_RTNEURAL "Link RTNeural for NeuralBassProcessor" OFF)
if(HITGEN_USE_RTNEURAL)
  include(FetchContent)
  FetchContent_Declare(RTNeural GIT_REPOSITORY https://github.com/jatinchowdhury18/RTNeural.git GIT_TAG 95c3c0f987a6fe903e7eec71e797405dbed7caf7)
  set(RTNEURAL_EIGEN OFF CACHE BOOL "" FORCE)
  set(RTNEURAL_XSIMD OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(RTNeural)
endif()
option(HITGEN_BUILD_TESTS "Build test programs" ON)
set(HITGEN_FORMATS VST3 Standalone CACHE STRING "Plugin formats")
if(APPLE)
  set(HITGEN_FORMATS VST3 AU Standalone CACHE STRING "Plugin formats" FORCE)
endif()

juce_add_plugin(WavejackersHitGen
  COMPANY_NAME "Wavejackers"
  BUNDLE_ID "com.wavejackers.hitgen"
  PLUGIN_MANUFACTURER_CODE Wjck
  PLUGIN_CODE Hgen
  IS_SYNTH TRUE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "HitGen records your voice for the Choir tab."
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Synth Generator
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  FORMATS ${HITGEN_FORMATS}
  PRODUCT_NAME "Wavejackers HitGen"
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(HitGenData SOURCES
  Resources/hitgen-data.json
  Resources/fonts/NotoSans-Regular.ttf
  Resources/fonts/NotoSans-Bold.ttf
  Resources/fonts/NotoSansArabic-Regular.ttf
  Resources/fonts/NotoSansArabic-Bold.ttf
  Resources/fonts/NotoSansDevanagari-Regular.ttf
  Resources/fonts/NotoSansDevanagari-Bold.ttf
  Resources/characters/elder.png
  Resources/characters/angel_m.png
  Resources/characters/angel_f.png
  Resources/characters/elder_head.png
  Resources/intro/intro.wav
  Resources/als/HitGenTemplate.als)
set_target_properties(HitGenData PROPERTIES POSITION_INDEPENDENT_CODE ON)

# zstd (yalnızca açma): Serum 2 presetleri zstd ile sıkıştırılır. -DHITGEN_ZSTD_DIR=<yol> ya da GitHub'dan v1.5.6
set(HITGEN_ZSTD_DIR "" CACHE PATH "Local zstd checkout")
if(NOT HITGEN_ZSTD_DIR)
  include(FetchContent)
  if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
  endif()
  FetchContent_Declare(zstd GIT_REPOSITORY https://github.com/facebook/zstd.git GIT_TAG v1.5.6 GIT_SHALLOW TRUE)
  FetchContent_GetProperties(zstd)
  if(NOT zstd_POPULATED)
    FetchContent_Populate(zstd)
  endif()
  set(HITGEN_ZSTD_DIR ${zstd_SOURCE_DIR})
endif()
file(GLOB HITGEN_ZSTD_SRC ${HITGEN_ZSTD_DIR}/lib/common/*.c ${HITGEN_ZSTD_DIR}/lib/decompress/*.c)
add_library(hg_zstd STATIC ${HITGEN_ZSTD_SRC})
target_include_directories(hg_zstd PUBLIC ${HITGEN_ZSTD_DIR}/lib)
target_compile_definitions(hg_zstd PRIVATE ZSTD_DISABLE_ASM=1 ZSTD_LEGACY_SUPPORT=0 DEBUGLEVEL=0)
set_target_properties(hg_zstd PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(HITGEN_CORE_SOURCES Source/Data.cpp Source/Generator.cpp)
set(HITGEN_DSP_SOURCES Source/SynthX.cpp Source/Synth.cpp Source/DrumMachine.cpp Source/Loudness.cpp)

target_sources(WavejackersHitGen PRIVATE
  ${HITGEN_CORE_SOURCES} ${HITGEN_DSP_SOURCES}
  Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Ui.cpp Source/SoundParams.cpp Source/Presets.cpp Source/SoundPage.cpp Source/SynthXPanel.cpp Source/SoundPrompt.cpp Source/DescribePanel.cpp Source/ArrangePlan.cpp Source/ModesPanel.cpp Source/LoopPage.cpp Source/LoopForge.cpp Source/Choir.cpp Source/Stage3D.cpp Source/ChoirPage.cpp Source/PresetPage.cpp Source/ProjectPage.cpp Source/SampleLib.cpp Source/FlpWriter.cpp Source/AlsWriter.cpp Source/AutoMix.cpp Source/Arrangement.cpp Source/CoProducer.cpp Source/ProducerPanels.cpp Source/IntroOverlay.cpp Source/Import.cpp Source/RefAnalysis.cpp Source/TrackDna.cpp Source/RefEngine.cpp Source/DnaLibrary.cpp Source/ReferencePage.cpp Source/OrbView.cpp Source/LayerList.cpp Source/Assist.cpp Source/VariationGrid.cpp Source/MidiLearn.cpp Source/DrumPage.cpp Source/Assistant.cpp)

set(HITGEN_DEFS
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0
  JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_MP3AUDIOFORMAT=1)
if(APPLE OR WIN32)
  list(REMOVE_ITEM HITGEN_DEFS JUCE_ALSA=0 JUCE_JACK=0)
endif()
target_compile_definitions(WavejackersHitGen PUBLIC ${HITGEN_DEFS})
target_link_libraries(WavejackersHitGen
  PRIVATE HitGenData hg_zstd juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(HITGEN_BUILD_TESTS)
  # Üretici testi: web motoruyla birebir aynı MIDI
  juce_add_console_app(HitGenGenTest PRODUCT_NAME "HitGenGenTest")
  target_sources(HitGenGenTest PRIVATE tests/GenTest.cpp ${HITGEN_CORE_SOURCES})
  target_compile_definitions(HitGenGenTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(HitGenGenTest PRIVATE HitGenData juce::juce_core PUBLIC juce::juce_recommended_config_flags)

  # Referans ses / Track DNA testi (hızlı, eklenti gerektirmez)
  juce_add_console_app(HitGenRefTest PRODUCT_NAME "HitGenRefTest")
  target_sources(HitGenRefTest PRIVATE tests/RefTest.cpp Source/Assist.cpp Source/RefAnalysis.cpp Source/TrackDna.cpp Source/SoundParams.cpp)
  target_compile_definitions(HitGenRefTest PRIVATE ${HITGEN_DEFS})
  target_link_libraries(HitGenRefTest PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

  # Kararlılık testi: işlemciyi doğrudan çalıştırır (rastgele parametre, durum kaydet/yükle, NaN, CPU ölçümü)
  juce_add_console_app(HitGenStressTest PRODUCT_NAME "HitGenStressTest")
  target_sources(HitGenStressTest PRIVATE tests/StressTest.cpp ${HITGEN_CORE_SOURCES} ${HITGEN_DSP_SOURCES}
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Ui.cpp Source/SoundParams.cpp Source/Presets.cpp Source/SoundPage.cpp Source/SynthXPanel.cpp Source/SoundPrompt.cpp Source/DescribePanel.cpp Source/ArrangePlan.cpp Source/ModesPanel.cpp Source/LoopPage.cpp Source/LoopForge.cpp Source/Choir.cpp Source/Stage3D.cpp Source/ChoirPage.cpp Source/PresetPage.cpp Source/ProjectPage.cpp Source/SampleLib.cpp Source/FlpWriter.cpp Source/AlsWriter.cpp Source/AutoMix.cpp Source/Arrangement.cpp Source/CoProducer.cpp Source/ProducerPanels.cpp Source/IntroOverlay.cpp Source/Import.cpp Source/RefAnalysis.cpp Source/TrackDna.cpp Source/RefEngine.cpp Source/DnaLibrary.cpp Source/ReferencePage.cpp Source/OrbView.cpp Source/LayerList.cpp Source/Assist.cpp Source/VariationGrid.cpp Source/MidiLearn.cpp Source/DrumPage.cpp Source/Assistant.cpp)
  target_compile_definitions(HitGenStressTest PRIVATE ${HITGEN_DEFS} JucePlugin_Build_Standalone=0 HITGEN_TEST_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1 HITGEN_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  target_link_libraries(HitGenStressTest PRIVATE HitGenData hg_zstd juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
  if(MSVC)
    target_link_options(HitGenStressTest PRIVATE /STACK:33554432)   # testler birçok işlemciyi yığında kurar (Windows varsayılanı 1 MB)
  endif()
  # DSP testi: saturasyon, oversampled LPF, NN yükleme güvenliği
  juce_add_console_app(HitGenDspTest PRODUCT_NAME "HitGenDspTest")
  target_sources(HitGenDspTest PRIVATE tests/DspTest.cpp)
  target_compile_definitions(HitGenDspTest PRIVATE ${HITGEN_DEFS} HITGEN_HAS_RTNEURAL=$<BOOL:${HITGEN_USE_RTNEURAL}>)
  target_link_libraries(HitGenDspTest PRIVATE juce::juce_dsp juce::juce_core PUBLIC juce::juce_recommended_config_flags)
  if(HITGEN_USE_RTNEURAL)
    target_link_libraries(HitGenDspTest PRIVATE RTNeural)
  endif()
endif()

