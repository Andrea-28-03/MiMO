#pragma once

// ============================================================================
// MiMO Audio DSP - Umbrella Header
// Include modulare di tutti i processori DSP ed effetti dell'ecosistema MiMO
// ============================================================================

#include "DSPUtils.h"
#include "NodeAudioProcessor.h"

// Moduli Strumenti (Instruments - Moduli A)
#include "Modules/Instruments/AnalogDrumVoice.h"
#include "Modules/Instruments/DaisyDrumVoice.h"
#include "Modules/Instruments/MvaveFm1Bridge.h"
#include "Modules/Instruments/MelodicSynthVoice.h"
#include "Modules/Instruments/Theremin3DVoice.h"
#include "Modules/Instruments/KarplusPluckVoice.h"
#include "Modules/Instruments/CT200SoundBank.h"
#include "Modules/Instruments/MiMOSoundBank.h"
#include "Modules/Instruments/SoundFontInstrumentProcessor.h"
#include "Modules/Plugins/PluginHostManager.h"
#include "Modules/Plugins/Vst3BridgeProcessor.h"
#include "Modules/Scripting/LuaScriptNode.h"

// Moduli Effetti (Effects - Moduli A & VST/Bespoke)
#include "Modules/Effects/SVFFilter.h"
#include "Modules/Effects/SoftSaturator.h"
#include "Modules/Effects/StereoTapeDelay.h"
#include "Modules/Effects/LushReverb.h"
#include "Modules/Effects/BBDChorus.h"
#include "Modules/Effects/MoogLadderFilter.h"
#include "Modules/Effects/BitcrushNode.h"
#include "Modules/Effects/AutotunePitchNode.h"
#include "Modules/Effects/BufferShufflerNode.h"
#include "Modules/Effects/MS20AcidFilter.h"
#include "Modules/Effects/FormantVowelFilter.h"
#include "Modules/Effects/ModalCombResonator.h"
#include "Modules/Effects/SoapPhaserFilter.h"
#include "Modules/Effects/CapacitorTiltFilter.h"
#include "Modules/Effects/CompressorSidechainNode.h"
#include "Modules/Effects/ParametricEqNode.h"

// Moduli Modulatori & Utility (Buddy Suite, Generativi & CV)
#include "Modules/Utilities/ScaleLock.h"
#include "Modules/Utilities/EnvelopeFollower.h"
#include "Modules/Utilities/TapeLooperProcessor.h"
#include "Modules/Utilities/MultiWaveLFO.h"
#include "Modules/Utilities/RhythmUtilityNodes.h"
#include "Modules/Utilities/SequencerUnits.h"
#include "Modules/Utilities/AdvancedSequencerUnits.h"
#include "Modules/Utilities/GridsDrummerNode.h"
#include "Modules/Utilities/MarblesMelodyNode.h"
#include "Modules/Utilities/StochasSequencerNode.h"
#include "Modules/Utilities/ParsimoniousChordNode.h"
#include "Modules/Utilities/VocalSketchBuddyNode.h"
#include "Modules/Utilities/BuddyBpmNode.h"
#include "Modules/Utilities/BuddyStepsNode.h"
#include "Modules/Utilities/BuddyChordNode.h"
#include "Modules/Utilities/BuddyMathNode.h"
#include "Modules/Utilities/MusicStylePresets.h"
#include "Modules/Utilities/BuddyStyleDirectorNode.h"
#include "Modules/Utilities/HarmonicDirectorNode.h"
#include "Modules/Utilities/MasterClockDirectorNode.h"
#include "Modules/Utilities/SongMixerNode.h"
