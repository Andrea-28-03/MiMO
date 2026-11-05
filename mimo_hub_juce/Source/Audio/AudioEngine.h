#pragma once

#include "AudioDSP.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>
#include <algorithm>

namespace mimo::audio
{

// ============================================================================
// Struttura di Routing per Nodi e Cavi
// ============================================================================
struct NodeAudioRoute
{
    juce::String sourceNodeId;
    juce::String sourcePinId;
    juce::String targetNodeId;
    juce::String targetPinId;
    bool isModulation = false;
};

// ============================================================================
// Descrittore di un Nodo nel Grafo Audio (disaccoppiato dalla GUI)
// ============================================================================
struct NodeGraphDescriptor
{
    juce::String id;
    juce::String label;
    juce::String category;
    juce::String engine;
    bool isEffect = false;
    bool isInstrument = false;
    bool isHardware = false;
    bool isUtility = false;
    bool isBypassed = false;
};

// ============================================================================
// Motore Audio Modulare di MiMO Hub (C++20 / JUCE)
// Architettura V2: Grafo Dinamico di Processori DSP con Routing Reale
// ============================================================================
class AudioEngine : public juce::AudioIODeviceCallback
{
public:
    struct GraphNode
    {
        juce::String id;
        juce::String label;
        juce::String category;
        juce::String engine;
        bool isInstrument = false;
        bool isHardware = false;
        bool isEffect = false;
        bool isUtility = false;

        std::unique_ptr<NodeAudioProcessor> processor;
        std::atomic<bool> isBypassed { false };
        std::atomic<float> outputGain { 1.0f };
        std::atomic<float> dryWet { 1.0f };
        std::atomic<float> realtimePeak { 0.0f };

        // Buffer audio pre-allocati per rendering a 0 allocazioni real-time
        std::vector<float> bufferL;
        std::vector<float> bufferR;
    };

    AudioEngine()
    {
        masterGain.store(1.20f);
    }

    ~AudioEngine() override
    {
        stopAudio();
    }

    // Inizializzazione e apertura continua dell'uscita audio principale
    bool startAudio(int sampleRate = 48000, int bufferSize = 256)
    {
        if (isAudioRunning)
            return true;

        if (deviceManager == nullptr) deviceManager = std::make_unique<juce::AudioDeviceManager>();
        juce::AudioDeviceManager::AudioDeviceSetup setup; setup.sampleRate = sampleRate; setup.bufferSize = bufferSize;
        if (deviceManager->initialise(0, 2, nullptr, true).isNotEmpty()) deviceManager->initialiseWithDefaultDevices(0, 2);
        currentSampleRate = deviceManager->getCurrentAudioDevice() != nullptr ? deviceManager->getCurrentAudioDevice()->getCurrentSampleRate() : static_cast<double>(sampleRate);
        resetDSP(currentSampleRate);
        deviceManager->addAudioCallback(this);
        isAudioRunning = true; return true;
    }

    void stopAudio()
    {
        if (deviceManager != nullptr)
        {
            deviceManager->removeAudioCallback(this);
            deviceManager->closeAudioDevice();
        }
        isAudioRunning = false;
    }

    void resetDSP(double sampleRate)
    {
        currentSampleRate = std::max(8000.0, sampleRate);
        const std::lock_guard<std::mutex> lock(graphMutex);

        // Reset processori standalone di riserva
        drumKit.reset(currentSampleRate);
        synthVoice.reset(currentSampleRate);
        subVoice.reset(currentSampleRate);

        svfFilterL.reset(currentSampleRate);
        svfFilterR.reset(currentSampleRate);
        tapeDelay.reset(currentSampleRate);
        reverb.reset(currentSampleRate);

        // Reset tutti i nodi nel grafo dinamico
        for (auto& node : graphNodes)
        {
            if (node->processor != nullptr)
                node->processor->reset(currentSampleRate);
            node->bufferL.assign(2048, 0.0f);
            node->bufferR.assign(2048, 0.0f);
        }
    }

    // Sincronizzazione Dinamica del Grafo Audio (Thread-Safe)
    void syncGraph(const std::vector<NodeGraphDescriptor>& descriptors, const std::vector<NodeAudioRoute>& routes)
    {
        std::vector<std::shared_ptr<GraphNode>> newNodes;
        for (const auto& d : descriptors)
        {
            std::shared_ptr<GraphNode> existingNode;
            {
                const std::lock_guard<std::mutex> lock(graphMutex);
                for (const auto& n : graphNodes) if (n->id == d.id) { existingNode = n; break; }
            }
            if (existingNode != nullptr)
            {
                existingNode->isInstrument = d.isInstrument; existingNode->isHardware = d.isHardware;
                existingNode->isEffect = d.isEffect; existingNode->isUtility = d.isUtility;
                existingNode->isBypassed.store(d.isBypassed);
                if (existingNode->processor != nullptr) existingNode->processor->setBypass(d.isBypassed);
                newNodes.push_back(existingNode);
            }
            else
            {
                auto node = std::make_shared<GraphNode>();
                node->id = d.id; node->label = d.label; node->category = d.category; node->engine = d.engine;
                node->isInstrument = d.isInstrument; node->isHardware = d.isHardware;
                node->isEffect = d.isEffect; node->isUtility = d.isUtility;
                node->isBypassed.store(d.isBypassed);
                node->processor = createProcessorForNode(d.id, d.label, d.category, d.engine);
                if (node->processor != nullptr) { node->processor->reset(currentSampleRate); node->processor->setBypass(d.isBypassed); }
                node->bufferL.assign(2048, 0.0f); node->bufferR.assign(2048, 0.0f);
                newNodes.push_back(node);
            }
        }
        const std::lock_guard<std::mutex> lock(graphMutex);
        graphNodes = std::move(newNodes); activeRoutes = routes;
    }

