cmake_minimum_required(VERSION 3.22)

project(TongaSP16 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# En Windows enlazamos el runtime de C++ de forma estática: el VST3 no necesita
# que el usuario tenga instalado el "Visual C++ Redistributable".
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# JUCE
#   - Por defecto se descarga desde GitHub con FetchContent (versión fija).
#   - Si ya tenés JUCE en tu disco:  -DTONGA_JUCE_DIR=C:/ruta/a/JUCE
# ---------------------------------------------------------------------------
set(TONGA_JUCE_TAG "8.0.12" CACHE STRING "Tag de JUCE a descargar")
set(TONGA_JUCE_DIR "" CACHE PATH "Carpeta local de JUCE (opcional)")

if(TONGA_JUCE_DIR)
    add_subdirectory("${TONGA_JUCE_DIR}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${TONGA_JUCE_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(TongaSP16
    PRODUCT_NAME                "TONGA SP-16"
    COMPANY_NAME                "TONGA"
    BUNDLE_ID                   "com.tonga.sp16"
    PLUGIN_MANUFACTURER_CODE    Tong
    PLUGIN_CODE                 Tsp1
    FORMATS                     VST3
    VST3_CATEGORIES             Instrument Sampler
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

# Imágenes incrustadas (carpeta Assets/). Se generan con Tools/process_assets.py.
file(GLOB TONGA_ASSET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.png" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.jpg")
juce_add_binary_data(TongaAssets SOURCES ${TONGA_ASSET_FILES})
set_target_properties(TongaAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(TongaSP16 PRIVATE
    Source/Common.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/Engine/SampleData.h
    Source/Engine/SampleData.cpp
    Source/Engine/SampleVoice.h
    Source/Engine/SampleVoice.cpp
    Source/Engine/SamplerEngine.h
    Source/Engine/SamplerEngine.cpp
    Source/DSP/FilterProcessor.h
    Source/DSP/FilterProcessor.cpp
    Source/DSP/TransientShaper.h
    Source/DSP/TransientShaper.cpp
    Source/DSP/Crusher.h
    Source/DSP/Crusher.cpp
    Source/DSP/PadFx.h
    Source/DSP/PadFx.cpp
    Source/DSP/SpCharacter.h
    Source/DSP/SpCharacter.cpp
    Source/Pads/PadComponent.h
    Source/Pads/PadComponent.cpp
    Source/UI/TongaLookAndFeel.h
    Source/UI/TongaLookAndFeel.cpp
    Source/UI/KnobComponent.h
    Source/UI/KnobComponent.cpp
    Source/UI/WaveformComponent.h
    Source/UI/WaveformComponent.cpp
    Source/UI/MeterComponent.h
    Source/UI/MeterComponent.cpp
    Source/UI/Assets.h
    Source/UI/Assets.cpp
)

target_include_directories(TongaSP16 PRIVATE Source)

target_compile_definitions(TongaSP16 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(TongaSP16
    PRIVATE
        TongaAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Test opcional del motor de audio (sin DAW):  -DTONGA_BUILD_TESTS=ON
# ---------------------------------------------------------------------------
option(TONGA_BUILD_TESTS "Compilar el test de consola del motor" OFF)

if(TONGA_BUILD_TESTS)
    juce_add_console_app(TongaEngineTest PRODUCT_NAME "TongaEngineTest")

    target_sources(TongaEngineTest PRIVATE
        Tests/EngineTest.cpp
        Source/Engine/SampleData.cpp
        Source/Engine/SampleVoice.cpp
        Source/Engine/SamplerEngine.cpp
        Source/DSP/FilterProcessor.cpp
        Source/DSP/TransientShaper.cpp
        Source/DSP/Crusher.cpp
        Source/DSP/PadFx.cpp
        Source/DSP/SpCharacter.cpp
    )

    target_include_directories(TongaEngineTest PRIVATE Source)

    target_compile_definitions(TongaEngineTest PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
    )

    target_link_libraries(TongaEngineTest
        PRIVATE juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
    )

    # Captura PNG del editor (para revisar el diseño sin abrir un DAW)
    juce_add_console_app(TongaEditorSnapshot PRODUCT_NAME "TongaEditorSnapshot")

    target_sources(TongaEditorSnapshot PRIVATE
        Tests/EditorSnapshot.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Engine/SampleData.cpp
        Source/Engine/SampleVoice.cpp
        Source/Engine/SamplerEngine.cpp
        Source/DSP/FilterProcessor.cpp
        Source/DSP/TransientShaper.cpp
        Source/DSP/Crusher.cpp
        Source/DSP/PadFx.cpp
        Source/DSP/SpCharacter.cpp
        Source/Pads/PadComponent.cpp
        Source/UI/TongaLookAndFeel.cpp
        Source/UI/KnobComponent.cpp
        Source/UI/WaveformComponent.cpp
        Source/UI/MeterComponent.cpp
        Source/UI/Assets.cpp
    )

    target_include_directories(TongaEditorSnapshot PRIVATE Source)

    target_compile_definitions(TongaEditorSnapshot PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
    )

    target_link_libraries(TongaEditorSnapshot
        PRIVATE TongaAssets juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags
    )

    # El procesador define createPluginFilter() para el wrapper VST3; en este ejecutable no hace falta.
endif()
