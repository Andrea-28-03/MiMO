#include "RockPiMacroBridge.h"
#include "Esp32SerialTransport.h"
#include "../GUI/MainComponent.h"
#include "../Data/MimoModSchema.h"
#include "../GUI/MiMOLookAndFeel.h"

namespace mimo
{

juce::String MimoLiteCompatibilityReport::getBadgeText() const
{
    if (standaloneReady)
        return "MiMO Lite Offline: OK";
    return "Richiede PC (" + reasons.joinIntoString(" + ") + ")";
}

std::vector<RockPiMacroSlot> RockPiMacroBridge::collectUnifiedMacros(const std::vector<CanvasNode>& nodes)
{
    std::vector<RockPiMacroSlot> slots;
    slots.reserve(8);

    auto appendParam = [&](const CanvasNode& n, const KnobParam& p, const juce::String& forcedLabel = {})
    {
        if (static_cast<int>(slots.size()) >= 8)
            return;
        for (const auto& existing : slots)
            if (existing.nodeId == n.id && existing.paramKey == p.key)
                return;

        RockPiMacroSlot s;
        s.index = static_cast<int>(slots.size());
        s.nodeId = n.id;
        s.paramKey = p.key;
        s.label = forcedLabel.isNotEmpty() ? forcedLabel : p.label;
        s.normalizedValue = p.getNormalized();
        s.formattedValue = p.getFormattedValue();
        s.colour = n.crayonColour.isTransparent() ? MiMOLookAndFeel::crayonOchre : n.crayonColour;
        slots.push_back(std::move(s));
    };

    // Pass 1: .mimomod explicit console_macros / rockpi_macros (highest priority)
    for (const auto& n : nodes)
    {
        if (n.mimoModId.isEmpty())
            continue;
        if (const auto opt = mimo::data::MimoModRegistry::instance().findById(n.mimoModId))
        {
            for (const auto& key : opt->rockpiMacros)
            {
                if (static_cast<int>(slots.size()) >= 8) break;
                for (const auto& p : n.directParams)
                    if (p.key == key) { appendParam(n, p); break; }
                for (const auto& blk : n.innerBlocks)
                    for (const auto& p : blk.params)
                        if (p.key == key) { appendParam(n, p); break; }
            }
        }
    }

    // Pass 2: External VST3 macros
    for (const auto& n : nodes)
    {
        if (!CanvasGraphHelper::isVst3NodeId(n.id))
            continue;
        for (const auto& p : n.directParams)
        {
            if (static_cast<int>(slots.size()) >= 8) break;
            if (p.key.startsWith("macro"))
                appendParam(n, p);
        }
    }

    // Pass 3: Sampler, Instrument, Effect & Visual directParams
    for (const auto& n : nodes)
    {
        if (n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut)
            continue;
        for (const auto& p : n.directParams)
        {
            if (static_cast<int>(slots.size()) >= 8) break;
            if (p.isExposed)
                appendParam(n, p);
        }
        for (const auto& blk : n.innerBlocks)
        {
            for (const auto& p : blk.params)
            {
                if (static_cast<int>(slots.size()) >= 8) break;
                if (p.isExposed)
                    appendParam(n, p);
            }
        }
    }

    return slots;
}

MimoLiteCompatibilityReport RockPiMacroBridge::inspectStandaloneCompatibility(const std::vector<CanvasNode>& nodes)
{
    MimoLiteCompatibilityReport rep;
    for (const auto& n : nodes)
    {
        if (CanvasGraphHelper::isVst3NodeId(n.id))
            rep.vst3Count++;
        if (n.id.startsWithIgnoreCase("vis-stage-out") || n.id.startsWithIgnoreCase("vis-isf-shader"))
            rep.heavyVisualCount++;
    }
    if (rep.vst3Count > 0)
    {
        rep.standaloneReady = false;
        rep.reasons.add(juce::String(rep.vst3Count) + " VST3/CLAP");
    }
    if (rep.heavyVisualCount > 0)
    {
        rep.standaloneReady = false;
        rep.reasons.add(juce::String(rep.heavyVisualCount) + " Video HD");
    }
    return rep;
}

bool RockPiMacroBridge::sendDisplaySnapshotUdp(const std::vector<RockPiMacroSlot>& slots,
                                               const juce::String& sceneName,
                                               const juce::String& host,
                                               int port)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("type", "rockpi_macro_frame");
    root->setProperty("scene", sceneName.isNotEmpty() ? sceneName : "MiMO Live");

    juce::Array<juce::var> arr;
    for (const auto& s : slots)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("idx", s.index);
        o->setProperty("label", s.label);
        o->setProperty("val", s.normalizedValue);
        o->setProperty("text", s.formattedValue);
        arr.add(juce::var(o));
    }
    root->setProperty("macros", arr);

    const juce::String json = juce::JSON::toString(juce::var(root), true);
    const juce::MemoryBlock mb(json.toRawUTF8(), json.getNumBytesAsUTF8());

    juce::DatagramSocket sock(false);
    sock.bindToPort(0);
    return sock.write(host, port, mb.getData(), static_cast<int>(mb.getSize())) > 0;
}