    void syncGraphRoutes(const std::vector<NodeAudioRoute>& routes)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        activeRoutes = routes;
    }

    // ========================================================================
    // Controlli Standard V2 per Nodo: Volume, Dry/Wet, Bypass, VU-Meter
    // ========================================================================
    void setNodeVolume(const juce::String& nodeId, float gainLinear)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->outputGain.store(gainLinear); if (n->processor) n->processor->setOutputGain(gainLinear); break; }
    }

    void setNodeDryWet(const juce::String& nodeId, float mixNormalized)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->dryWet.store(mixNormalized); if (n->processor) n->processor->setDryWet(mixNormalized); break; }
    }

    void setNodeBypass(const juce::String& nodeId, bool isBypassed)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) { n->isBypassed.store(isBypassed); if (n->processor) n->processor->setBypass(isBypassed); break; }
    }

    bool getNodeBypass(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) return n->isBypassed.load();
        return false;
    }

    std::vector<std::shared_ptr<GraphNode>> getGraphNodesSnapshot() const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        return graphNodes;
    }

    float getNodePeak(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) return n->realtimePeak.load();
        return 0.0f;
    }

    float getNodeModulationValue(const juce::String& nodeId, const juce::String& pinId = "mod:out") const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId && n->processor != nullptr) return n->processor->getModulationValue(pinId);
        return -1.0f;
    }

    int getLooperStateForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return static_cast<int>(lp->getLoopState());
        return 0;
    }

    float getLooperPlayheadForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->getPlayheadNormalized();
        return 0.0f;
    }

    bool getLooperReverseForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isReverse();
        return false;
    }

    bool getLooperHalfSpeedForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* lp = dynamic_cast<dsp::TapeLooperProcessor*>(n->processor.get())) return lp->isHalfSpeed();
        return false;
    }

    int getSequencerStepForNode(const juce::String& nodeId) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getCurrentStep();
        return 0;
    }

    void setSequencerStepValue(const juce::String& nodeId, int stepIdx, float normVal)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) seq->setStepValue(stepIdx, normVal, true);
    }

    float getSequencerStepValue(const juce::String& nodeId, int stepIdx) const
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& n : graphNodes) if (n->id == nodeId) if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(n->processor.get())) return seq->getStepValue(stepIdx);
        return 0.5f;
    }

    // ========================================================================
    // Trigger ed Eventi
    // ========================================================================
    void triggerInstrument(const juce::String& targetNodeId, int subVoice, float velocity)
    {
        const std::lock_guard<std::mutex> lock(triggerMutex);
        pendingTriggers.push_back({ targetNodeId, subVoice, juce::jlimit(0.1f, 1.0f, velocity) });
    }

    struct TargetAction { juce::String nodeId; int voiceIdx = 0; };

    void triggerFromSource(const juce::String& sourceId, int subVoice, float velocity, bool isSecondary = false)
    {
        std::vector<TargetAction> targets;
        {
            const std::lock_guard<std::mutex> lock(graphMutex);
            for (const auto& r : activeRoutes)
            {
                const bool matchSource = (r.sourceNodeId == sourceId ||
                                         (sourceId == "hw-eye" && r.sourceNodeId == "hw-webcam") ||
                                         (sourceId == "hw-webcam" && r.sourceNodeId == "hw-eye"));
                bool pinMatches = false;
                int specificVoice = subVoice;

                if (r.targetPinId == "trigger:kick")       { specificVoice = 0; pinMatches = true; }
                else if (r.targetPinId == "trigger:snare") { specificVoice = 1; pinMatches = true; }
                else if (r.targetPinId == "trigger:hat")   { specificVoice = 2; pinMatches = true; }
                else if (r.targetPinId == "trigger:tom")   { specificVoice = 3; pinMatches = true; }
                else if (r.targetPinId == "trigger:clap")  { specificVoice = 4; pinMatches = true; }
                else if (r.sourcePinId == "trigger:out" || r.sourcePinId == "inst:out" || r.targetPinId == "inst:in" || r.targetPinId == "midi:in") pinMatches = true;
                else if (sourceId == "hw-drum")
                {
                    if (r.sourcePinId == ("trigger:piezo" + juce::String(subVoice + 1)) || r.sourcePinId == "trigger:out" || r.sourcePinId == "inst:out")
                        pinMatches = true;
                }
                else if (sourceId == "hw-eye" || sourceId == "hw-webcam")
                {
                    if (!isSecondary)
                    {
                        if (r.sourcePinId == "inst:dx" || r.sourcePinId == "inst:out") pinMatches = true;
                        else if (subVoice == 0 && (r.sourcePinId == "trigger:dx_pinch_idx" || r.sourcePinId == "trigger:pinch_idx")) pinMatches = true;
                        else if (subVoice == 1 && (r.sourcePinId == "trigger:dx_pinch_mid" || r.sourcePinId == "trigger:pinch_mid")) pinMatches = true;
                        else if (subVoice == 2 && (r.sourcePinId == "trigger:dx_pinch_rng" || r.sourcePinId == "trigger:pinch_rng")) pinMatches = true;
                        else if (subVoice == 3 && (r.sourcePinId == "trigger:dx_pinch_pky" || r.sourcePinId == "trigger:pinch_pky")) pinMatches = true;
                    }
                    else
                    {
                        if (r.sourcePinId == "inst:sx") pinMatches = true;
                        else if (subVoice == 0 && (r.sourcePinId == "trigger:sx_pinch_idx" || r.sourcePinId == "trigger:sx_pinch")) pinMatches = true;
                        else if (subVoice == 1 && r.sourcePinId == "trigger:sx_pinch_mid") pinMatches = true;
                        else if (subVoice == 2 && r.sourcePinId == "trigger:sx_pinch_rng") pinMatches = true;
                        else if (subVoice == 3 && r.sourcePinId == "trigger:sx_pinch_pky") pinMatches = true;
                    }
                }
                else if (r.sourcePinId.startsWith("trigger:") || r.targetPinId == "trigger:in") pinMatches = true;

                if (matchSource && pinMatches)
                {
                    juce::String targetInstId = r.targetNodeId;
                    for (const auto& n : graphNodes)
                    {
                        if (n->id == targetInstId && n->isEffect)
                        {
                            for (const auto& r2 : activeRoutes)
                                if (r2.sourceNodeId == targetInstId)
                                    for (const auto& other : graphNodes)
                                        if (other->id == r2.targetNodeId && other->isInstrument) targetInstId = other->id;
                            break;
                        }
                    }
                    targets.push_back({ targetInstId, specificVoice });
                }
            }

            if (targets.empty())
            {
                for (const auto& r : activeRoutes)
                {
                    const bool matchSource = (r.sourceNodeId == sourceId ||
                                             (sourceId == "hw-eye" && r.sourceNodeId == "hw-webcam") ||
                                             (sourceId == "hw-webcam" && r.sourceNodeId == "hw-eye"));
                    if (matchSource)
                    {
                        if (r.targetNodeId == "rockpi")
                        {
                            for (const auto& r2 : activeRoutes)
                                if (r2.sourceNodeId == "rockpi" && !r2.isModulation)
                                    targets.push_back({ r2.targetNodeId, subVoice });
                        }
                        else if (!r.isModulation) targets.push_back({ r.targetNodeId, subVoice });
                    }
                }
            }
        }

        if (targets.empty())
        {
            if (sourceId == "hw-eye" || sourceId == "hw-webcam")
                triggerSoundById(getEyeFingerSound(isSecondary ? (subVoice + 4) : subVoice), velocity);
            else
                triggerInstrument("default-instrument", subVoice, velocity);
        }
        else
        {
            for (const auto& target : targets) triggerInstrument(target.nodeId, target.voiceIdx, velocity);
        }
    }

    // ========================================================================
    // Streaming Audio Microfono Live Lock-Free (Fase 12.2.2)
    // ========================================================================
    void pushMicrophoneAudio(const float* monoIn, int numSamples) noexcept
    {
        if (monoIn == nullptr || numSamples <= 0) return;
        int wr = micRingWriteIndex.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            micRingBuffer[static_cast<size_t>(wr % micRingBufferSize)] = monoIn[i];
            wr++;
        }
        micRingWriteIndex.store(wr, std::memory_order_release);
    }

    // ========================================================================
    // Modulazione Parametri (CV / X-Y-Z Occhio)
    // ========================================================================
    void setModulation(const juce::String& nodeId, const juce::String& paramKey, float valueNorm)
    {
        const float v = juce::jlimit(0.0f, 1.0f, valueNorm);
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& node : graphNodes)
        {
            if (node->id == nodeId)
            {
                if (paramKey == "vol" || paramKey == "volume")
                {
                    node->outputGain.store(v * 1.5f);
                    if (node->processor != nullptr) node->processor->setOutputGain(v * 1.5f);
                }
                else if (paramKey == "mix" || paramKey == "drywet")
                {
                    node->dryWet.store(v);
                    if (node->processor != nullptr) node->processor->setDryWet(v);
                }
                if (node->processor != nullptr) node->processor->setParameter(paramKey, v);

                const juce::String fullTag = (node->id + " " + node->label + " " + node->category).toLowerCase();
                if (fullTag.contains("drum") || fullTag.contains("percuss") || fullTag.contains("kit"))
                {
                    drumKit.setParameter(paramKey, v);
                    if (paramKey == "vol" || paramKey == "volume") drumKit.setOutputGain(v * 1.5f);
                }
                else if (fullTag.contains("synth") || fullTag.contains("va") || fullTag.contains("lead"))
                    synthVoice.setParameter(paramKey, v);
                return;
            }
        }

        const juce::String targetLower = nodeId.toLowerCase();
        if (targetLower.contains("drum") || targetLower.contains("percuss") || targetLower == "hw-drum")
        {
            drumKit.setParameter(paramKey, v);
            if (paramKey == "vol" || paramKey == "volume") drumKit.setOutputGain(v * 1.5f);
        }
        else if (targetLower.contains("synth")) synthVoice.setParameter(paramKey, v);

        setModulation(paramKey, v);
    }

    void setModulation(const juce::String& paramKey, float valueNorm)
    {
        const float v = juce::jlimit(0.0f, 1.0f, valueNorm);
        if (paramKey == "cutoff") filterCutoffHz.store(40.0f * std::pow(400.0f, v));
        else if (paramKey == "res" || paramKey == "resonance") filterReso.store(juce::jlimit(0.2f, 12.0f, 0.2f + v * 8.0f));
        else if (paramKey == "delay_time" || paramKey == "time") delayTimeMs.store(juce::jlimit(20.0f, 1200.0f, 20.0f + v * 900.0f));
        else if (paramKey == "delay_feedback" || paramKey == "fb") delayFeedback.store(juce::jlimit(0.0f, 90.0f, v * 85.0f));
        else if (paramKey == "reverb_room" || paramKey == "room") reverbRoomSize.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
        else if (paramKey == "reverb_mix" || paramKey == "mix") reverbWetMix.store(juce::jlimit(0.0f, 100.0f, v * 100.0f));
    }

    void setHand3D(float x, float y, float z, bool isPresent)
    {
        const std::lock_guard<std::mutex> lock(graphMutex);
        for (auto& node : graphNodes)
            if (auto* theremin = dynamic_cast<dsp::Theremin3DVoice*>(node->processor.get()))
                theremin->setHand3D(x, y, z, isPresent);
    }

    void setMasterVolume(float gain) { masterGain.store(juce::jlimit(0.0f, 2.0f, gain)); }
    float getMasterPeak() const noexcept { return masterPeak.load(); }
    bool isRunning() const noexcept { return isAudioRunning; }

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        if (device != nullptr) { currentSampleRate = device->getCurrentSampleRate(); resetDSP(currentSampleRate); }
    }

    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext(const float* const* /*inputChannelData*/,
                                          int /*numInputChannels*/,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& /*context*/) override
    {
        if (outputChannelData == nullptr || numOutputChannels <= 0 || numSamples <= 0) return;

        float* outL = outputChannelData[0];
        float* outR = (numOutputChannels > 1) ? outputChannelData[1] : nullptr;
        if (outL != nullptr) juce::FloatVectorOperations::clear(outL, numSamples);
        if (outR != nullptr) juce::FloatVectorOperations::clear(outR, numSamples);

        const int safeSamples = std::min(numSamples, 2048);
        std::vector<TriggerEvent> triggersToProcess;
        {
            const std::lock_guard<std::mutex> lock(triggerMutex);
            triggersToProcess.swap(pendingTriggers);
        }

        const std::lock_guard<std::mutex> lock(graphMutex);
        for (const auto& ev : triggersToProcess)
        {
            bool triggered = false;
            for (auto& node : graphNodes)
            {
                if (node->id == ev.targetNodeId && node->processor != nullptr)
                {
                    node->processor->trigger(ev.subVoice, ev.velocity);
                    triggered = true; break;
                }
            }
            if (!triggered)
            {
                for (auto& node : graphNodes)
                {
                    if (node->isInstrument && node->processor != nullptr)
                    {
                        node->processor->trigger(ev.subVoice, ev.velocity);
                        triggered = true; break;
                    }
                }
                if (!triggered) triggerSoundById(ev.subVoice, ev.velocity);
            }
        }

        // 2. Rendering degli Strumenti
        for (auto& node : graphNodes)
        {
            if (node->isInstrument && node->processor != nullptr)
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);
                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, false);
                node->realtimePeak.store(node->processor->getPeakLevel());
            }
        }

        // 2b. Rendering dei Nodi di Utilità & Modulatori CV (Multi-Wave LFO, Envelope Follower, Looper)
        for (auto& node : graphNodes)
        {
            if (node->isUtility && node->processor != nullptr)
            {
                juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

                // Somma eventuali ingressi audio (es. Envelope Follower o Looper)
                for (const auto& r : activeRoutes)
                {
                    if (r.targetNodeId == node->id && (r.targetPinId == "audio:in" || !r.isModulation))
                    {
                        for (auto& src : graphNodes)
                        {
                            if (src->id == r.sourceNodeId)
                            {
                                juce::FloatVectorOperations::add(node->bufferL.data(), src->bufferL.data(), safeSamples);
                                juce::FloatVectorOperations::add(node->bufferR.data(), src->bufferR.data(), safeSamples);
                            }
                        }
                    }
                }

                node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);
                node->realtimePeak.store(node->processor->getPeakLevel());

                // Controllo Trigger di fine ciclo LFO, Step Sequencer, Arpeggiator, Chord & Master Clock
                bool firedTrig = false;
                float trigPitchCv = -1.0f;
                if (auto* lfo = dynamic_cast<dsp::MultiWaveLFONode*>(node->processor.get()))
                    firedTrig = lfo->pullCycleTrigger();
                else if (auto* seq = dynamic_cast<dsp::StepSequencerNode*>(node->processor.get()))
                {
                    firedTrig = seq->pullStepTrigger();
                    if (firedTrig) trigPitchCv = seq->getModulationValue("mod:out");
                }
                else if (auto* arp = dynamic_cast<dsp::ArpeggiatorNode*>(node->processor.get()))
                {
                    firedTrig = arp->pullArpTrigger();
                    if (firedTrig) trigPitchCv = arp->getModulationValue("mod:out");
                }
                else if (auto* chd = dynamic_cast<dsp::ChordGeneratorNode*>(node->processor.get()))
                {
                    firedTrig = chd->pullChordTrigger();
                    if (firedTrig) trigPitchCv = chd->getModulationValue("mod:out");
                }
                else if (auto* clk = dynamic_cast<dsp::MasterClockNode*>(node->processor.get()))
                {
                    const bool p1 = clk->pullPulse1x();
                    const bool p2 = clk->pullPulse2x();
                    const bool p4 = clk->pullPulse4x();
                    firedTrig = p1 || p2 || p4;
                }
                else if (auto* cs = dynamic_cast<dsp::CircleSequencerNode*>(node->processor.get()))
                {
                    for (int r = 0; r < 4; ++r)
                    {
                        if (cs->pullRingTrigger(r))
                        {
                            const juce::String rPin = "trigger:ring" + juce::String(r + 1);
                            for (const auto& route : activeRoutes)
                            {
                                if (route.sourceNodeId == node->id && route.sourcePinId == rPin)
                                {
                                    for (auto& target : graphNodes)
                                    {
                                        if (target->id == route.targetNodeId && target->processor != nullptr)
                                        {
                                            int voiceIdx = 0;
                                            if (route.targetPinId == "trigger:snare") voiceIdx = 1;
                                            else if (route.targetPinId == "trigger:hat") voiceIdx = 2;
                                            else if (route.targetPinId == "trigger:tom") voiceIdx = 3;
                                            else if (route.targetPinId == "trigger:clap") voiceIdx = 4;
                                            target->processor->trigger(voiceIdx, 0.90f);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                else if (auto* ds = dynamic_cast<dsp::DrumGridSequencerNode*>(node->processor.get()))
                {
                    static const char* trkPins[] = { "trigger:kick", "trigger:snare", "trigger:clap", "trigger:hat" };
                    static const int trkVoices[] = { 0, 1, 4, 2 };
                    for (int t = 0; t < 4; ++t)
                    {
                        if (ds->pullTrackTrigger(t))
                        {
                            for (const auto& route : activeRoutes)
                            {
                                if (route.sourceNodeId == node->id && route.sourcePinId == trkPins[t])
                                {
                                    for (auto& target : graphNodes)
                                    {
                                        if (target->id == route.targetNodeId && target->processor != nullptr)
                                        {
                                            int voiceIdx = trkVoices[t];
                                            if (route.targetPinId == "trigger:snare") voiceIdx = 1;
                                            else if (route.targetPinId == "trigger:hat") voiceIdx = 2;
                                            else if (route.targetPinId == "trigger:tom") voiceIdx = 3;
                                            else if (route.targetPinId == "trigger:clap") voiceIdx = 4;
                                            target->processor->trigger(voiceIdx, 0.92f);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                else if (auto* pr = dynamic_cast<dsp::PianoRollNode*>(node->processor.get()))
                {
                    if (pr->pullTrigger())
                    {
                        firedTrig = true;
                        trigPitchCv = pr->getCurrentPitchCv();
                    }
                }

                if (firedTrig)
                {
                    for (const auto& r : activeRoutes)
                    {
                        if (r.sourceNodeId == node->id && (r.sourcePinId == "trigger:out" || r.sourcePinId.startsWith("trigger:") || r.sourcePinId.startsWith("clock:") || r.sourcePinId == "mod:out"))
                        {
                            // Se è un cavo mod:out normale verso una manopola param:..., non triggera la nota
                            if (r.sourcePinId == "mod:out" && r.targetPinId != "midi:in")
                                continue;

                            int voiceIdx = 0;
                            if (r.targetPinId == "trigger:snare") voiceIdx = 1;
                            else if (r.targetPinId == "trigger:hat") voiceIdx = 2;
                            else if (r.targetPinId == "trigger:tom") voiceIdx = 3;
                            else if (r.targetPinId == "trigger:clap") voiceIdx = 4;

                            for (auto& target : graphNodes)
                            {
                                if (target->id == r.targetNodeId)
                                {
                                    if (target->processor != nullptr)
                                    {
                                        if (trigPitchCv >= 0.0f)
                                            target->processor->setParameter("pitch", trigPitchCv);
                                        target->processor->trigger(voiceIdx, 0.9f);
                                    }
                                    // Se il target è un nodo Hardware o una Traccia Canzone/Pattern, propaga agli strumenti collegati
                                    if (target->isHardware && !target->isBypassed.load())
                                    {
                                        for (const auto& rHw : activeRoutes)
                                        {
                                            if (rHw.sourceNodeId == target->id || rHw.targetNodeId == target->id)
                                            {
                                                const auto instId = (rHw.sourceNodeId == target->id) ? rHw.targetNodeId : rHw.sourceNodeId;
                                                for (auto& instNode : graphNodes)
                                                {
                                                    if (instNode->id == instId && instNode->isInstrument && instNode->processor != nullptr)
                                                    {
                                                        if (trigPitchCv >= 0.0f)
                                                            instNode->processor->setParameter("pitch", trigPitchCv);
                                                        instNode->processor->trigger(voiceIdx, 0.9f);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // 2c. Raggruppamento Audio per Moduli Hardware / Tracce Canzone & Effetti di Singolo Strumento
        std::vector<juce::String> perInstFxIds;
        for (auto& hw : graphNodes)
        {
            if (!hw->isHardware) continue;
            juce::FloatVectorOperations::clear(hw->bufferL.data(), safeSamples);
            juce::FloatVectorOperations::clear(hw->bufferR.data(), safeSamples);
            if (hw->isBypassed.load()) continue; // Mute attivo su Traccia / Modulo Hardware

            if (hw->id == "hw-mic" || hw->id == "mic")
            {
                // Streaming Audio RAW del Microfono nel buffer DSP (Fase 12.2.2)
                int wr = micRingWriteIndex.load(std::memory_order_acquire);
                int rd = micRingReadIndex.load(std::memory_order_relaxed);
                int available = wr - rd;
                if (available > micRingBufferSize) rd = wr - micRingBufferSize;
                const int count = std::min(safeSamples, std::max(0, wr - rd));
                for (int i = 0; i < count; ++i)
                {
                    const float s = micRingBuffer[static_cast<size_t>(rd % micRingBufferSize)];
                    hw->bufferL[static_cast<size_t>(i)] = s;
                    hw->bufferR[static_cast<size_t>(i)] = s;
                    rd++;
                }
                micRingReadIndex.store(rd, std::memory_order_release);
            }

            // Se la Traccia ha un StepSequencer interno attivo, fallo avanzare e triggerare gli strumenti collegati
            if (auto* trkSeq = dynamic_cast<dsp::StepSequencerNode*>(hw->processor.get()))
            {
                trkSeq->processBlock(nullptr, nullptr, safeSamples);
                if (trkSeq->pullStepTrigger())
                {
                    const float pitchCv = trkSeq->getModulationValue("mod:out");
                    for (auto& inst : graphNodes)
                    {
                        if (!inst->isInstrument || inst->processor == nullptr) continue;
                        for (const auto& r : activeRoutes)
                        {
                            if ((r.sourceNodeId == hw->id && r.targetNodeId == inst->id) ||
                                (r.sourceNodeId == inst->id && r.targetNodeId == hw->id))
                            {
                                inst->processor->setParameter("pitch", pitchCv);
                                inst->processor->trigger(0, 0.88f);
                                break;
                            }
                        }
                    }
                }
            }

            for (auto& inst : graphNodes)
            {
                if (!inst->isInstrument) continue;
                bool isDirect = false;
                for (const auto& r : activeRoutes)
                    if ((r.sourceNodeId == hw->id && r.targetNodeId == inst->id) ||
                        (r.sourceNodeId == inst->id && r.targetNodeId == hw->id))
                        { isDirect = true; break; }

                if (isDirect)
                {
                    juce::FloatVectorOperations::add(hw->bufferL.data(), inst->bufferL.data(), safeSamples);
                    juce::FloatVectorOperations::add(hw->bufferR.data(), inst->bufferR.data(), safeSamples);
                    continue;
                }

                // Cerca se c'è un effetto intermedio tra hw e inst (hw <-> fx <-> inst)
                for (auto& fx : graphNodes)
                {
                    if (!fx->isEffect || fx->processor == nullptr) continue;
                    bool toHw = false, toInst = false;
                    for (const auto& r : activeRoutes)
                    {
                        if ((r.sourceNodeId == hw->id && r.targetNodeId == fx->id) ||
                            (r.sourceNodeId == fx->id && r.targetNodeId == hw->id)) toHw = true;
                        if ((r.sourceNodeId == fx->id && r.targetNodeId == inst->id) ||
                            (r.sourceNodeId == inst->id && r.targetNodeId == fx->id)) toInst = true;
                    }
                    if (toHw && toInst)
                    {
                        perInstFxIds.push_back(fx->id);
                        juce::FloatVectorOperations::clear(fx->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::clear(fx->bufferR.data(), safeSamples);
                        juce::FloatVectorOperations::add(fx->bufferL.data(), inst->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::add(fx->bufferR.data(), inst->bufferR.data(), safeSamples);
                        fx->processor->processNode(fx->bufferL.data(), fx->bufferR.data(), safeSamples, true);
                        fx->realtimePeak.store(fx->processor->getPeakLevel());
                        juce::FloatVectorOperations::add(hw->bufferL.data(), fx->bufferL.data(), safeSamples);
                        juce::FloatVectorOperations::add(hw->bufferR.data(), fx->bufferR.data(), safeSamples);
                        break;
                    }
                }
            }
        }

        // 3. Elaborazione della Catena di Effetti a valle (tra Modulo e MiMO / Master)
        for (int pass = 0; pass < 2; ++pass)
        {
            for (auto& node : graphNodes)
            {
                if (node->isEffect && node->processor != nullptr)
                {
                    if (std::find(perInstFxIds.begin(), perInstFxIds.end(), node->id) != perInstFxIds.end())
                        continue;

                    juce::FloatVectorOperations::clear(node->bufferL.data(), safeSamples);
                    juce::FloatVectorOperations::clear(node->bufferR.data(), safeSamples);

                    for (const auto& r : activeRoutes)
                    {
                        if (r.targetNodeId == node->id && (r.targetPinId == "audio:in" || !r.isModulation))
                        {
                            for (auto& src : graphNodes)
                            {
                                if (src->id == r.sourceNodeId)
                                {
                                    juce::FloatVectorOperations::add(node->bufferL.data(), src->bufferL.data(), safeSamples);
                                    juce::FloatVectorOperations::add(node->bufferR.data(), src->bufferR.data(), safeSamples);
                                }
                            }
                        }
                    }

                    node->processor->processNode(node->bufferL.data(), node->bufferR.data(), safeSamples, true);
                    node->realtimePeak.store(node->processor->getPeakLevel());
                }
            }
        }

        // 4. Somma al Master Bus
        int nodesSummedToMaster = 0;
        for (auto& node : graphNodes)
        {
            if (std::find(perInstFxIds.begin(), perInstFxIds.end(), node->id) != perInstFxIds.end())
                continue;

            if (node->isHardware)
            {
                bool hasDownstreamEffect = false, hasRouteToMaster = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == node->id && !r.isModulation)
                    {
                        if (r.targetNodeId == "master-out" || r.targetNodeId == "rockpi" || r.targetNodeId == "master")
                            hasRouteToMaster = true;
                        else
                            for (const auto& other : graphNodes)
                                if (other->id == r.targetNodeId && other->isEffect) hasDownstreamEffect = true;
                    }
                }
                if (hasRouteToMaster && !hasDownstreamEffect)
                {
                    if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                    if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    nodesSummedToMaster++;
                }
                continue;
            }

            if (node->isEffect)
            {
                bool hasRouteToMaster = false, hasDownstreamEffect = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == node->id && !r.isModulation)
                    {
                        if (r.targetNodeId == "master-out" || r.targetNodeId == "rockpi" || r.targetNodeId == "master")
                            hasRouteToMaster = true;
                        else
                            for (const auto& other : graphNodes)
                                if (other->id == r.targetNodeId && other->isEffect) hasDownstreamEffect = true;
                    }
                }
                if (hasRouteToMaster || !hasDownstreamEffect)
                {
                    if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                    if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    nodesSummedToMaster++;
                }
                continue;
            }

            if (node->isInstrument)
            {
                bool connectedToHw = false;
                for (const auto& r : activeRoutes)
                {
                    if (r.sourceNodeId == node->id || r.targetNodeId == node->id)
                    {
                        const auto otherId = (r.sourceNodeId == node->id) ? r.targetNodeId : r.sourceNodeId;
                        for (const auto& other : graphNodes)
                            if (other->id == otherId && other->isHardware) connectedToHw = true;
                    }
                }
                if (!connectedToHw)
                {
                    if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                    if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    nodesSummedToMaster++;
                }
                continue;
            }

            if (node->isUtility && (dynamic_cast<dsp::TapeLooperProcessor*>(node->processor.get()) != nullptr ||
                                    dynamic_cast<dsp::ChordGeneratorNode*>(node->processor.get()) != nullptr))
            {
                bool hasDownstreamEffect = false;
                for (const auto& r : activeRoutes)
                    if (r.sourceNodeId == node->id && !r.isModulation)
                        for (const auto& other : graphNodes)
                            if (other->id == r.targetNodeId && other->isEffect) hasDownstreamEffect = true;
                if (!hasDownstreamEffect)
                {
                    if (outL != nullptr) juce::FloatVectorOperations::add(outL, node->bufferL.data(), safeSamples);
                    if (outR != nullptr) juce::FloatVectorOperations::add(outR, node->bufferR.data(), safeSamples);
                    nodesSummedToMaster++;
                }
            }
        }

        // Fase 12.1.3: Disaccoppiamento Rigoroso (Zero suoni automatici forzati senza strumento collegato)

        // 5. Guadagno Master & Soft Limiter Anti-Clipping Tanh (Udo Zölzer)
        const float mg = masterGain.load();
        float peak = 0.0f;

        for (int i = 0; i < safeSamples; ++i)
        {
            if (outL != nullptr)
            {
                outL[i] = dsp::softClipTanh(outL[i] * mg);
                peak = std::max(peak, std::abs(outL[i]));
            }
            if (outR != nullptr)
            {
                outR[i] = dsp::softClipTanh(outR[i] * mg);
                peak = std::max(peak, std::abs(outR[i]));
            }
        }

        masterPeak.store(peak);
    }

    // ========================================================================
    // Funzioni Ausiliarie Retrocompatibili (Modulo Occhio e Suoni Default)
    // ========================================================================
    void setEyeFingerSound(int globalIndex, int soundId)
    {
        switch (globalIndex) {
            case 0: eyeFingerSound0.store(soundId); break; case 1: eyeFingerSound1.store(soundId); break;
            case 2: eyeFingerSound2.store(soundId); break; case 3: eyeFingerSound3.store(soundId); break;
            case 4: eyeFingerSound4.store(soundId); break; case 5: eyeFingerSound5.store(soundId); break;
            case 6: eyeFingerSound6.store(soundId); break; case 7: eyeFingerSound7.store(soundId); break;
            default: break;
        }
    }

    int getEyeFingerSound(int globalIndex) const
    {
        switch (globalIndex) {
            case 0: return eyeFingerSound0.load(); case 1: return eyeFingerSound1.load();
            case 2: return eyeFingerSound2.load(); case 3: return eyeFingerSound3.load();
            case 4: return eyeFingerSound4.load(); case 5: return eyeFingerSound5.load();
            case 6: return eyeFingerSound6.load(); case 7: return eyeFingerSound7.load();
            default: return 0;
        }
    }

    void triggerSoundById(int soundId, float velocity)
    {
        const float v = juce::jlimit(0.15f, 1.0f, velocity);
        switch (soundId) {
            case 0: case 1: case 2: case 3: drumKit.trigger(soundId, v); break;
            case 4: synthVoice.triggerNote(130.81f, v, false); break; case 5: synthVoice.triggerNote(146.83f, v, false); break;
            case 6: synthVoice.triggerNote(164.81f, v, false); break; case 7: synthVoice.triggerNote(196.00f, v, false); break;
            case 8: synthVoice.triggerNote(220.00f, v, false); break; case 9: case 10: synthVoice.triggerNote(261.63f, v, false); break;
            case 11: synthVoice.triggerNote(329.63f, v, false); break; case 12: subVoice.triggerNote(48.0f, v, true); break;
            case 13: drumKit.trigger(1, v); break; case 14: synthVoice.triggerNote(523.25f, v, false); break;
            default: drumKit.trigger(soundId % 4, v); break;
        }
    }

private:
    static std::unique_ptr<NodeAudioProcessor> createProcessorForNode(
        const juce::String& id, const juce::String& label, const juce::String& category, const juce::String& engine)
    {
        const juce::String full = (id + " " + label + " " + category + " " + engine).toLowerCase();

        // 1. Voci Singole Percussioni Pre-Configurate (Fase 7.2)
        if (id.startsWithIgnoreCase("drum-voice-"))
        {
            auto drm = std::make_unique<dsp::AnalogDrumKit>();
            if (id.containsIgnoreCase("kick808"))          drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Kick808);
            else if (id.containsIgnoreCase("kick-acoustic")) drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::KickAcoustic);
            else if (id.containsIgnoreCase("snare"))       drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Snare);
            else if (id.containsIgnoreCase("clap"))        drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Clap);
            else if (id.containsIgnoreCase("hihat") || id.containsIgnoreCase("hat")) drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::HiHat);
            else if (id.containsIgnoreCase("tom"))         drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Tom);
            else if (id.containsIgnoreCase("cymbal"))      drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::Cymbal);
            else if (id.containsIgnoreCase("wood"))        drm->setSingleVoiceMode(dsp::AnalogDrumKit::SingleVoiceMode::WoodShaker);
            return drm;
        }

        // 2. Moduli Traccia Canzone / Sequencer / Arpeggiatore / Accordi / Master Clock (Fase 7.3, Fase 8 & Fase 12.3)
        if (id.startsWithIgnoreCase("util-circle-sequencer") || full.contains("circle"))
            return std::make_unique<dsp::CircleSequencerNode>();
        if (id.startsWithIgnoreCase("util-drum-grid-sequencer") || full.contains("drum grid") || full.contains("drum-grid"))
            return std::make_unique<dsp::DrumGridSequencerNode>();
        if (id.startsWithIgnoreCase("util-piano-roll") || full.contains("piano roll") || full.contains("piano-roll"))
            return std::make_unique<dsp::PianoRollNode>();
        if (id.startsWithIgnoreCase("track-node") || id.startsWithIgnoreCase("util-step-sequencer") || full.contains("sequencer"))
            return std::make_unique<dsp::StepSequencerNode>();
        if (id.startsWithIgnoreCase("util-arpeggiator") || full.contains("arpeggiat"))
            return std::make_unique<dsp::ArpeggiatorNode>();
        if (id.startsWithIgnoreCase("util-chord") || full.contains("chord"))
            return std::make_unique<dsp::ChordGeneratorNode>();
        if (id.startsWithIgnoreCase("util-master-clock") || full.contains("master clock"))
            return std::make_unique<dsp::MasterClockNode>();

        if (full.contains("theremin")) return std::make_unique<dsp::Theremin3DVoice>();
        if (full.contains("karplus") || full.contains("pluck") || full.contains("kalimba") || full.contains("box") || full.contains("carillon"))
            return std::make_unique<dsp::KarplusPluckVoice>();
        if (full.contains("felt") || full.contains("piano")) {
            auto piano = std::make_unique<dsp::MelodicSynthVoice>(); piano->setIsPianoFelt(true); return piano;
        }
        if (full.contains("drum") || full.contains("kit") || full.contains("toy") || full.contains("percuss") || full.contains("cassa"))
            return std::make_unique<dsp::AnalogDrumKit>();
        if (full.contains("synth") || full.contains("va") || full.contains("lead") || full.contains("bass") || full.contains("chalk"))
            return std::make_unique<dsp::MelodicSynthVoice>();
        if (full.contains("saturaz") || full.contains("drive") || full.contains("soft") || full.contains("overdrive"))
            return std::make_unique<dsp::SoftSaturatorNode>();
        if (full.contains("moog") || full.contains("ladder")) return std::make_unique<dsp::MoogLadderNode>();
        if (full.contains("chorus") || full.contains("bbd") || full.contains("ensemble")) return std::make_unique<dsp::BBDChorusNode>();
        if (full.contains("filtro") || full.contains("filter") || full.contains("svf") || full.contains("naif")) return std::make_unique<dsp::SVFFilterNode>();
        if (full.contains("eco") || full.contains("delay") || full.contains("nastro")) return std::make_unique<dsp::StereoTapeDelay>();
        if (full.contains("riverbero") || full.contains("reverb") || full.contains("fdn") || full.contains("cattedrale")) return std::make_unique<dsp::LushReverb>();
        if (full.contains("lfo") || full.contains("mod_lfo")) return std::make_unique<dsp::MultiWaveLFONode>();
        if (full.contains("scale") || full.contains("quantiz")) return std::make_unique<dsp::ScaleLock>();
        if (full.contains("follower") || full.contains("env")) return std::make_unique<dsp::EnvelopeFollower>();
        if (full.contains("looper") || full.contains("tape_loop")) return std::make_unique<dsp::TapeLooperProcessor>();
        if (category.containsIgnoreCase("Effett") || id.startsWithIgnoreCase("fx-")) return std::make_unique<dsp::SVFFilterNode>();
        return std::make_unique<dsp::AnalogDrumKit>();
    }

    struct TriggerEvent
    {
        juce::String targetNodeId;
        int subVoice = 0;
        float velocity = 0.8f;
    };

    std::unique_ptr<juce::AudioDeviceManager> deviceManager;
    bool isAudioRunning = false;
    double currentSampleRate = 48000.0;

    // Grafo Dinamico di Nodi Audio
    mutable std::mutex graphMutex;
    std::vector<std::shared_ptr<GraphNode>> graphNodes;
    std::vector<NodeAudioRoute> activeRoutes;

    // Trigger Thread-Safe
    std::mutex triggerMutex;
    std::vector<TriggerEvent> pendingTriggers;

    // Voci di Riserva
    dsp::AnalogDrumKit drumKit;
    dsp::MelodicSynthVoice synthVoice;
    dsp::MelodicSynthVoice subVoice;
    dsp::SVF_ZDF svfFilterL;
    dsp::SVF_ZDF svfFilterR;
    dsp::StereoTapeDelay tapeDelay;
    dsp::LushReverb reverb;

    // Suoni per ciascun dito del Modulo Occhio (0..3: DX, 4..7: SX)
    std::atomic<int> eyeFingerSound0 { 0 };
    std::atomic<int> eyeFingerSound1 { 1 };
    std::atomic<int> eyeFingerSound2 { 2 };
    std::atomic<int> eyeFingerSound3 { 3 };
    std::atomic<int> eyeFingerSound4 { 4 };
    std::atomic<int> eyeFingerSound5 { 5 };
    std::atomic<int> eyeFingerSound6 { 6 };
    std::atomic<int> eyeFingerSound7 { 10 };

    // Parametri Atomici Macro Master
    std::atomic<float> masterGain { 1.20f };
    std::atomic<float> masterPeak { 0.0f };

    std::atomic<float> filterCutoffHz { 4500.0f };
    std::atomic<float> filterReso { 1.2f };

    std::atomic<float> delayTimeMs { 320.0f };
    std::atomic<float> delayFeedback { 35.0f };
    std::atomic<float> delayWetMix { 25.0f };

    std::atomic<float> reverbRoomSize { 65.0f };
    std::atomic<float> reverbWetMix { 25.0f };

    // Buffer Lock-Free Streaming Microfono (Fase 12.2.2)
    static constexpr int micRingBufferSize = 8192;
    std::array<float, micRingBufferSize> micRingBuffer {};
    std::atomic<int> micRingWriteIndex { 0 };
    std::atomic<int> micRingReadIndex { 0 };
};

} // namespace mimo::audio
