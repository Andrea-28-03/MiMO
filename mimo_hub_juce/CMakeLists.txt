cmake_minimum_required(VERSION 3.22)

project(MiMOHub VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MIMO_ENABLE_ONNX "Abilita ONNX Runtime per trascrizione neurale VocalSketch" OFF)

# Scaricamento automatico JUCE 7.0.12 (Tag stabile e leggero)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "Skip FetchContent git updates when already populated")
include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(juce)

# Libreria DSP Modulare Headless DaisySP (Electro-Smith / Mutable Instruments)
add_subdirectory(libs/DaisySP)

# Motore Scripting Sandboxed Lua 5.4.7 (Licenza MIT)
file(GLOB LUA54_SOURCES CONFIGURE_DEPENDS "libs/lua/*.c")
add_library(lua54 STATIC ${LUA54_SOURCES})
target_include_directories(lua54 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/libs/lua")
target_compile_definitions(lua54 PRIVATE _CRT_SECURE_NO_WARNINGS)
set_target_properties(lua54 PROPERTIES LINKER_LANGUAGE C)

# Definizione Applicazione Grafica Standalone
juce_add_gui_app(MiMOHub
    PRODUCT_NAME "MiMO Hub"
    VERSION 1.0.0
    BUNDLE_ID org.mimo.hub
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/mimo_logo.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/mimo_logo.png"
)

juce_add_binary_data(MiMOBinaryData
    SOURCES
        Resources/mimo_device.png
        Resources/mimo_logo.png
)

target_sources(MiMOHub PRIVATE
    Source/Main.cpp
    Source/Audio/AudioDSP.h
    Source/Audio/MicCaptureBus.h
    Source/Audio/GlobalTransport.h
    Source/Audio/GlobalTransport.cpp
    Source/Audio/AudioEngine.h
    Source/Audio/AudioEngine.cpp
    Source/Audio/AudioEngineBridges.cpp
    Source/Audio/AudioEngineTriggers.cpp
    Source/Audio/AudioEngineCallback.cpp
    Source/Audio/AudioEngineOffline.cpp
    Source/Audio/SampleBufferCache.h
    Source/Audio/SampleBufferCache.cpp
    Source/Audio/NodeProcessorFactory.h
    Source/Audio/NodeProcessorFactory.cpp
    Source/Audio/DSPUtils.h
    Source/Audio/NodeAudioProcessor.h
    Source/Audio/Modules/Instruments/AnalogDrumVoice.h
    Source/Audio/Modules/Instruments/DaisyDrumVoice.h
    Source/Audio/Modules/Instruments/MvaveFm1Bridge.h
    Source/Audio/Modules/Instruments/MelodicSynthVoice.h
    Source/Audio/Modules/Instruments/Theremin3DVoice.h
    Source/Audio/Modules/Instruments/WindscapeVoice.h
    Source/Audio/Modules/Instruments/AeolianHarpVoice.h
    Source/Audio/Modules/Instruments/EoloHybridVoice.h
    Source/Audio/Modules/Instruments/KarplusPluckVoice.h
    Source/Audio/Modules/Instruments/SingleSamplerVoice.h
    Source/Audio/Modules/Instruments/SingleSamplerVoice.cpp
    Source/Audio/Modules/Instruments/SamplerSuiteVoices.h
    Source/Audio/Modules/Instruments/SamplerSuiteVoices.cpp
    Source/Audio/Modules/Effects/ParallelLibraryModules.h
    Source/Audio/Modules/Effects/ParallelLibraryModules.cpp
    Source/Audio/Modules/Plugins/CmajorJitRuntime.h
    Source/Audio/Modules/Plugins/CmajorJitRuntime.cpp
    Source/Visual/VisualLightEngine.h
    Source/Visual/VisualLightEngine.cpp
    Source/Visual/VisualCameraInput.h
    Source/Visual/VisualCameraInput.cpp
    Source/Visual/VisualEffectProcessor.h
    Source/Visual/VisualEffectProcessor.cpp
    Source/Visual/IsfShaderParser.h
    Source/Visual/IsfShaderParser.cpp
    Source/Visual/StageOutputs.h
    Source/Visual/StageOutputs.cpp
    Source/Audio/Modules/Instruments/CT200SoundBank.h
    Source/Audio/Modules/Instruments/CT200ToneProfiles.h
    Source/Audio/Modules/Instruments/CT200PolyVoice.h
    Source/Audio/Modules/Instruments/CT200PolyVoice.cpp
    Source/Audio/Modules/Instruments/CT200DrumKit.h
    Source/Audio/Modules/Instruments/MiMOSoundBank.h
    Source/Audio/Modules/Instruments/MiMOSoundBank.cpp
    Source/Audio/Modules/Instruments/SoundFontInstrumentProcessor.h
    Source/Audio/Modules/Instruments/SoundFontInstrumentProcessor.cpp
    Source/Audio/Modules/Plugins/PluginHostManager.h
    Source/Audio/Modules/Plugins/PluginHostManager.cpp
    Source/Audio/Modules/Plugins/Vst3BridgeProcessor.h
    Source/Audio/Modules/Plugins/Vst3BridgeProcessor.cpp
    Source/Audio/Modules/Scripting/LuaScriptNode.h
    Source/Audio/Modules/Scripting/LuaScriptNode.cpp
    Source/Audio/Modules/Effects/SVFFilter.h
    Source/Audio/Modules/Effects/SoftSaturator.h
    Source/Audio/Modules/Effects/StereoTapeDelay.h
    Source/Audio/Modules/Effects/LushReverb.h
    Source/Audio/Modules/Effects/BBDChorus.h
    Source/Audio/Modules/Effects/MoogLadderFilter.h
    Source/Audio/Modules/Effects/BitcrushNode.h
    Source/Audio/Modules/Effects/AutotunePitchNode.h
    Source/Audio/Modules/Effects/BufferShufflerNode.h
    Source/Audio/Modules/Effects/MS20AcidFilter.h
    Source/Audio/Modules/Effects/FormantVowelFilter.h
    Source/Audio/Modules/Effects/ModalCombResonator.h
    Source/Audio/Modules/Effects/SoapPhaserFilter.h
    Source/Audio/Modules/Effects/CapacitorTiltFilter.h
    Source/Audio/Modules/Effects/CompressorSidechainNode.h
    Source/Audio/Modules/Effects/ParametricEqNode.h
    Source/Audio/Modules/Utilities/ScaleLock.h
    Source/Audio/Modules/Utilities/EnvelopeFollower.h
    Source/Audio/Modules/Utilities/TapeLooperProcessor.h
    Source/Audio/Modules/Utilities/MultiWaveLFO.h
    Source/Audio/Modules/Utilities/GridsDrummerNode.h
    Source/Audio/Modules/Utilities/MarblesMelodyNode.h
    Source/Audio/Modules/Utilities/StochasSequencerNode.h
    Source/Audio/Modules/Utilities/ParsimoniousChordNode.h
    Source/Audio/Modules/Utilities/VocalSketchBuddyNode.h
    Source/Audio/Modules/Utilities/VocalSketchBuddyNode.cpp
    Source/Audio/Modules/Utilities/VocalBuddyMatcher.h
    Source/Audio/Modules/Utilities/VocalOnnxTranscriber.h
    Source/Audio/Modules/Utilities/VocalOnnxTranscriber.cpp
    Source/Audio/Modules/Utilities/SequencerUnits.h
    Source/Audio/Modules/Utilities/AdvancedSequencerUnits.h
    Source/Audio/Modules/Utilities/BuddyBpmNode.h
    Source/Audio/Modules/Utilities/BuddyStepsNode.h
    Source/Audio/Modules/Utilities/MusicTheoryEngine.h
    Source/Audio/Modules/Utilities/MusicStyleGrammar.h
    Source/Audio/Modules/Utilities/MusicStylePresets.h
    Source/Audio/Modules/Utilities/BuddyStyleDirectorNode.h
    Source/Audio/Modules/Utilities/BuddyBandBase.h
    Source/Audio/Modules/Utilities/BuddyBandCasiotoneMap.h
    Source/Audio/Modules/Utilities/BuddyDrummerNode.h
    Source/Audio/Modules/Utilities/BuddyBassistNode.h
    Source/Audio/Modules/Utilities/BuddyPianoNode.h
    Source/Audio/Modules/Utilities/BuddyGuitaristNode.h
    Source/Audio/Modules/Utilities/BuddyMelodistNode.h
    Source/Audio/Modules/Utilities/HarmonicDirectorNode.h
    Source/Audio/Modules/Utilities/MasterClockDirectorNode.h
    Source/Audio/Modules/Utilities/SongMixerNode.h
    Source/GUI/MiMOLookAndFeel.h
    Source/GUI/MiMOLookAndFeel.cpp
    Source/GUI/ThemeManager.h
    Source/GUI/ThemeManager.cpp
    Source/GUI/ThemeAssetPack.h
    Source/GUI/ThemeAssetPack.cpp
    Source/GUI/CanvasGraph.h
    Source/GUI/CanvasGraph.cpp
    Source/GUI/CanvasRenderer.h
    Source/GUI/CanvasRenderer.cpp
    Source/GUI/CanvasNodeRenderer.cpp
    Source/GUI/RhythmSeqModuleUi.h
    Source/GUI/RhythmSeqModuleUi.cpp
    Source/GUI/BuddyBandUi.h
    Source/GUI/BuddyBandUi.cpp
    Source/GUI/WindModuleUi.h
    Source/GUI/WindModuleUi.cpp
    Source/GUI/RhythmSeqMelodicUi.cpp
    Source/GUI/PianoRollDrawer.cpp
    Source/GUI/AudioTrackModuleUi.cpp
    Source/GUI/RhythmSeqGenerativeUi.cpp
    Source/GUI/BuddyMathUi.cpp
    Source/GUI/VocalSketchModuleUi.h
    Source/GUI/VocalSketchModuleUi.cpp
    Source/GUI/CanvasHardwareRenderer.cpp
    Source/GUI/CanvasInstrumentRenderer.cpp
    Source/GUI/AutoModuleRenderer.h
    Source/GUI/AutoModuleRenderer.cpp
    Source/GUI/CanvasNodeRenderer_Advanced.h
    Source/GUI/CanvasNodeRenderer_Advanced.cpp
    Source/GUI/CanvasStage14Modules.h
    Source/GUI/CanvasStage14Modules.cpp
    Source/GUI/CanvasInteraction.h
    Source/GUI/CanvasInteraction.cpp
    Source/GUI/CanvasInteraction_DragDrop.cpp
    Source/GUI/CanvasAnimation.h
    Source/GUI/CanvasAnimation.cpp
    Source/GUI/CanvasGraphEditor.h
    Source/GUI/CanvasGraphEditor.cpp
    Source/GUI/SidebarComponent.h
    Source/GUI/SidebarComponent.cpp
    Source/GUI/BottomDock.h
    Source/GUI/BottomDock.cpp
    Source/GUI/TransportBarComponent.h
    Source/GUI/TransportBarComponent.cpp
    Source/GUI/LiveAlbumView.h
    Source/GUI/LiveAlbumView.cpp
    Source/GUI/TimelineView.h
    Source/GUI/TimelineView.cpp
    Source/GUI/TimelineToolbar.h
    Source/GUI/TimelineToolbar.cpp
    Source/GUI/TimelineInspectorDock.h
    Source/GUI/TimelineInspectorDock.cpp
    Source/GUI/TimelineMixerDrawer.h
    Source/GUI/TimelineMixerDrawer.cpp
    Source/GUI/TimelineGestureEditor.h
    Source/GUI/TimelineGestureEditor.cpp
    Source/GUI/TimelinePickerDock.h
    Source/GUI/TimelinePickerDock.cpp
    Source/GUI/TimelineTrackRenderer.cpp
    Source/GUI/TimelineContextMenu.cpp
    Source/GUI/TimelineInteraction.cpp
    Source/GUI/TimelineInteractionDrag.cpp
    Source/GUI/TimelineDetailEditor.cpp
    Source/GUI/TimelinePianoRoll.h
    Source/GUI/TimelinePianoRoll.cpp
    Source/GUI/TimelinePianoRollInteraction.cpp
    Source/GUI/TimelinePianoRollTransforms.cpp
    Source/GUI/StudioGhostOverlay.h
    Source/GUI/StudioGhostOverlay.cpp
    Source/Data/CommunityMarketplace.h
    Source/Data/CommunityMarketplace.cpp
    Source/Data/MimoPackManager.h
    Source/Data/MimoPackManager.cpp
    Source/Data/OpenConnectors.h
    Source/Data/OpenConnectors.cpp
    Source/Data/LibraryManager.h
    Source/Data/LibraryManager.cpp
    Source/Data/ScopeLock.h
    Source/Data/ScopeLock.cpp
    Source/Data/MimoModSchema.h
    Source/Data/MimoModSchema.cpp
    Source/Data/SongProjectManager.h
    Source/Data/SongProjectManager.cpp
    Source/Data/SongExporter.h
    Source/Data/BadgeProgressStore.h
    Source/Data/BadgeProgressStore.cpp
    Source/Data/SongExporter.cpp
    Source/Data/TimelineModel.h
    Source/Data/TimelineModel.cpp
    Source/Data/TimelineModelSerialization.cpp
    Source/Audio/TimelineRecorder.h
    Source/Audio/TimelineRecorder.cpp
    Source/Audio/TimelinePlaybackEngine.h
    Source/Audio/TimelinePlaybackEngine.cpp
    Source/GUI/TrackCardGroupUi.h
    Source/GUI/TrackCardGroupUi.cpp
    Source/GUI/ProjectBarHud.h
    Source/GUI/ProjectBarHud.cpp
    Source/GUI/AudioStudioModal.h
    Source/GUI/AudioStudioModal.cpp
    Source/GUI/QwertyKeyboardController.h
    Source/GUI/QwertyKeyboardController.cpp
    Source/GUI/CommunityView.h
    Source/GUI/CommunityView.cpp
    Source/GUI/DesignWorkbenchView.h
    Source/GUI/DesignWorkbenchView.cpp
    Source/GUI/DesignWorkbenchLogic.h
    Source/GUI/DesignWorkbenchLogic.cpp
    Source/GUI/DesignWorkbenchInspector.h
    Source/GUI/DesignWorkbenchInspector.cpp
    Source/GUI/DesignWorkbenchSidebar.h
    Source/GUI/DesignWorkbenchSidebar.cpp
    Source/GUI/DesignWorkbenchLayoutEngine.h
    Source/GUI/DesignWorkbenchLayoutEngine.cpp
    Source/GUI/DesignWorkbenchToolbar.h
    Source/GUI/DesignWorkbenchToolbar.cpp
    Source/GUI/DesignWorkbenchHandEditor.h
    Source/GUI/DesignWorkbenchHandEditor.cpp
    Source/GUI/ScopeLockWidget.h
    Source/GUI/ScopeLockWidget.cpp
    Source/GUI/SamplerModuleUi.h
    Source/GUI/SamplerModuleUi.cpp
    Source/GUI/SamplerRackUi.h
    Source/GUI/SamplerRackUi.cpp
    Source/GUI/LibraryDeckUi.h
    Source/GUI/LibraryDeckUi.cpp
    Source/GUI/MixingEffectsUi.h
    Source/GUI/MixingEffectsUi.cpp
    Source/GUI/VisualModuleUi.h
    Source/GUI/VisualModuleUi.cpp
    Source/GUI/PresetCatalog.h
    Source/GUI/PresetCatalog.cpp
    Source/GUI/CanvasUndoManager.h
    Source/GUI/CanvasUndoManager.cpp
    Source/GUI/CanvasContextMenu.h
    Source/GUI/CanvasContextMenu.cpp
    Source/GUI/CanvasLayoutSolver.h
    Source/GUI/CanvasLayoutSolver.cpp
    Source/GUI/MimeHandCompanion.h
    Source/GUI/MimeHandCompanion.cpp
    Source/GUI/MiMOMascotChat.h
    Source/GUI/MiMOMascotChat.cpp
    Source/GUI/ManifestoCrayonRenderer.h
    Source/GUI/ManifestoCrayonRenderer.cpp
    Source/GUI/ManifestoPosterView.h
    Source/GUI/ManifestoPosterView.cpp
    Source/GUI/OnboardingModel.h
    Source/GUI/OnboardingController.h
    Source/GUI/OnboardingController.cpp
    Source/GUI/OnboardingRecovery.cpp
    Source/GUI/OnboardingOverlay.h
    Source/GUI/OnboardingOverlay.cpp
    Source/GUI/BadgeShowcaseOverlay.h
    Source/GUI/BadgeShowcaseOverlay.cpp
    Source/GUI/ShortcutsModal.h
    Source/GUI/ShortcutsModal.cpp
    Source/GUI/ColorLegendModal.h
    Source/GUI/ColorLegendModal.cpp
    Source/GUI/LibrarySettingsModal.h
    Source/GUI/LibrarySettingsModal.cpp
    Source/GUI/MiMOEyeDrawer.h
    Source/GUI/MiMOEyeDrawer.cpp
    Source/GUI/PluginEditorWindow.h
    Source/GUI/PluginEditorWindow.cpp
    Source/GUI/PluginBridgeUi.h
    Source/GUI/PluginBridgeUi.cpp
    Source/GUI/ScriptNodeUi.h
    Source/GUI/ScriptNodeUi.cpp
    Source/GUI/MainComponent.h
    Source/GUI/MainComponent.cpp
    Source/Devices/HardwareWorkers.h
    Source/Devices/HardwareWorkers.cpp
    Source/Devices/MimoMfCameraCapture.h
    Source/Devices/MimoMfCameraCapture.cpp
    Source/Devices/MidiDeviceRouter.h
    Source/Devices/MidiDeviceRouter.cpp
    Source/Devices/HardwareConsoleTypes.h
    Source/Devices/IConsoleTransport.h
    Source/Devices/Esp32SerialTransport.h
    Source/Devices/Esp32SerialTransport.cpp
    Source/Devices/RockPiMacroBridge.h
    Source/Devices/RockPiMacroBridge.cpp
    Source/Devices/HardwareManager.h
    Source/Devices/HardwareManager.cpp
    Source/Vision/MimoNativeOnnxVisionEngine.h
    Source/Vision/MimoNativeOnnxVisionEngine.cpp
    Source/Networking/MiMOEyeServer.h
    Source/Networking/MiMOEyeServer.cpp
)

target_include_directories(MiMOHub PRIVATE
    Source
    libs/DaisySP/Source
    libs/TinySoundFont
)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/onnxruntime/include/onnxruntime_c_api.h")
    target_include_directories(MiMOHub PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/libs/onnxruntime/include")
    target_compile_definitions(MiMOHub PRIVATE MIMO_HAS_NATIVE_ONNX_C_API=1)
    message(STATUS "MiMO Native C++ ONNX Runtime DirectML C-API abilitata.")
endif()

# I sorgenti contengono simboli Unicode (✓, ✕, ●, ...): compila come UTF-8 su MSVC e abilita compilazione multi-processo (/MP)
target_compile_options(MiMOHub PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /MP>)

# Precompiled Headers (STL core; gli header JUCE non possono essere nel PCH globale perche' i .cpp dei moduli JUCE li includono internamente)
target_precompile_headers(MiMOHub PRIVATE
    <vector>
    <memory>
    <atomic>
    <array>
    <algorithm>
    <cmath>
    <string>
)

target_compile_definitions(MiMOHub PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_CAMERA=1
    JUCE_SILENCE_GLOBAL_VARS_WARNING=1
)

target_link_libraries(MiMOHub PRIVATE
    MiMOBinaryData
    DaisySP
    lua54
    juce::juce_core
    juce::juce_events
    juce::juce_graphics
    juce::juce_data_structures
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_osc
    juce::juce_video
    juce::juce_opengl
)

if (WIN32)
    target_link_libraries(MiMOHub PRIVATE mfplat mfreadwrite mfuuid mf strmiids)
endif()