bool RockPiMacroBridge::applyHardwareEncoderDelta(MainComponent& comp, int slotIndex, float deltaNorm)
{
    const auto slots = collectUnifiedMacros(comp.nodes);
    if (slotIndex < 0 || slotIndex >= static_cast<int>(slots.size()))
        return false;

    const auto& target = slots[static_cast<size_t>(slotIndex)];
    for (auto& n : comp.nodes)
    {
        if (n.id != target.nodeId)
            continue;
        auto updateParam = [&](KnobParam& p)
        {
            const float nextNorm = juce::jlimit(0.0f, 1.0f, p.getNormalized() + deltaNorm);
            p.setFromNormalized(nextNorm);
            comp.audioEngine.setModulation(n.id, p.key, nextNorm);
        };
        for (auto& p : n.directParams)
        {
            if (p.key == target.paramKey)
            {
                updateParam(p);
                comp.repaint();
                return true;
            }
        }
        for (auto& blk : n.innerBlocks)
        {
            for (auto& p : blk.params)
            {
                if (p.key == target.paramKey)
                {
                    updateParam(p);
                    comp.repaint();
                    return true;
                }
            }
        }
    }
    return false;
}

// =============================================================================
// HardwareConsoleController (MiMO Core — ESP32-S3 Zero Touch)
// =============================================================================

HardwareConsoleController::HardwareConsoleController(std::unique_ptr<IConsoleTransport> customTransport)
    : transport(customTransport != nullptr ? std::move(customTransport)
                                           : std::make_unique<Esp32SerialTransport>())
{
}

HardwareConsoleController::~HardwareConsoleController()
{
    stop();
}

void HardwareConsoleController::start()
{
    if (transport != nullptr)
        transport->start();
}

void HardwareConsoleController::stop()
{
    if (transport != nullptr)
        transport->stop();
}

bool HardwareConsoleController::isConnected() const
{
    return transport != nullptr && transport->isConnected();
}

juce::String HardwareConsoleController::getStatusText() const
{
    return transport != nullptr ? transport->getStatusText() : "MiMO Core: non inizializzato";
}

void HardwareConsoleController::processInboundAndSyncDisplay(MainComponent& comp, double nowSec)
{
    if (transport == nullptr)
        return;

    ConsoleInboundEvent ev {};
    while (transport->popInboundEvent(ev))
        handleInboundEvent(comp, ev);

    if (transport->isConnected())
        syncDisplayDiffs(comp, nowSec);
    else
        hasSentInitialSnapshot = false;
}

void HardwareConsoleController::handleInboundEvent(MainComponent& comp, const ConsoleInboundEvent& ev)
{
    switch (ev.type)
    {
        case WireMsgType::Hello:
            hasSentInitialSnapshot = false;
            break;

        case WireMsgType::BtnEvent:
        {
            const auto action = static_cast<ConsoleBtnAction>(ev.flagsOrAction);
            if (ev.id < 5)
            {
                // 5 Switch meccanici S1..S5
                if (action == ConsoleBtnAction::ShortClick || action == ConsoleBtnAction::Down)
                {
                    if (comp.activeTab == ActiveTab::Live)
                    {
                        comp.triggerSceneSlot(static_cast<int>(ev.id), true);
                    }
                    else
                    {
                        activeStudioSlot = ev.id;
                        comp.activeSceneSlot = static_cast<int>(ev.id);
                    }
                    comp.repaint();
                }
            }
            else if (ev.id == 5)
            {
                // Encoder 1 (Workspace) SW: sblocco rotazione o toggle diretto STUDIO <-> LIVE su doppio click
                if (action == ConsoleBtnAction::ShortClick)
                    workspaceUnlocked = !workspaceUnlocked;
                else if (action == ConsoleBtnAction::DoubleClick)
                {
                    comp.activeTab = (comp.activeTab == ActiveTab::Live) ? ActiveTab::Studio : ActiveTab::Live;
                    workspaceUnlocked = false;
                    comp.repaint();
                }
            }
            break;
        }

        case WireMsgType::EncDelta:
        {
            if (ev.delta == 0)
                break;

            const bool pressed = (ev.flagsOrAction & 0x01) != 0;
            const float step = pressed ? 0.045f : 0.018f;
            const float deltaNorm = static_cast<float>(ev.delta) * step;

            if (ev.id == static_cast<uint8_t>(ConsoleEncoderId::Workspace))
            {
                if (workspaceUnlocked)
                {
                    comp.activeTab = (ev.delta > 0) ? ActiveTab::Live : ActiveTab::Studio;
                    workspaceUnlocked = false;
                    comp.repaint();
                }
            }
            else if (ev.id == static_cast<uint8_t>(ConsoleEncoderId::Effects))
            {
                RockPiMacroBridge::applyHardwareEncoderDelta(comp, 1, deltaNorm);
            }
            else if (ev.id == static_cast<uint8_t>(ConsoleEncoderId::Instruments))
            {
                RockPiMacroBridge::applyHardwareEncoderDelta(comp, 0, deltaNorm);
            }
            break;
        }

        case WireMsgType::PedalVal:
        {
            const float norm = juce::jlimit(0.0f, 1.0f, static_cast<float>(ev.rawU16) / 4095.0f);
            if (comp.activeTab == ActiveTab::Live)
            {
                if (pedalArmed && norm >= 0.65f)
                {
                    pedalArmed = false;
                    const int nextSlot = (comp.activeSceneSlot + 1) % 5;
                    comp.triggerSceneSlot(nextSlot, true);
                    comp.repaint();
                }
                else if (!pedalArmed && norm <= 0.35f)
                {
                    pedalArmed = true;
                }
            }
            break;
        }

        case WireMsgType::ExtI2c:
        case WireMsgType::Heartbeat:
        default:
            break;
    }
}

