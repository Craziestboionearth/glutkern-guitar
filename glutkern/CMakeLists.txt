cmake_minimum_required(VERSION 3.24)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
project(Glutkern VERSION 0.3.0 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)

# --- NAM (MIT) ---
set(NAMDIR ${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore)
file(GLOB_RECURSE NAM_SRC ${NAMDIR}/NAM/*.cpp)
add_library(nam STATIC ${NAM_SRC})
target_include_directories(nam SYSTEM PUBLIC ${NAMDIR} ${NAMDIR}/NAM ${NAMDIR}/Dependencies/eigen
  ${NAMDIR}/Dependencies/nlohmann ${NAMDIR}/Dependencies/AudioDSPTools)
target_compile_definitions(nam PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
target_compile_options(nam PRIVATE -O3 -w)
set_target_properties(nam PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

# --- Schlagzeug: Einzelschlaege als FLAC, je Set ein Archiv (CC0, siehe Daten/Schlagzeug/LIZENZ.txt) ---
juce_add_binary_data(GlutkernDrums HEADER_NAME DrumData.h NAMESPACE DrumData SOURCES Daten/Schlagzeug/rock.zip Daten/Schlagzeug/club.zip Daten/Schlagzeug/elektro.zip)
set_target_properties(GlutkernDrums PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

juce_add_plugin(Glutkern
  PRODUCT_NAME "Glutkern" COMPANY_NAME "Glutkern" BUNDLE_ID "local.glutkern.app"
  PLUGIN_MANUFACTURER_CODE Glut PLUGIN_CODE Gltk
  FORMATS Standalone VST3 AU
  VST3_CATEGORIES Fx Distortion AU_MAIN_TYPE kAudioUnitType_MusicEffect
  IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/icon.png
  BLUETOOTH_PERMISSION_ENABLED TRUE
  BLUETOOTH_PERMISSION_TEXT "Glutkern nutzt Bluetooth, um kabellose MIDI-Pedale zu verbinden."
  CAMERA_PERMISSION_ENABLED TRUE
  CAMERA_PERMISSION_TEXT "Glutkern nutzt die Kamera für die Video-Aufnahme und um deinen Mund für die Talkbox zu erkennen. Die Bilder für die Talkbox werden nicht gespeichert."
  PLIST_TO_MERGE "<plist><dict><key>NSCameraUseContinuityCameraDeviceType</key><true/></dict></plist>"
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Glutkern braucht den Audioeingang, um deine Gitarre zu verarbeiten.")
# Nichts nach aussen zeigen: sonst teilt sich das Plugin JUCE-Teile mit einem JUCE-Host oder anderen JUCE-Plugins, und das Laden eines Projekts stuerzt ab
foreach(t Glutkern Glutkern_Standalone Glutkern_VST3 Glutkern_AU)
  set_target_properties(${t} PROPERTIES C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden OBJC_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
endforeach()
set(GK_DEFS JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_REPORT_APP_USAGE=0)
set(GK_SOURCES
  Source/Auftritt.cpp
  Source/AuftrittGeraet.cpp
  Source/AuftrittView.cpp
  Source/Ausgang.cpp
  Source/BewegungView.cpp
  Source/Bias.cpp
  Source/Board.cpp
  Source/BoardView.cpp
  Source/Coach.cpp
  Source/CoachView.cpp
  Source/Drums.cpp
  Source/Finder.cpp
  Source/FinderView.cpp
  Source/Gitarre.cpp
  Source/GitarreView.cpp
  Source/Griffbrett.cpp
  Source/GriffbrettView.cpp
  Source/Handy.cpp
  Source/HandyView.cpp
  Source/LiveView.cpp
  Source/MidiAusgabe.cpp
  Source/Mund.cpp
  Source/MundView.cpp
  Source/Pegel.cpp
  Source/PluginEditor.cpp
  Source/PluginProcessor.cpp
  Source/Raw.cpp
  Source/RawView.cpp
  Source/RueckView.cpp
  Source/Rueckblick.cpp
  Source/Schluesselbund.cpp
  Source/SetView.cpp
  Source/Setlist.cpp
  Source/SicherView.cpp
  Source/Sicherung.cpp
  Source/Song.cpp
  Source/SongView.cpp
  Source/T3kView.cpp
  Source/T3kWeb.cpp
  Source/TonSitzung.cpp
  Source/TonView.cpp
  Source/Tone3000.cpp
  Source/Uebung.cpp
  Source/UebungView.cpp
  Source/Verlauf.cpp
  Source/VerlaufView.cpp
  Source/Video.cpp
  Source/VideoView.cpp
)
target_sources(Glutkern PRIVATE ${GK_SOURCES})
# Kamerateil nur in App und Tests, VST3 und AU enthalten ihn nicht
set_source_files_properties(Source/Kamera.mm Tests/videolesen.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_sources(Glutkern_Standalone PRIVATE Source/Kamera.mm)
set(GK_KAMERA_LIBS "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework Accelerate" "-framework AppKit" "-framework CoreAudio" "-framework Vision")
target_link_libraries(Glutkern_Standalone PRIVATE ${GK_KAMERA_LIBS})
target_compile_definitions(Glutkern PUBLIC ${GK_DEFS})
target_link_libraries(Glutkern PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam>"
  GlutkernDrums juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

juce_add_console_app(GlutkernTests PRODUCT_NAME "GlutkernTests")
target_sources(GlutkernTests PRIVATE ${GK_SOURCES} Tests/main.cpp Tests/fenster.cpp Source/Kamera.mm Tests/videolesen.mm)
target_link_libraries(GlutkernTests PRIVATE ${GK_KAMERA_LIBS})
target_compile_definitions(GlutkernTests PRIVATE ${GK_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Glutkern" GK_TESTS=1)
target_link_libraries(GlutkernTests PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam>"
  GlutkernDrums juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

# Kleiner Host: laedt ein fertiges Plugin wie eine DAW und misst Last und Klang.
juce_add_console_app(HostCheck PRODUCT_NAME "HostCheck")
target_sources(HostCheck PRIVATE Tests/host.cpp)
target_compile_definitions(HostCheck PRIVATE ${GK_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1)
target_link_libraries(HostCheck PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
