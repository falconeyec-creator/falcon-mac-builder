cmake_minimum_required(VERSION 3.22)

# Configurable Plugin Metadata (can be overridden by Panchathurya 3 Studio Exporter)
set(PLUGIN_NAME "PANCHATHURYA v3" CACHE STRING "Plugin display name")
set(PLUGIN_TARGET_NAME "PANCHATHURYAv3" CACHE STRING "CMake binary target name")
set(PLUGIN_COMPANY "Falcon Eye Corporation" CACHE STRING "Plugin manufacturer")
set(PLUGIN_CODE "Pn3v" CACHE STRING "4-char Plugin ID")
set(PLUGIN_MANUFACTURER_CODE "PncA" CACHE STRING "4-char Manufacturer ID")
set(PLUGIN_VERSION "3.0.0" CACHE STRING "Plugin version")
set(AAX_SDK_PATH "" CACHE PATH "Optional path to Avid AAX SDK")
set(CUSTOM_STAGE_BG "${CMAKE_CURRENT_SOURCE_DIR}/Pack/stage_bg.png" CACHE FILEPATH "Stage background image")
set(FALCON_PRODUCT_ID "panchathurya3" CACHE STRING "Falcon Access Product ID")
set(FALCON_LICENSE_URL "https://script.google.com/macros/s/AKfycbxQXBj8iwMEoewXqusCYd9A5aXeILVw8bwIX_tZQg1SvxszZaiwD6ZjSFFCYFk_5nBEEg/exec" CACHE STRING "Falcon Access License API URL")
set(FALCON_LICENSE_DISABLED 0 CACHE STRING "1 = Unlocked Direct/Test, 0 = Enforce Falcon Access")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/webview2")
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/webview2" CACHE PATH "Local WebView2 NuGet package directory")
endif()

if(WIN32 AND NOT AAX_SDK_PATH AND EXISTS "E:/SDKs/aax-sdk-2-10-0")
    set(AAX_SDK_PATH "E:/SDKs/aax-sdk-2-10-0" CACHE PATH "Auto-detected Avid AAX SDK" FORCE)
elseif(NOT AAX_SDK_PATH AND DEFINED JUCE_GLOBAL_AAX_SDK_PATH AND EXISTS "${JUCE_GLOBAL_AAX_SDK_PATH}")
    set(AAX_SDK_PATH "${JUCE_GLOBAL_AAX_SDK_PATH}" CACHE PATH "Inherited global AAX SDK" FORCE)
endif()

project(Panchathurya3 VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Support macOS Universal Binary (Apple Silicon + Intel) when building AU/VST3 on macOS
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal macOS binaries")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    add_subdirectory(JUCE)
endif()

# Determine plugin formats based on platform and SDK availability
set(PANCHATHURYA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PANCHATHURYA_FORMATS AU)
endif()
if(TARGET juce_aax_sdk)
    list(APPEND PANCHATHURYA_FORMATS AAX)
    message(STATUS "Avid AAX SDK already configured via JUCE_GLOBAL_AAX_SDK_PATH - enabling AAX format")
elseif(AAX_SDK_PATH AND EXISTS "${AAX_SDK_PATH}")
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND PANCHATHURYA_FORMATS AAX)
    message(STATUS "Avid AAX SDK found at ${AAX_SDK_PATH} - enabling AAX format")
endif()

set(PANCHA_ICON_PNG "${CMAKE_CURRENT_SOURCE_DIR}/../assets/panchathurya_icon.png")
if(NOT EXISTS "${PANCHA_ICON_PNG}")
    set(PANCHA_ICON_PNG "${CMAKE_CURRENT_SOURCE_DIR}/panchathurya_icon.png")
endif()
set(PANCHA_ICON_ARGS "")
if(EXISTS "${PANCHA_ICON_PNG}")
    set(PANCHA_ICON_ARGS ICON_BIG "${PANCHA_ICON_PNG}" ICON_SMALL "${PANCHA_ICON_PNG}")
endif()

juce_add_plugin(${PLUGIN_TARGET_NAME}
    COMPANY_NAME "${PLUGIN_COMPANY}"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    PLUGIN_MANUFACTURER_CODE ${PLUGIN_MANUFACTURER_CODE}
    PLUGIN_CODE ${PLUGIN_CODE}
    BUNDLE_ID "com.panchathurya.${PLUGIN_TARGET_NAME}"
    FORMATS ${PANCHATHURYA_FORMATS}
    PRODUCT_NAME "${PLUGIN_NAME}"
    ${PANCHA_ICON_ARGS}
    VST3_CATEGORIES "Instrument|Sampler|Ethnic"
    AU_MAIN_TYPE "kAudioUnitType_MusicDevice"
    AU_SANDBOX_SAFE TRUE
    AAX_CATEGORY "AAX_ePlugInCategory_SWGenerators"
)

