#include "AudioStudioModal.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "ThemeManager.h"
#include "../Devices/HardwareManager.h"
#include "../Devices/HardwareWorkers.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include "../Data/LibraryManager.h"
#include <cmath>

namespace mimo
{

namespace
{
struct ModalLayout
{
    juce::Rectangle<float> closeBtn;
    juce::Rectangle<float> tabBtns[3];
    float contentX = 0.0f;
    float contentY = 0.0f;
    float contentW = 0.0f;
};

ModalLayout computeModalLayout(const juce::Rectangle<float>& modal) noexcept
{
    ModalLayout L;
    L.contentX = modal.getX() + 20.0f;
    L.contentW = modal.getWidth() - 40.0f;
    const float headerY = modal.getY() + 14.0f;
    L.closeBtn = { modal.getRight() - 42.0f, headerY, 28.0f, 28.0f };

    const float tabY = headerY + 34.0f;
    const float tabW = (L.contentW - 12.0f) / 3.0f;
    for (int i = 0; i < 3; ++i)
        L.tabBtns[i] = { L.contentX + static_cast<float>(i) * (tabW + 6.0f), tabY, tabW, 30.0f };

    L.contentY = tabY + 40.0f;
    return L;
}

void drawCardRow(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& val, juce::Colour accent)
{
    ui::drawStudioPanel(g, r, 10.0f, accent, 0.10f, accent.withAlpha(0.55f), 1.15f, 0.45f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::bold));
    g.drawText(title, r.reduced(10.0f, 6.0f).withHeight(14.0f).toNearestInt(), juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
    g.drawText(val, r.reduced(10.0f, 6.0f).withTrimmedTop(16.0f).toNearestInt(), juce::Justification::centredLeft, true);
}
} // namespace

juce::Rectangle<float> AudioStudioModal::getModalBounds(int compWidth, int compHeight) noexcept
{
    const float w = juce::jmin(680.0f, static_cast<float>(compWidth) - 48.0f);
    const float h = juce::jmin(560.0f, static_cast<float>(compHeight) - 60.0f);
    return { (static_cast<float>(compWidth) - w) * 0.5f, (static_cast<float>(compHeight) - h) * 0.5f, w, h };
}

void AudioStudioModal::paint(juce::Graphics& g, MainComponent& comp)
{
    g.fillAll(juce::Colours::black.withAlpha(MiMOLookAndFeel::isDarkMode ? 0.58f : 0.36f));

    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    ui::drawStudioPanel(g, modal, 16.0f, MiMOLookAndFeel::familyInput, 0.04f,
                        MiMOLookAndFeel::familyInput.withAlpha(0.70f), 1.6f, 1.4f);

    const auto L = computeModalLayout(modal);
    const float x = L.contentX;
    const float w = L.contentW;
    float y = L.contentY;

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 16.5f, juce::Font::bold));
    g.drawText("IMPOSTAZIONI & STUDIO MASTER", static_cast<int>(x), static_cast<int>(modal.getY() + 16.0f), 360, 24, juce::Justification::centredLeft);

    ui::drawRecessedRail(g, L.closeBtn, 7.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
    g.drawText("X", L.closeBtn.toNearestInt(), juce::Justification::centred);

    // 3 Tab
    const char* tabLabels[3] = { "Ingressi & Audio Master", "Librerie & Plugin", "Studio & Aspetto" };
    const juce::Colour tabCols[3] = { MiMOLookAndFeel::familyInput, MiMOLookAndFeel::familyEffect, MiMOLookAndFeel::familyTempo };
    const int curTab = juce::jlimit(0, 2, comp.settingsModalTab);
    for (int i = 0; i < 3; ++i)
    {
        const bool active = (curTab == i);
        ui::drawStudioPanel(g, L.tabBtns[i], 8.0f, tabCols[i], active ? 0.22f : 0.04f,
                            active ? tabCols[i].withAlpha(0.85f) : MiMOLookAndFeel::borderSubtle, 1.2f, active ? 0.5f : 0.1f);
        g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 11.2f, juce::Font::bold));
        g.drawText(tabLabels[i], L.tabBtns[i].toNearestInt(), juce::Justification::centred);
    }

    if (curTab == 0)
    {
        const auto st = comp.audioEngine.getAudioStudioStatus();
        const float halfW = (w - 8.0f) * 0.5f;

        // Riga 0: Input Master di Default (Microfono + VU Live | Webcam Master)
        const juce::Rectangle<float> micMasterBtn(x, y, halfW, 64.0f);
        const juce::Rectangle<float> camMasterBtn(micMasterBtn.getRight() + 8.0f, y, halfW, 64.0f);

        const bool micOk = (comp.micStateAtomic.load() == static_cast<int>(HwState::Running));
        drawCardRow(g, micMasterBtn, "MICROFONO MASTER DEFAULT (Clic = Scegli)",
                    comp.getMicDeviceLabel(),
                    micOk ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::crayonCherry);

        // Live VU bar dentro la card Microfono Master
        const juce::Rectangle<float> micVuBg(micMasterBtn.getX() + 10.0f, micMasterBtn.getBottom() - 12.0f, micMasterBtn.getWidth() - 20.0f, 6.0f);
        ui::drawRecessedRail(g, micVuBg, 3.0f);
        const float micPk = juce::jlimit(0.0f, 1.0f, comp.realMicLevel.load() * 2.5f);
        if (micPk > 0.01f)
        {
            g.setColour(micPk > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyMix);
            g.fillRoundedRectangle(micVuBg.withWidth(micVuBg.getWidth() * micPk), 3.0f);
        }

        drawCardRow(g, camMasterBtn, "WEBCAM MASTER DEFAULT (Clic = Scegli)",
                    comp.cameraDeviceName.isNotEmpty() ? comp.cameraDeviceName : "Nessuna videocamera",
                    MiMOLookAndFeel::familyInput);
        y += 74.0f;

        // Riga 1: Driver, Sample Rate, Buffer Size
        const float colW = (w - 16.0f) / 3.0f;
        const juce::Rectangle<float> drvBtn(x, y, colW, 50.0f);
        const juce::Rectangle<float> srBtn(drvBtn.getRight() + 8.0f, y, colW, 50.0f);
        const juce::Rectangle<float> bufBtn(srBtn.getRight() + 8.0f, y, colW, 50.0f);
        const double latencyMs = (st.sampleRate > 0.0) ? (static_cast<double>(st.bufferSize) / st.sampleRate * 1000.0) : 5.3;
        drawCardRow(g, drvBtn, "DRIVER AUDIO (Clic = Cambia)", st.deviceTypeName, MiMOLookAndFeel::familyInput);
        drawCardRow(g, srBtn, "SAMPLE RATE (Clic = Cicla)", juce::String(static_cast<int>(st.sampleRate)) + " Hz", MiMOLookAndFeel::familyTempo);
        drawCardRow(g, bufBtn, "BUFFER SIZE (Clic = Cicla)",
                    juce::String(st.bufferSize) + " smp (" + juce::String(latencyMs, 1) + " ms)", MiMOLookAndFeel::familyMix);
        y += 60.0f;

        // Riga 2: Ingressi Multi-Canale + VU Live
        const juce::Rectangle<float> inBox(x, y, w, 94.0f);
        ui::drawRecessedRail(g, inBox, 11.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.2f, juce::Font::bold));
        g.drawText("INGRESSI MULTI-CANALE (" + juce::String(st.activeInputChannels) + " IN attivi)",
                   static_cast<int>(inBox.getX() + 12.0f), static_cast<int>(inBox.getY() + 8.0f), 280, 18, juce::Justification::centredLeft);

        const juce::Rectangle<float> ioToggleBtn(inBox.getRight() - 196.0f, inBox.getY() + 6.0f, 184.0f, 22.0f);
        ui::drawStudioPanel(g, ioToggleBtn, 6.5f, MiMOLookAndFeel::familyInput, 0.16f, MiMOLookAndFeel::familyInput.withAlpha(0.75f), 1.1f, 0.3f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::bold));
        g.drawText(st.activeOutputChannels >= 4 ? "Modalita 4 IN / 4 OUT (Attiva)" : "Attiva 4 IN / 4 OUT Studio",
                   ioToggleBtn.toNearestInt(), juce::Justification::centred);

        const char* inNames[4] = { "In 1: Voce (Mic)", "In 2: Chitarra / Hi-Z", "In 3: Synth L", "In 4: Synth R" };
        const float chW = (w - 48.0f) / 4.0f;
        for (int ch = 0; ch < 4; ++ch)
        {
            const juce::Rectangle<float> cr(inBox.getX() + 12.0f + static_cast<float>(ch) * (chW + 8.0f),
                                            inBox.getY() + 34.0f, chW, 48.0f);
            const bool enabled = (ch < st.activeInputChannels);
            ui::drawStudioPanel(g, cr, 8.0f, enabled ? MiMOLookAndFeel::familyMix : juce::Colours::transparentBlack,
                                enabled ? 0.08f : 0.0f,
                                enabled ? MiMOLookAndFeel::familyMix.withAlpha(0.45f) : MiMOLookAndFeel::borderSubtle, 1.0f, 0.25f);
            g.setColour(enabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::bold));
            g.drawText(inNames[ch], cr.reduced(6.0f, 4.0f).withHeight(18.0f).toNearestInt(), juce::Justification::centredLeft, true);

            const juce::Rectangle<float> meterBg(cr.getX() + 6.0f, cr.getBottom() - 12.0f, cr.getWidth() - 12.0f, 5.0f);
            ui::drawRecessedRail(g, meterBg, 2.5f);
            const float pk = juce::jlimit(0.0f, 1.0f, st.inputPeaks[static_cast<size_t>(ch)] * 2.5f);
            if (pk > 0.01f)
            {
                g.setColour(pk > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyMix);
                g.fillRoundedRectangle(meterBg.withWidth(meterBg.getWidth() * pk), 2.5f);
            }
        }
        y += 104.0f;

        // Riga 3: Cue & PDC
        const juce::Rectangle<float> cueBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> pdcBtn(cueBtn.getRight() + 8.0f, y, halfW, 54.0f);
        drawCardRow(g, cueBtn, "USCITE SEPARATE (Main 1-2 + Cuffie Cue 3-4)",
                    st.cueOutputEnabled ? (st.activeOutputChannels >= 4 ? "Cue 3-4: ATTIVO" : "Cue 3-4: ATTIVO (Fallback 1-2)") : "Cue 3-4: DISATTIVO",
                    st.cueOutputEnabled ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::familyInput);
        const double pdcMs = (st.sampleRate > 0.0) ? (static_cast<double>(st.totalPdcSamples) / st.sampleRate * 1000.0) : 0.0;
        drawCardRow(g, pdcBtn, "COMPENSAZIONE LATENZA (PDC - VST3 & IR)",
                    (st.pdcEnabled ? "PDC ON: " : "PDC OFF: ") + juce::String(st.totalPdcSamples) + " smp (" + juce::String(pdcMs, 1) + " ms)",
                    st.pdcEnabled ? MiMOLookAndFeel::familyEffect : MiMOLookAndFeel::inkMuted);
        y += 64.0f;

        // Riga 4: CPU DSP % & XRuns
        const juce::Rectangle<float> cpuBox(x, y, w, 58.0f);
        ui::drawRecessedRail(g, cpuBox, 11.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText("CPU DSP AUDIO: " + juce::String(st.cpuUsagePercent, 1) + "%   |   XRuns: " + juce::String(st.xrunCount),
                   static_cast<int>(cpuBox.getX() + 12.0f), static_cast<int>(cpuBox.getY() + 8.0f), 380, 18, juce::Justification::centredLeft);

        const juce::Rectangle<float> resetXrunBtn(cpuBox.getRight() - 122.0f, cpuBox.getY() + 6.0f, 110.0f, 22.0f);
        ui::drawStudioPanel(g, resetXrunBtn, 6.0f, MiMOLookAndFeel::familyTempo, 0.14f, MiMOLookAndFeel::familyTempo.withAlpha(0.6f), 1.0f, 0.25f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::bold));
        g.drawText("Azzera XRuns", resetXrunBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> cpuTrack(cpuBox.getX() + 12.0f, cpuBox.getY() + 34.0f, cpuBox.getWidth() - 24.0f, 11.0f);
        ui::drawRecessedRail(g, cpuTrack, 5.5f);
        const float cpuNorm = juce::jlimit(0.0f, 1.0f, st.cpuUsagePercent / 100.0f);
        if (cpuNorm > 0.005f)
        {
            g.setColour(st.cpuUsagePercent > 75.0f ? MiMOLookAndFeel::crayonCherry
                                                   : (st.cpuUsagePercent > 45.0f ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::familyMix));
            g.fillRoundedRectangle(cpuTrack.withWidth(cpuTrack.getWidth() * cpuNorm), 5.5f);
        }
    }
    else if (curTab == 1)
    {
        auto& host = mimo::dsp::PluginHostManager::instance();
        const float halfW = (w - 8.0f) * 0.5f;

        const juce::Rectangle<float> libMgrBtn(x, y, halfW, 64.0f);
        const juce::Rectangle<float> vstAddBtn(libMgrBtn.getRight() + 8.0f, y, halfW, 64.0f);
        drawCardRow(g, libMgrBtn, "LIBRERIE & CARTELLE GLOBALI", "Apri Gestore Cartelle (Samples / SF2 / IR)", MiMOLookAndFeel::familyInstrument);
        drawCardRow(g, vstAddBtn, "PERCORSI PLUGIN VST3 / CLAP", "+ Aggiungi Cartella VST3", MiMOLookAndFeel::familyEffect);
        y += 76.0f;

        const juce::Rectangle<float> scanBtn(x, y, halfW, 46.0f);
        const juce::Rectangle<float> mktBtn(scanBtn.getRight() + 8.0f, y, halfW, 46.0f);
        drawCardRow(g, scanBtn, "SCANSIONE PLUGIN", host.isScanning() ? "Scansione in corso... (Clic = Stop)" : "Riscansiona VST3 / CLAP ora", MiMOLookAndFeel::familyMix);
        drawCardRow(g, mktBtn, "COMMUNITY MARKETPLACE", "Esplora Plugin & Moduli Open-Source", MiMOLookAndFeel::familyTempo);
        y += 58.0f;

        const juce::Rectangle<float> pathsBox(x, y, w, 250.0f);
        ui::drawRecessedRail(g, pathsBox, 11.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
        g.drawText("Cartelle VST3 Configurate:", static_cast<int>(x + 12.0f), static_cast<int>(y + 10.0f), 300, 18, juce::Justification::centredLeft);

        const auto dirs = host.getSearchPaths();
        float py = y + 34.0f;
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        g.setColour(MiMOLookAndFeel::inkMuted);
        if (dirs.isEmpty())
            g.drawText("Nessuna cartella VST3 aggiunta.", static_cast<int>(x + 14.0f), static_cast<int>(py), static_cast<int>(w - 28.0f), 20, juce::Justification::centredLeft);
        else
        {
            for (const auto& d : dirs)
            {
                if (py > pathsBox.getBottom() - 22.0f) break;
                g.drawText("• " + d, static_cast<int>(x + 14.0f), static_cast<int>(py), static_cast<int>(w - 28.0f), 20, juce::Justification::centredLeft, true);
                py += 22.0f;
            }
        }
    }
    else // Tab 2: Studio & Aspetto
    {
        const float halfW = (w - 8.0f) * 0.5f;
        const juce::Rectangle<float> themeBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> volBtn(themeBtn.getRight() + 8.0f, y, halfW, 60.0f);
        drawCardRow(g, themeBtn, "TEMA INTERFACCIA", MiMOLookAndFeel::isDarkMode ? "Tema Scuro Studio (Clic = Chiaro)" : "Tema Chiaro Carta (Clic = Scuro)", MiMOLookAndFeel::familyTempo);
        drawCardRow(g, volBtn, "VOLUME MASTER APP (Clic = Cicla)", juce::String(juce::roundToInt(comp.appMasterVolume.load() * 100.0f)) + " %", MiMOLookAndFeel::familyMix);
        y += 72.0f;

        const juce::Rectangle<float> qwertyBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> audBtn(qwertyBtn.getRight() + 8.0f, y, halfW, 56.0f);
        drawCardRow(g, qwertyBtn, "TASTIERA MUSICALE QWERTY (Ctrl+K)",
                    comp.qwertyKeyboardEnabled ? ("ATTIVA (Ottava C" + juce::String(comp.qwertyOctave) + ")") : "DISATTIVA (Clicca o Ctrl+K)",
                    comp.qwertyKeyboardEnabled ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::inkMuted);
        drawCardRow(g, audBtn, "PRE-ASCOLTO RAPIDO SIDEBAR",
                    comp.sidebarAuditionEnabled ? "ATTIVO (Clic su Preset/Sample suona)" : "DISATTIVO",
                    comp.sidebarAuditionEnabled ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::inkMuted);
        y += 68.0f;

        const juce::Rectangle<float> scBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> legBtn(scBtn.getRight() + 8.0f, y, halfW, 54.0f);
        drawCardRow(g, scBtn, "SCORCIATOIE TASTIERA", "Apri Guida Scorciatoie", MiMOLookAndFeel::familyInput);
        drawCardRow(g, legBtn, "LEGENDA COLORI & PIN", "Apri Legenda 6 Famiglie (Tasto L)", MiMOLookAndFeel::familyEffect);
        y += 72.0f;

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        g.drawText("Precisione Studio: Shift+Drag = micro-regolazione | Doppio Clic = reset",
                   static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), 20, juce::Justification::centred, true);
    }
}