void HardwareConsoleController::syncDisplayDiffs(MainComponent& comp, double nowSec)
{
    const auto trSnap = comp.audioEngine.getGlobalTransport().getSnapshot();

    ConsoleSystemState curSys {};
    curSys.mode = (comp.activeTab == ActiveTab::Live) ? 1 : 0;
    curSys.sceneIdx = static_cast<uint8_t>(juce::jlimit(0, 4, comp.activeSceneSlot));
    curSys.activeSlot = activeStudioSlot;
    curSys.bpmX10 = static_cast<uint16_t>(juce::jlimit(200, 3000, juce::roundToInt(trSnap.bpm * 10.0)));
    curSys.looperFlags = static_cast<uint8_t>((trSnap.playing ? 0x01 : 0x00) |
                                              (trSnap.recording ? 0x02 : 0x00) |
                                              0x04); // PC connected
    if (comp.sceneSlots[curSys.sceneIdx].isValid && comp.sceneSlots[curSys.sceneIdx].title.isNotEmpty())
        curSys.sceneName = comp.sceneSlots[curSys.sceneIdx].title;
    else
        curSys.sceneName = (curSys.mode == 1) ? ("Scena " + juce::String(curSys.sceneIdx + 1)) : "Studio";

    if (!hasSentInitialSnapshot || curSys != lastSysState)
    {
        transport->sendSystemState(curSys);
        lastSysState = curSys;
    }

    const bool allowContinuous = !hasSentInitialSnapshot || ((nowSec - lastContinuousSyncSec) >= (1.0 / 30.0));
    if (allowContinuous)
    {
        const auto macros = RockPiMacroBridge::collectUnifiedMacros(comp.nodes);
        for (size_t i = 0; i < 3; ++i)
        {
            ConsoleMacroSlot curSlot {};
            curSlot.slot = static_cast<uint8_t>(i);
            if (i < macros.size())
            {
                const auto& m = macros[i];
                curSlot.normVal = static_cast<uint16_t>(juce::jlimit(0, 65535, juce::roundToInt(m.normalizedValue * 65535.0f)));
                curSlot.rgb565 = colourToRgb565(m.colour);
                curSlot.flags = 0x01;
                curSlot.label = m.label;
                curSlot.valText = m.formattedValue;
            }
            else
            {
                curSlot.rgb565 = colourToRgb565(MiMOLookAndFeel::inkMuted);
                curSlot.flags = 0x00;
                curSlot.label = "--";
                curSlot.valText = "";
            }

            if (!hasSentInitialSnapshot || curSlot != lastMacroSlots[i])
            {
                transport->sendMacroSlot(curSlot);
                lastMacroSlots[i] = curSlot;
            }
        }
        lastContinuousSyncSec = nowSec;
    }

    ConsoleLedState curLed {};
    curLed.ledMask = static_cast<uint8_t>((trSnap.recording ? 0x01 : 0x00) | 0x02);
    curLed.blinkMask = trSnap.playing ? 0x02 : 0x00;
    curLed.beatPhase = static_cast<uint8_t>(juce::jmax(0, trSnap.currentBeat - 1) & 0xFF);
    if (!hasSentInitialSnapshot || curLed != lastLedState)
    {
        transport->sendLedSync(curLed);
        lastLedState = curLed;
    }

    if ((nowSec - lastHeartbeatSec) >= 1.0)
    {
        transport->sendHeartbeat(static_cast<uint32_t>(juce::Time::getMillisecondCounter()));
        lastHeartbeatSec = nowSec;
    }

    hasSentInitialSnapshot = true;
}

} // namespace mimo