juce_generate_juce_header(${PLUGIN_TARGET_NAME})

# Embed stage background artwork & exact Studio UI assets as BinaryData
set(UI_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../studio/renderer")
if(NOT EXISTS "${UI_ASSETS_DIR}/index.html")
    set(UI_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ui")
endif()

set(PANCHA_BINARY_SOURCES
    "${UI_ASSETS_DIR}/index.html"
    "${UI_ASSETS_DIR}/styles.css"
    "${UI_ASSETS_DIR}/icons.js"
    "${UI_ASSETS_DIR}/audioEngine.js"
    "${UI_ASSETS_DIR}/app.js"
)
if(EXISTS "${CUSTOM_STAGE_BG}")
    list(APPEND PANCHA_BINARY_SOURCES "${CUSTOM_STAGE_BG}")
    target_compile_definitions(${PLUGIN_TARGET_NAME} PUBLIC HAS_EMBEDDED_STAGE_BG=1)
else()
    target_compile_definitions(${PLUGIN_TARGET_NAME} PUBLIC HAS_EMBEDDED_STAGE_BG=0)
endif()
juce_add_binary_data(PanchathuryaAssets SOURCES ${PANCHA_BINARY_SOURCES})

target_sources(${PLUGIN_TARGET_NAME}
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginProcessor.h
        src/PluginEditor.cpp
        src/PluginEditor.h
        src/PackManager.cpp
        src/PackManager.h
        src/SampleEngine.cpp
        src/SampleEngine.h
        src/MasterDSP.cpp
        src/MasterDSP.h
        src/SonicAtlasLookAndFeel.cpp
        src/SonicAtlasLookAndFeel.h
        src/HexPadMatrix.cpp
        src/HexPadMatrix.h
        src/EditPanel.cpp
        src/EditPanel.h
        src/FalconLicense.h
)

target_compile_definitions(${PLUGIN_TARGET_NAME}
    PUBLIC
        JUCE_WEB_BROWSER=1
        $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        PANCHATHURYA_PLUGIN_TITLE="${PLUGIN_NAME}"
        PANCHATHURYA_VERSION_STR="${PLUGIN_VERSION}"
        FALCON_PRODUCT_ID="${FALCON_PRODUCT_ID}"
        FALCON_LICENSE_URL="${FALCON_LICENSE_URL}"
        FALCON_LICENSE_DISABLED=${FALCON_LICENSE_DISABLED}
)

target_link_libraries(${PLUGIN_TARGET_NAME}
    PRIVATE
        PanchathuryaAssets
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# On macOS cloud builds (where Pack/ is staged next to CMakeLists.txt), bundle WAVs & pack.json into every format
if(APPLE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Pack/pack.json")
    foreach(FMT_SUFFIX IN ITEMS VST3 AU AAX Standalone)
        if(TARGET ${PLUGIN_TARGET_NAME}_${FMT_SUFFIX})
            add_custom_command(TARGET ${PLUGIN_TARGET_NAME}_${FMT_SUFFIX} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:${PLUGIN_TARGET_NAME}_${FMT_SUFFIX}>/Contents/Resources/Pack"
                COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Pack" "$<TARGET_BUNDLE_DIR:${PLUGIN_TARGET_NAME}_${FMT_SUFFIX}>/Contents/Resources/Pack"
                COMMENT "Bundling Panchathurya Pack into ${PLUGIN_TARGET_NAME}_${FMT_SUFFIX}"
            )
        endif()
    endforeach()
endif()

# Automated DSP Verification Harness
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/dsp_verify.cpp")
juce_add_console_app(PanchathuryaDSPTest PRODUCT_NAME "PanchathuryaDSPTest")
juce_generate_juce_header(PanchathuryaDSPTest)
target_sources(PanchathuryaDSPTest PRIVATE
    tests/dsp_verify.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/PackManager.cpp
    src/SampleEngine.cpp
    src/MasterDSP.cpp
    src/SonicAtlasLookAndFeel.cpp
    src/HexPadMatrix.cpp
    src/EditPanel.cpp
)
target_compile_definitions(PanchathuryaDSPTest PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    HAS_EMBEDDED_STAGE_BG=0
    FALCON_PRODUCT_ID="panchathurya3"
    FALCON_LICENSE_URL=""
    FALCON_LICENSE_DISABLED=1
)
target_link_libraries(PanchathuryaDSPTest PRIVATE
    juce::juce_audio_utils
    juce::juce_cryptography
    juce::juce_dsp
    juce::juce_gui_extra
)
endif()