bool AudioStudioModal::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    if (!modal.contains(pt))
    {
        comp.audioStudioModalOpen = false;
        HardwareManager::updateHardwareDeviceStates(comp);
        comp.repaint();
        return true;
    }

    const auto L = computeModalLayout(modal);
    if (L.closeBtn.contains(pt))
    {
        comp.audioStudioModalOpen = false;
        HardwareManager::updateHardwareDeviceStates(comp);
        comp.repaint();
        return true;
    }

    for (int i = 0; i < 3; ++i)
    {
        if (L.tabBtns[i].contains(pt))
        {
            comp.settingsModalTab = i;
            comp.repaint();
            return true;
        }
    }

    const float x = L.contentX;
    const float w = L.contentW;
    float y = L.contentY;
    const int curTab = juce::jlimit(0, 2, comp.settingsModalTab);

    if (curTab == 0)
    {
        const float halfW = (w - 8.0f) * 0.5f;
        const juce::Rectangle<float> micMasterBtn(x, y, halfW, 64.0f);
        const juce::Rectangle<float> camMasterBtn(micMasterBtn.getRight() + 8.0f, y, halfW, 64.0f);

        if (micMasterBtn.contains(pt))
        {
            juce::StringArray mics;
            {
                const juce::ScopedLock sl(comp.micInfoLock);
                mics = comp.micDeviceList;
            }
            if (mics.isEmpty())
            {
                HardwareManager::cycleMicDevice(comp);
                return true;
            }
            juce::PopupMenu menu;
            const int curIdx = comp.micDeviceIndex.load();
            for (int i = 0; i < mics.size(); ++i)
                menu.addItem(i + 1, mics[i], true, i == curIdx);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp), [&comp, mics](int res)
            {
                if (res >= 1 && res <= mics.size())
                {
                    const int idx = res - 1;
                    comp.micDeviceIndex.store(idx);
                    {
                        const juce::ScopedLock sl(comp.micInfoLock);
                        comp.micDeviceName = mics[idx];
                    }
                    if (comp.micWorker != nullptr)
                        comp.micWorker->requestReopen();
                    comp.saveSettings();
                    comp.repaint();
                }
            });
            return true;
        }

        if (camMasterBtn.contains(pt))
        {
            const auto cams = juce::CameraDevice::getAvailableDevices();
            if (!cams.isEmpty())
            {
                juce::PopupMenu menu;
                for (int i = 0; i < cams.size(); ++i)
                    menu.addItem(i + 1, cams[i], true, cams[i] == comp.cameraDeviceName);
                menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&comp), [&comp, cams](int res)
                {
                    if (res >= 1 && res <= cams.size())
                    {
                        comp.cameraDeviceIndex.store(res - 1);
                        comp.cameraDeviceName = cams[res - 1];
                        if (comp.cameraWorker != nullptr)
                            comp.cameraWorker->requestReopen();
                        comp.saveSettings();
                        comp.repaint();
                    }
                });
            }
            return true;
        }

        y += 74.0f;
        const float colW = (w - 16.0f) / 3.0f;
        const juce::Rectangle<float> drvBtn(x, y, colW, 50.0f);
        const juce::Rectangle<float> srBtn(drvBtn.getRight() + 8.0f, y, colW, 50.0f);
        const juce::Rectangle<float> bufBtn(srBtn.getRight() + 8.0f, y, colW, 50.0f);
        if (drvBtn.contains(pt)) { comp.audioEngine.cycleAudioDeviceType(); comp.repaint(); return true; }
        if (srBtn.contains(pt))  { comp.audioEngine.cycleSampleRate(); comp.repaint(); return true; }
        if (bufBtn.contains(pt)) { comp.audioEngine.cycleBufferSize(); comp.repaint(); return true; }

        y += 60.0f;
        const juce::Rectangle<float> inBox(x, y, w, 94.0f);
        const juce::Rectangle<float> ioToggleBtn(inBox.getRight() - 196.0f, inBox.getY() + 6.0f, 184.0f, 22.0f);
        if (ioToggleBtn.contains(pt)) { comp.audioEngine.toggleMultiChannelStudioIo(); comp.repaint(); return true; }

        y += 104.0f;
        const juce::Rectangle<float> cueBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> pdcBtn(cueBtn.getRight() + 8.0f, y, halfW, 54.0f);
        if (cueBtn.contains(pt))
        {
            const auto st = comp.audioEngine.getAudioStudioStatus();
            comp.audioEngine.setCueOutputEnabled(!st.cueOutputEnabled);
            comp.repaint();
            return true;
        }
        if (pdcBtn.contains(pt))
        {
            const auto st = comp.audioEngine.getAudioStudioStatus();
            comp.audioEngine.setPdcEnabled(!st.pdcEnabled);
            comp.repaint();
            return true;
        }

        y += 64.0f;
        const juce::Rectangle<float> cpuBox(x, y, w, 58.0f);
        const juce::Rectangle<float> resetXrunBtn(cpuBox.getRight() - 122.0f, cpuBox.getY() + 6.0f, 110.0f, 22.0f);
        if (resetXrunBtn.contains(pt)) { comp.audioEngine.resetXRunCounter(); comp.repaint(); return true; }
    }
    else if (curTab == 1)
    {
        const float halfW = (w - 8.0f) * 0.5f;
        const juce::Rectangle<float> libMgrBtn(x, y, halfW, 64.0f);
        const juce::Rectangle<float> vstAddBtn(libMgrBtn.getRight() + 8.0f, y, halfW, 64.0f);
        if (libMgrBtn.contains(pt)) { comp.audioStudioModalOpen = false; comp.libraryModalOpen = true; comp.repaint(); return true; }
        if (vstAddBtn.contains(pt))
        {
            comp.settingsFolderChooser = std::make_unique<juce::FileChooser>(
                "Seleziona cartella plugin VST3",
                juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("VST3"));
            comp.settingsFolderChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [&comp](const juce::FileChooser& chooser)
                {
                    const auto dir = chooser.getResult();
                    comp.settingsFolderChooser.reset();
                    if (dir.isDirectory())
                    {
                        auto& host = mimo::dsp::PluginHostManager::instance();
                        host.addSearchPath(dir);
                        host.startBackgroundScan(false);
                        comp.repaint();
                    }
                });
            return true;
        }

        y += 76.0f;
        const juce::Rectangle<float> scanBtn(x, y, halfW, 46.0f);
        const juce::Rectangle<float> mktBtn(scanBtn.getRight() + 8.0f, y, halfW, 46.0f);
        if (scanBtn.contains(pt))
        {
            auto& host = mimo::dsp::PluginHostManager::instance();
            if (host.isScanning()) host.cancelScan();
            else host.startBackgroundScan(false);
            comp.repaint();
            return true;
        }
        if (mktBtn.contains(pt))
        {
            comp.audioStudioModalOpen = false;
            comp.activeTab = ActiveTab::Community;
            comp.communityState.filter = mimo::data::CommunityFilterKind::Vst3;
            comp.communityState.listScrollY = 0.0f;
            comp.repaint();
            return true;
        }
    }
    else
    {
        const float halfW = (w - 8.0f) * 0.5f;
        const juce::Rectangle<float> themeBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> volBtn(themeBtn.getRight() + 8.0f, y, halfW, 60.0f);
        if (themeBtn.contains(pt))
        {
            comp.toggleDarkMode();
            comp.saveSettings();
            comp.repaint();
            return true;
        }
        if (volBtn.contains(pt))
        {
            const float cur = comp.appMasterVolume.load();
            const float next = (cur < 0.7f) ? 1.0f : ((cur < 1.25f) ? 1.5f : 0.5f);
            comp.setAppMasterVolume(next);
            comp.saveSettings();
            comp.repaint();
            return true;
        }

        y += 72.0f;
        const juce::Rectangle<float> qwertyBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> audBtn(qwertyBtn.getRight() + 8.0f, y, halfW, 56.0f);
        if (qwertyBtn.contains(pt)) { comp.qwertyKeyboardEnabled = !comp.qwertyKeyboardEnabled; comp.repaint(); return true; }
        if (audBtn.contains(pt))    { comp.sidebarAuditionEnabled = !comp.sidebarAuditionEnabled; comp.repaint(); return true; }

        y += 68.0f;
        const juce::Rectangle<float> scBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> legBtn(scBtn.getRight() + 8.0f, y, halfW, 54.0f);
        if (scBtn.contains(pt))  { comp.audioStudioModalOpen = false; comp.shortcutsModalOpen = true; comp.repaint(); return true; }
        if (legBtn.contains(pt)) { comp.audioStudioModalOpen = false; comp.colorLegendModalOpen = true; comp.repaint(); return true; }
    }

    return true;
}

} // namespace mimo
