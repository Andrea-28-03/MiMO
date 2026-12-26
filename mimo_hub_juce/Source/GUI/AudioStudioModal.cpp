#include "AudioStudioModal.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "ThemeManager.h"
#include "QwertyKeyboardController.h"
#include "ManifestoPosterView.h"
#include "BadgeShowcaseOverlay.h"
#include "OnboardingController.h"
#include "../Devices/HardwareManager.h"
#include "../Devices/HardwareWorkers.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include "../Data/LibraryManager.h"
#include <cmath>

namespace mimo
{

namespace
{
constexpr int kNumCategories = 5;

struct ModalLayout
{
    juce::Rectangle<float> closeBtn;
    juce::Rectangle<float> navBtns[kNumCategories];
    juce::Rectangle<float> navRail;
    float contentX = 0.0f;
    float contentY = 0.0f;
    float contentW = 0.0f;
    float contentBottom = 0.0f;
};

ModalLayout computeModalLayout(const juce::Rectangle<float>& modal) noexcept
{
    ModalLayout L;
    const float pad = 18.0f;
    const float headerH = 54.0f;
    L.closeBtn = { modal.getRight() - 42.0f, modal.getY() + 14.0f, 28.0f, 28.0f };

    const float bodyTop = modal.getY() + headerH + 8.0f;
    const float bodyH = modal.getBottom() - bodyTop - pad;
    const float navW = 168.0f;

    L.navRail = { modal.getX() + pad, bodyTop, navW, bodyH };
    for (int i = 0; i < kNumCategories; ++i)
        L.navBtns[i] = { L.navRail.getX() + 6.0f, L.navRail.getY() + 8.0f + static_cast<float>(i) * 48.0f, navW - 12.0f, 42.0f };

    L.contentX = L.navRail.getRight() + 14.0f;
    L.contentY = bodyTop;
    L.contentW = modal.getRight() - pad - L.contentX;
    L.contentBottom = modal.getBottom() - pad;
    return L;
}

void drawSectionHeader(juce::Graphics& g, float x, float y, float w, const juce::String& title)
{
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 9.6f, juce::Font::bold));
    g.drawText(title, static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), 14, juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.75f));
    g.drawLine(x, y + 15.0f, x + w, y + 15.0f, 1.0f);
}

void drawCardRow(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title,
                 const juce::String& val, juce::Colour accent, bool hovered = false)
{
    const float fillAlpha = hovered ? 0.17f : 0.10f;
    const float borderAlpha = hovered ? 0.90f : 0.55f;
    ui::drawStudioPanel(g, r, 10.0f, accent, fillAlpha, accent.withAlpha(borderAlpha), hovered ? 1.5f : 1.15f, 0.45f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 9.5f, juce::Font::bold));
    g.drawText(title, r.reduced(10.0f, 6.0f).withHeight(14.0f).toNearestInt(), juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.8f, juce::Font::bold));
    g.drawText(val, r.reduced(10.0f, 6.0f).withTrimmedTop(16.0f).toNearestInt(), juce::Justification::centredLeft, true);
}

void drawSegmentedRow(juce::Graphics& g, juce::Rectangle<float> box, const juce::String& label,
                      const char* const* options, int count, int activeIdx, juce::Colour accent,
                      const juce::Point<float>& mousePos)
{
    ui::drawRecessedRail(g, box, 10.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 9.6f, juce::Font::bold));
    g.drawText(label, static_cast<int>(box.getX() + 10.0f), static_cast<int>(box.getY() + 6.0f),
               static_cast<int>(box.getWidth() - 20.0f), 14, juce::Justification::centredLeft, true);

    const float gap = 6.0f;
    const float btnW = (box.getWidth() - 20.0f - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    const float btnY = box.getY() + 24.0f;
    const float btnH = box.getHeight() - 32.0f;
    for (int i = 0; i < count; ++i)
    {
        const juce::Rectangle<float> br(box.getX() + 10.0f + static_cast<float>(i) * (btnW + gap), btnY, btnW, btnH);
        const bool sel = (i == activeIdx);
        const bool hov = br.contains(mousePos);
        ui::drawStudioPanel(g, br, 7.0f, sel ? accent : MiMOLookAndFeel::paperCard,
                            sel ? 0.24f : (hov ? 0.12f : 0.04f),
                            sel ? accent.withAlpha(0.90f) : (hov ? accent.withAlpha(0.50f) : MiMOLookAndFeel::borderSubtle),
                            sel ? 1.4f : 1.0f, sel ? 0.35f : 0.1f);
        g.setColour(sel ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.4f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(juce::String::fromUTF8(options[i]), br.toNearestInt(), juce::Justification::centred, true);
    }
}

void showAnchoredMenu(MainComponent& comp, juce::PopupMenu& menu, juce::Rectangle<float> anchor, std::function<void(int)> callback)
{
    const auto screenArea = comp.localAreaToGlobal(anchor.toNearestInt());
    menu.showMenuAsync(juce::PopupMenu::Options()
                           .withTargetComponent(&comp)
                           .withTargetScreenArea(screenArea),
                       std::move(callback));
}

juce::Rectangle<float> getVolumeSliderTrackBounds(const ModalLayout& L, float y) noexcept
{
    return { L.contentX + 12.0f, y + 32.0f, L.contentW - 24.0f, 14.0f };
}

void getVolumePresetBounds(const ModalLayout& L, float y, juce::Rectangle<float> out[4]) noexcept
{
    const float gap = 8.0f;
    const float btnW = (L.contentW - 24.0f - gap * 3.0f) / 4.0f;
    const float btnY = y + 54.0f;
    for (int i = 0; i < 4; ++i)
        out[i] = { L.contentX + 12.0f + static_cast<float>(i) * (btnW + gap), btnY, btnW, 24.0f };
}

} // namespace

juce::Rectangle<float> AudioStudioModal::getModalBounds(int compWidth, int compHeight) noexcept
{
    const float w = juce::jmin(760.0f, static_cast<float>(compWidth) - 40.0f);
    const float h = juce::jmin(560.0f, static_cast<float>(compHeight) - 52.0f);
    return { (static_cast<float>(compWidth) - w) * 0.5f, (static_cast<float>(compHeight) - h) * 0.5f, w, h };
}

void AudioStudioModal::paint(juce::Graphics& g, MainComponent& comp)
{
    g.fillAll(juce::Colours::black.withAlpha(MiMOLookAndFeel::isDarkMode ? 0.58f : 0.36f));

    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    ui::drawStudioPanel(g, modal, 16.0f, MiMOLookAndFeel::familyInput, 0.04f,
                        MiMOLookAndFeel::familyInput.withAlpha(0.70f), 1.6f, 1.4f);

    const auto L = computeModalLayout(modal);
    const auto& mouse = comp.settingsMousePos;

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 16.5f, juce::Font::bold));
    g.drawText("IMPOSTAZIONI & STUDIO MASTER", static_cast<int>(modal.getX() + 20.0f), static_cast<int>(modal.getY() + 12.0f),
               380, 22, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
    g.drawText("Configura audio, webcam, librerie, aspetto e strumenti di sistema  |  Esc per chiudere",
               static_cast<int>(modal.getX() + 20.0f), static_cast<int>(modal.getY() + 33.0f),
               static_cast<int>(modal.getWidth() - 80.0f), 16, juce::Justification::centredLeft, true);

    const bool closeHov = L.closeBtn.contains(mouse);
    ui::drawStudioPanel(g, L.closeBtn, 7.0f, closeHov ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperCard,
                        closeHov ? 0.25f : 0.05f,
                        closeHov ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::borderSubtle, 1.1f, 0.2f);
    g.setColour(closeHov ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
    g.drawText("X", L.closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawLine(modal.getX() + 18.0f, modal.getY() + 54.0f, modal.getRight() - 18.0f, modal.getY() + 54.0f, 1.2f);

    // Sidebar laterale Categorie
    ui::drawRecessedRail(g, L.navRail, 12.0f);
    const char* catNames[kNumCategories] = {
        "Audio & Motore",
        "Dispositivi & Cam",
        "Librerie & Plugin",
        "Aspetto & Design",
        "Aiuto & Sistema"
    };
    const juce::Colour catCols[kNumCategories] = {
        MiMOLookAndFeel::familyInput,
        MiMOLookAndFeel::familyMix,
        MiMOLookAndFeel::familyEffect,
        MiMOLookAndFeel::familyTempo,
        MiMOLookAndFeel::familyInstrument
    };

    const int curTab = juce::jlimit(0, kNumCategories - 1, comp.settingsModalTab);
    for (int i = 0; i < kNumCategories; ++i)
    {
        const bool active = (curTab == i);
        const bool hov = L.navBtns[i].contains(mouse);
        ui::drawStudioPanel(g, L.navBtns[i], 9.0f, catCols[i],
                            active ? 0.22f : (hov ? 0.11f : 0.02f),
                            active ? catCols[i].withAlpha(0.85f) : (hov ? catCols[i].withAlpha(0.45f) : juce::Colours::transparentBlack),
                            active ? 1.3f : 1.0f, active ? 0.35f : 0.0f);
        if (active)
        {
            g.setColour(catCols[i]);
            g.fillRoundedRectangle(L.navBtns[i].getX() + 4.0f, L.navBtns[i].getY() + 9.0f, 4.0f, L.navBtns[i].getHeight() - 18.0f, 2.0f);
        }
        g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 11.2f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(catNames[i], L.navBtns[i].reduced(14.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    const float x = L.contentX;
    const float w = L.contentW;
    float y = L.contentY;
    const float halfW = (w - 8.0f) * 0.5f;

    if (curTab == 0)
    {
        const auto st = comp.audioEngine.getAudioStudioStatus();
        drawSectionHeader(g, x, y, w, "DISPOSITIVI MASTER");
        y += 20.0f;

        const juce::Rectangle<float> micMasterBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> camMasterBtn(micMasterBtn.getRight() + 8.0f, y, halfW, 60.0f);
        const bool micOk = (comp.micStateAtomic.load() == static_cast<int>(HwState::Running));
        drawCardRow(g, micMasterBtn, "MICROFONO MASTER (Clic = Scegli)", comp.getMicDeviceLabel(),
                    micOk ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::crayonCherry, micMasterBtn.contains(mouse));

        const juce::Rectangle<float> micVuBg(micMasterBtn.getX() + 10.0f, micMasterBtn.getBottom() - 10.0f, micMasterBtn.getWidth() - 20.0f, 5.0f);
        ui::drawRecessedRail(g, micVuBg, 2.5f);
        const float micPk = juce::jlimit(0.0f, 1.0f, comp.realMicLevel.load() * 2.5f);
        if (micPk > 0.01f)
        {
            g.setColour(micPk > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyMix);
            g.fillRoundedRectangle(micVuBg.withWidth(micVuBg.getWidth() * micPk), 2.5f);
        }

        drawCardRow(g, camMasterBtn, "WEBCAM MASTER (Clic = Scegli)",
                    comp.cameraDeviceName.isNotEmpty() ? comp.cameraDeviceName : "Nessuna videocamera",
                    MiMOLookAndFeel::familyInput, camMasterBtn.contains(mouse));
        y += 68.0f;

        drawSectionHeader(g, x, y, w, "DRIVER AUDIO & LATENZA");
        y += 20.0f;

        const float colW = (w - 16.0f) / 3.0f;
        const juce::Rectangle<float> drvBtn(x, y, colW, 50.0f);
        const juce::Rectangle<float> srBtn(drvBtn.getRight() + 8.0f, y, colW, 50.0f);
        const juce::Rectangle<float> bufBtn(srBtn.getRight() + 8.0f, y, colW, 50.0f);
        const double latencyMs = (st.sampleRate > 0.0) ? (static_cast<double>(st.bufferSize) / st.sampleRate * 1000.0) : 5.3;
        drawCardRow(g, drvBtn, "DRIVER (Menu)", st.deviceTypeName, MiMOLookAndFeel::familyInput, drvBtn.contains(mouse));
        drawCardRow(g, srBtn, "SAMPLE RATE (Menu)", juce::String(static_cast<int>(st.sampleRate)) + " Hz", MiMOLookAndFeel::familyTempo, srBtn.contains(mouse));
        drawCardRow(g, bufBtn, "BUFFER (Menu)", juce::String(st.bufferSize) + " (" + juce::String(latencyMs, 1) + " ms)", MiMOLookAndFeel::familyMix, bufBtn.contains(mouse));
        y += 58.0f;

        drawSectionHeader(g, x, y, w, "ROUTING, USCITE & CPU DSP");
        y += 20.0f;

        const juce::Rectangle<float> inBox(x, y, w, 90.0f);
        ui::drawRecessedRail(g, inBox, 11.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.8f, juce::Font::bold));
        g.drawText("INGRESSI MULTI-CANALE (" + juce::String(st.activeInputChannels) + " IN attivi)",
                   static_cast<int>(inBox.getX() + 12.0f), static_cast<int>(inBox.getY() + 7.0f), 250, 18, juce::Justification::centredLeft);

        const juce::Rectangle<float> ioToggleBtn(inBox.getRight() - 188.0f, inBox.getY() + 6.0f, 176.0f, 22.0f);
        ui::drawStudioPanel(g, ioToggleBtn, 6.5f, MiMOLookAndFeel::familyInput, ioToggleBtn.contains(mouse) ? 0.24f : 0.14f,
                            MiMOLookAndFeel::familyInput.withAlpha(0.75f), 1.1f, 0.3f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 9.6f, juce::Font::bold));
        g.drawText(st.activeOutputChannels >= 4 ? "Modalita 4 IN / 4 OUT (Attiva)" : "Attiva 4 IN / 4 OUT Studio",
                   ioToggleBtn.toNearestInt(), juce::Justification::centred);

        const char* inNames[4] = { "In 1: Voce", "In 2: Hi-Z", "In 3: Synth L", "In 4: Synth R" };
        const float chW = (w - 48.0f) / 4.0f;
        for (int ch = 0; ch < 4; ++ch)
        {
            const juce::Rectangle<float> cr(inBox.getX() + 12.0f + static_cast<float>(ch) * (chW + 8.0f),
                                            inBox.getY() + 33.0f, chW, 46.0f);
            const bool enabled = (ch < st.activeInputChannels);
            ui::drawStudioPanel(g, cr, 8.0f, enabled ? MiMOLookAndFeel::familyMix : juce::Colours::transparentBlack,
                                enabled ? 0.08f : 0.0f,
                                enabled ? MiMOLookAndFeel::familyMix.withAlpha(0.45f) : MiMOLookAndFeel::borderSubtle, 1.0f, 0.25f);
            g.setColour(enabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 9.5f, juce::Font::bold));
            g.drawText(inNames[ch], cr.reduced(6.0f, 4.0f).withHeight(18.0f).toNearestInt(), juce::Justification::centredLeft, true);

            const juce::Rectangle<float> meterBg(cr.getX() + 6.0f, cr.getBottom() - 11.0f, cr.getWidth() - 12.0f, 5.0f);
            ui::drawRecessedRail(g, meterBg, 2.5f);
            const float pk = juce::jlimit(0.0f, 1.0f, st.inputPeaks[static_cast<size_t>(ch)] * 2.5f);
            if (pk > 0.01f)
            {
                g.setColour(pk > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyMix);
                g.fillRoundedRectangle(meterBg.withWidth(meterBg.getWidth() * pk), 2.5f);
            }
        }
        y += 98.0f;

        const juce::Rectangle<float> cueBtn(x, y, halfW, 52.0f);
        const juce::Rectangle<float> pdcBtn(cueBtn.getRight() + 8.0f, y, halfW, 52.0f);
        drawCardRow(g, cueBtn, "USCITE SEPARATE (Main 1-2 + Cue 3-4)",
                    st.cueOutputEnabled ? (st.activeOutputChannels >= 4 ? "Cue 3-4: ATTIVO" : "Cue 3-4: ATTIVO (Fallback 1-2)") : "Cue 3-4: DISATTIVO",
                    st.cueOutputEnabled ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::familyInput, cueBtn.contains(mouse));
        const double pdcMs = (st.sampleRate > 0.0) ? (static_cast<double>(st.totalPdcSamples) / st.sampleRate * 1000.0) : 0.0;
        drawCardRow(g, pdcBtn, "COMPENSAZIONE LATENZA (PDC)",
                    (st.pdcEnabled ? "PDC ON: " : "PDC OFF: ") + juce::String(st.totalPdcSamples) + " smp (" + juce::String(pdcMs, 1) + " ms)",
                    st.pdcEnabled ? MiMOLookAndFeel::familyEffect : MiMOLookAndFeel::inkMuted, pdcBtn.contains(mouse));
        y += 60.0f;

        const juce::Rectangle<float> cpuBox(x, y, w, 54.0f);
        ui::drawRecessedRail(g, cpuBox, 11.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.8f, juce::Font::bold));
        g.drawText("CPU DSP AUDIO: " + juce::String(st.cpuUsagePercent, 1) + "%   |   XRuns: " + juce::String(st.xrunCount),
                   static_cast<int>(cpuBox.getX() + 12.0f), static_cast<int>(cpuBox.getY() + 7.0f), 320, 18, juce::Justification::centredLeft);

        const juce::Rectangle<float> resetXrunBtn(cpuBox.getRight() - 118.0f, cpuBox.getY() + 6.0f, 106.0f, 22.0f);
        ui::drawStudioPanel(g, resetXrunBtn, 6.0f, MiMOLookAndFeel::familyTempo, resetXrunBtn.contains(mouse) ? 0.24f : 0.14f,
                            MiMOLookAndFeel::familyTempo.withAlpha(0.6f), 1.0f, 0.25f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 9.6f, juce::Font::bold));
        g.drawText("Azzera XRuns", resetXrunBtn.toNearestInt(), juce::Justification::centred);

        const juce::Rectangle<float> cpuTrack(cpuBox.getX() + 12.0f, cpuBox.getY() + 33.0f, cpuBox.getWidth() - 24.0f, 10.0f);
        ui::drawRecessedRail(g, cpuTrack, 5.0f);
        const float cpuNorm = juce::jlimit(0.0f, 1.0f, st.cpuUsagePercent / 100.0f);
        if (cpuNorm > 0.005f)
        {
            g.setColour(st.cpuUsagePercent > 75.0f ? MiMOLookAndFeel::crayonCherry
                                                   : (st.cpuUsagePercent > 45.0f ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::familyMix));
            g.fillRoundedRectangle(cpuTrack.withWidth(cpuTrack.getWidth() * cpuNorm), 5.0f);
        }
    }
    else if (curTab == 1)
    {
        drawSectionHeader(g, x, y, w, "WEBCAM & INQUADRATURA");
        y += 20.0f;

        const juce::Rectangle<float> camMasterBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> fovBtn(camMasterBtn.getRight() + 8.0f, y, halfW, 60.0f);
        drawCardRow(g, camMasterBtn, "WEBCAM MASTER (Menu)",
                    comp.cameraDeviceName.isNotEmpty() ? comp.cameraDeviceName : "Nessuna videocamera",
                    MiMOLookAndFeel::familyMix, camMasterBtn.contains(mouse));

        static const char* kFovLabels[4] = { "Auto Intera (FOV Max)", "4:3 Alta (Corpo)", "16:9 Wide", "Verticale 9:16" };
        drawCardRow(g, fovBtn, "INQUADRATURA FOV (Menu)", kFovLabels[juce::jlimit(0, 3, comp.cameraFovMode)],
                    MiMOLookAndFeel::familyInput, fovBtn.contains(mouse));
        y += 68.0f;

        const juce::Rectangle<float> mirrorBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> fastResBtn(mirrorBtn.getRight() + 8.0f, y, halfW, 56.0f);
        drawCardRow(g, mirrorBtn, "SPECCHIA ORIZZONTALMENTE (MIRROR)",
                    comp.cameraMirror ? "ATTIVO (Effetto specchio)" : "DISATTIVO (Naturale)",
                    comp.cameraMirror ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::inkMuted, mirrorBtn.contains(mouse));
        drawCardRow(g, fastResBtn, "RISOLUZIONE VELOCE VISION",
                    comp.visionFastRes ? "ATTIVA (Bassa latenza CPU)" : "STANDARD (Alta precisione)",
                    comp.visionFastRes ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::familyInput, fastResBtn.contains(mouse));
        y += 68.0f;

        drawSectionHeader(g, x, y, w, "TRACKING OTTICO & RICONOSCIMENTO MANI");
        y += 20.0f;

        const char* camModes[3] = { "Movimento", "Luce", "Presenza" };
        const juce::Rectangle<float> modeBox(x, y, w, 64.0f);
        drawSegmentedRow(g, modeBox, "MODALITA' CAMERA BASE", camModes, 3, static_cast<int>(comp.cameraTrackingMode),
                         MiMOLookAndFeel::familyMix, mouse);
        y += 72.0f;

        const char* handModes[3] = { "Tutte le mani", "Solo Sinistra", "Solo Destra" };
        const juce::Rectangle<float> handBox(x, y, w, 64.0f);
        drawSegmentedRow(g, handBox, "FILTRO MANI EYE TRACKER", handModes, 3, juce::jlimit(0, 2, comp.eyeHandFilter),
                         MiMOLookAndFeel::familyInput, mouse);
        y += 72.0f;

        const juce::Rectangle<float> invBtn(x, y, w, 54.0f);
        drawCardRow(g, invBtn, "INVERTI LATI SINISTRA / DESTRA",
                    comp.eyeInvertSides ? "INVERTITO (L <-> R)" : "NORMALE (L = Sinistra, R = Destra)",
                    comp.eyeInvertSides ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::inkMuted, invBtn.contains(mouse));
    }
    else if (curTab == 2)
    {
        auto& host = mimo::dsp::PluginHostManager::instance();
        drawSectionHeader(g, x, y, w, "LIBRERIE & CARTELLE");
        y += 20.0f;

        const juce::Rectangle<float> libMgrBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> vstAddBtn(libMgrBtn.getRight() + 8.0f, y, halfW, 60.0f);
        drawCardRow(g, libMgrBtn, "LIBRERIE & CARTELLE GLOBALI", "Apri Gestore Cartelle (Samples / SF2 / IR)",
                    MiMOLookAndFeel::familyInstrument, libMgrBtn.contains(mouse));
        drawCardRow(g, vstAddBtn, "PERCORSI PLUGIN VST3 / CLAP", "+ Aggiungi Cartella VST3...",
                    MiMOLookAndFeel::familyEffect, vstAddBtn.contains(mouse));
        y += 70.0f;

        drawSectionHeader(g, x, y, w, "SCANSIONE & MARKETPLACE");
        y += 20.0f;

        const juce::Rectangle<float> scanBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> mktBtn(scanBtn.getRight() + 8.0f, y, halfW, 54.0f);
        drawCardRow(g, scanBtn, "SCANSIONE PLUGIN (" + juce::String(static_cast<int>(host.getKnownPlugins().size())) + " rilevati)",
                    host.isScanning() ? "Scansione in corso... (Clic = Stop)" : "Riscansiona VST3 / CLAP ora",
                    host.isScanning() ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyMix, scanBtn.contains(mouse));
        drawCardRow(g, mktBtn, "COMMUNITY MARKETPLACE", "Esplora Plugin & Moduli Open-Source",
                    MiMOLookAndFeel::familyTempo, mktBtn.contains(mouse));
        y += 66.0f;

        drawSectionHeader(g, x, y, w, "CARTELLE VST3 CONFIGURATE");
        y += 20.0f;

        const juce::Rectangle<float> pathsBox(x, y, w, L.contentBottom - y);
        ui::drawRecessedRail(g, pathsBox, 11.0f);
        const auto dirs = host.getSearchPaths();
        float py = y + 10.0f;
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        g.setColour(MiMOLookAndFeel::inkMuted);
        if (dirs.isEmpty())
            g.drawText("Nessuna cartella VST3 aggiunta.", static_cast<int>(x + 14.0f), static_cast<int>(py), static_cast<int>(w - 28.0f), 20, juce::Justification::centredLeft);
        else
        {
            for (const auto& d : dirs)
            {
                if (py > pathsBox.getBottom() - 22.0f) break;
                g.drawText(juce::String::fromUTF8("\xe2\x80\xa2 ") + d, static_cast<int>(x + 14.0f), static_cast<int>(py), static_cast<int>(w - 28.0f), 20, juce::Justification::centredLeft, true);
                py += 22.0f;
            }
        }
    }
    else if (curTab == 3)
    {
        drawSectionHeader(g, x, y, w, "TEMA & VOLUME MASTER");
        y += 20.0f;

        const juce::Rectangle<float> themeBtn(x, y, halfW, 54.0f);
        drawCardRow(g, themeBtn, "LUMINOSITA' [N]",
                    MiMOLookAndFeel::isDarkMode ? "Scuro (Clic = Chiaro)" : "Chiaro (Clic = Scuro)",
                    MiMOLookAndFeel::familyTempo, themeBtn.contains(mouse));

        const juce::Rectangle<float> styleBtn(themeBtn.getRight() + 8.0f, y, halfW, 54.0f);
        drawCardRow(g, styleBtn, "STILE TEMA (REVERSIBILE)",
                    MiMOLookAndFeel::isComicStyle ? "Fumetto MiMO (Clic = Classico)" : "Studio Classico (Clic = Fumetto)",
                    MiMOLookAndFeel::isComicStyle ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::familyInput,
                    styleBtn.contains(mouse));
        y += 64.0f;

        // Slider continuo Volume Master + preset rapidi
        const juce::Rectangle<float> volBox(x, y, w, 90.0f);
        ui::drawRecessedRail(g, volBox, 11.0f);
        const float curVol = comp.appMasterVolume.load();
        const int volPct = static_cast<int>(std::round(curVol * 100.0f));
        const float volDb = juce::Decibels::gainToDecibels(curVol, -48.0f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.8f, juce::Font::bold));
        g.drawText("VOLUME MASTER HUB", static_cast<int>(volBox.getX() + 12.0f), static_cast<int>(volBox.getY() + 8.0f), 180, 18, juce::Justification::centredLeft);

        g.setColour(curVol > 1.05f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::fountainInk);
        g.drawText(juce::String(volPct) + "% (" + (volDb >= 0.0f ? "+" : "") + juce::String(volDb, 1) + " dB)",
                   static_cast<int>(volBox.getRight() - 150.0f), static_cast<int>(volBox.getY() + 8.0f), 138, 18, juce::Justification::centredRight);

        const auto track = getVolumeSliderTrackBounds(L, y);
        ui::drawRecessedRail(g, track, 6.0f);
        const float norm = juce::jlimit(0.0f, 1.0f, curVol / 2.0f);
        const float fillW = track.getWidth() * norm;
        if (fillW > 1.0f)
        {
            g.setColour(curVol > 1.05f ? MiMOLookAndFeel::crayonCherry.withAlpha(0.75f) : MiMOLookAndFeel::familyMix.withAlpha(0.78f));
            g.fillRoundedRectangle(track.withWidth(fillW), 6.0f);
        }
        const float unityX = track.getX() + track.getWidth() * 0.5f;
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.65f));
        g.drawLine(unityX, track.getY() - 2.0f, unityX, track.getBottom() + 2.0f, 1.5f);

        const float knobX = track.getX() + fillW;
        const float knobY = track.getCentreY();
        const bool knobHov = track.expanded(4.0f, 6.0f).contains(mouse) || comp.settingsVolumeDragging;
        g.setColour(MiMOLookAndFeel::paperCard);
        g.fillEllipse(knobX - 8.5f, knobY - 8.5f, 17.0f, 17.0f);
        g.setColour(knobHov ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::fountainInk);
        g.drawEllipse(knobX - 8.5f, knobY - 8.5f, 17.0f, 17.0f, knobHov ? 2.2f : 1.6f);

        juce::Rectangle<float> presets[4];
        getVolumePresetBounds(L, y, presets);
        const char* pLabels[4] = { "-10%", "100% (Unity)", "Boost 150%", "+10%" };
        for (int i = 0; i < 4; ++i)
        {
            const bool hov = presets[i].contains(mouse);
            ui::drawStudioPanel(g, presets[i], 6.0f, MiMOLookAndFeel::paperCard, hov ? 0.25f : 0.10f,
                                hov ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::borderSubtle, 1.0f, 0.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::bold));
            g.drawText(pLabels[i], presets[i].toNearestInt(), juce::Justification::centred);
        }
        y += 100.0f;

        drawSectionHeader(g, x, y, w, "WORKFLOW & MODALITA' CREATORE");
        y += 20.0f;

        const juce::Rectangle<float> creatorBtn(x, y, w, 54.0f);
        drawCardRow(g, creatorBtn, "MODALITA' CREATORE (TAB DESIGN IN BASSO)",
                    comp.creatorModeEnabled ? "ATTIVA — Tab Design visibile nel Dock" : "DISATTIVA — Clicca per mostrare la Tab Design",
                    comp.creatorModeEnabled ? MiMOLookAndFeel::familyVisual : MiMOLookAndFeel::inkMuted, creatorBtn.contains(mouse));
        y += 62.0f;

        const juce::Rectangle<float> qwertyBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> audBtn(qwertyBtn.getRight() + 8.0f, y, halfW, 54.0f);
        drawCardRow(g, qwertyBtn, "TASTIERA PC (QWERTY) NEI MODULI MIDI",
                    comp.qwertyKeyboardEnabled ? ("ATTIVA (Ottava C" + juce::String(comp.qwertyOctave) + ")") : "SOLO SE COLLEGATA AL MIXER",
                    comp.qwertyKeyboardEnabled ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::inkMuted, qwertyBtn.contains(mouse));
        drawCardRow(g, audBtn, "PRE-ASCOLTO RAPIDO SIDEBAR",
                    comp.sidebarAuditionEnabled ? "ATTIVO (Clic su Preset/Sample)" : "DISATTIVO",
                    comp.sidebarAuditionEnabled ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::inkMuted, audBtn.contains(mouse));
        y += 64.0f;

        drawSectionHeader(g, x, y, w, "PRESTAZIONI GRAFICHE");
        y += 20.0f;

        const char* fpsLabels[2] = { "30 Hz (Risparmio)", "60 Hz (Fluido)" };
        const juce::Rectangle<float> fpsBox(x, y, halfW, 58.0f);
        drawSegmentedRow(g, fpsBox, "FREQUENZA UI (FPS)", fpsLabels, 2,
                         (comp.uiTargetFps <= 35) ? 0 : 1, MiMOLookAndFeel::familyTempo, mouse);

        const char* gpuLabels[2] = { "CPU Software", "GPU OpenGL" };
        const juce::Rectangle<float> gpuBox(fpsBox.getRight() + 8.0f, y, halfW, 58.0f);
        drawSegmentedRow(g, gpuBox, "RENDERING GRAFICO", gpuLabels, 2,
                         comp.openGlEnabled ? 1 : 0, MiMOLookAndFeel::familyInput, mouse);
    }
    else
    {
        drawSectionHeader(g, x, y, w, "GUIDE & RIFERIMENTI RAPIDI");
        y += 20.0f;

        const juce::Rectangle<float> scBtn(x, y, halfW, 62.0f);
        const juce::Rectangle<float> legBtn(scBtn.getRight() + 8.0f, y, halfW, 62.0f);
        drawCardRow(g, scBtn, "SCORCIATOIE TASTIERA", "Apri Guida Scorciatoie (torna qui alla chiusura)",
                    MiMOLookAndFeel::familyInput, scBtn.contains(mouse));
        drawCardRow(g, legBtn, "LEGENDA COLORI & PIN [L]", "Apri Legenda 6 Famiglie (torna qui alla chiusura)",
                    MiMOLookAndFeel::familyEffect, legBtn.contains(mouse));
        y += 70.0f;

        const juce::Rectangle<float> manifestoBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> badgesBtn(manifestoBtn.getRight() + 8.0f, y, halfW, 56.0f);
        drawCardRow(g, manifestoBtn, "MANIFESTO MIMO (4 POSTER)", "Sfoglia i 4 poster animati della filosofia MiMO",
                    MiMOLookAndFeel::crayonOchre, manifestoBtn.contains(mouse));
        drawCardRow(g, badgesBtn, "PERCORSO & SPILLE 3D [F1]",
                    "Bacheca spille (" + juce::String(comp.badgeStore.getUnlockedCount()) + "/6) e 4 capitoli guidati",
                    MiMOLookAndFeel::familyInstrument, badgesBtn.contains(mouse));
        y += 64.0f;

        const char* viewLabels[3] = { "Essenziale", "Adattivo Auto", "Completo Pro" };
        const juce::Rectangle<float> adaptiveBox(x, y, w, 54.0f);
        drawSegmentedRow(g, adaptiveBox, "VISTA LIBRERIA ADATTIVA (FOCUS LENS)", viewLabels, 3,
                         static_cast<int>(comp.badgeStore.getAdaptiveViewLevel()), MiMOLookAndFeel::familyMix, mouse);
        y += 62.0f;

        drawSectionHeader(g, x, y, w, "MANUTENZIONE & DATI");
        y += 20.0f;

        const juce::Rectangle<float> openDirBtn(x, y, halfW, 62.0f);
        const juce::Rectangle<float> resetBtn(openDirBtn.getRight() + 8.0f, y, halfW, 62.0f);
        drawCardRow(g, openDirBtn, "CARTELLA IMPOSTAZIONI", "Apri cartella MiMOHub in Esplora File",
                    MiMOLookAndFeel::familyMix, openDirBtn.contains(mouse));
        drawCardRow(g, resetBtn, "RIPRISTINA PREDEFINITI",
                    comp.settingsResetArmed ? "CONFERMA RESET? (Riclicca ora)" : "Riporta impostazioni ai valori iniziali",
                    comp.settingsResetArmed ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::inkMuted, resetBtn.contains(mouse));
        y += 82.0f;

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        g.drawFittedText("Precisione Studio: Shift+Drag = micro-regolazione  |  Doppio Clic = reset parametro\nTutte le preferenze vengono salvate automaticamente su disco.",
                         static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), 36, juce::Justification::centred, 2);
    }
}

bool AudioStudioModal::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    comp.settingsMousePos = pt;
    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    if (!modal.contains(pt))
    {
        comp.setMouseCursor(juce::MouseCursor::NormalCursor);
        comp.repaint();
        return true;
    }

    const auto L = computeModalLayout(modal);
    bool overInteractive = L.closeBtn.contains(pt);
    for (int i = 0; i < kNumCategories && !overInteractive; ++i)
        if (L.navBtns[i].contains(pt)) overInteractive = true;
    if (!overInteractive && pt.x >= L.contentX && pt.y >= L.contentY)
        overInteractive = true;

    comp.setMouseCursor(overInteractive ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    comp.repaint();
    return true;
}

bool AudioStudioModal::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt)
{
    comp.settingsMousePos = pt;
    if (!comp.settingsVolumeDragging)
        return false;

    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    const auto L = computeModalLayout(modal);
    const float trackY = L.contentY + 20.0f + 64.0f;
    const auto track = getVolumeSliderTrackBounds(L, trackY);
    const float norm = juce::jlimit(0.0f, 1.0f, (pt.x - track.getX()) / track.getWidth());
    comp.setAppMasterVolume(juce::jlimit(0.05f, 2.0f, norm * 2.0f));
    comp.repaint();
    return true;
}

bool AudioStudioModal::handleMouseUp(MainComponent& comp)
{
    if (!comp.settingsVolumeDragging)
        return false;

    comp.settingsVolumeDragging = false;
    comp.saveSettings();
    comp.repaint();
    return true;
}

bool AudioStudioModal::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    if (!modal.contains(pt))
    {
        comp.audioStudioModalOpen = false;
        comp.settingsVolumeDragging = false;
        comp.settingsResetArmed = false;
        HardwareManager::updateHardwareDeviceStates(comp);
        comp.repaint();
        return true;
    }

    const auto L = computeModalLayout(modal);
    if (L.closeBtn.contains(pt))
    {
        comp.audioStudioModalOpen = false;
        comp.settingsVolumeDragging = false;
        comp.settingsResetArmed = false;
        HardwareManager::updateHardwareDeviceStates(comp);
        comp.repaint();
        return true;
    }

    for (int i = 0; i < kNumCategories; ++i)
    {
        if (L.navBtns[i].contains(pt))
        {
            comp.settingsModalTab = i;
            comp.settingsResetArmed = false;
            comp.repaint();
            return true;
        }
    }

    const float x = L.contentX;
    const float w = L.contentW;
    float y = L.contentY;
    const float halfW = (w - 8.0f) * 0.5f;
    const int curTab = juce::jlimit(0, kNumCategories - 1, comp.settingsModalTab);

    auto openWebcamMenu = [&](juce::Rectangle<float> anchor)
    {
        const auto cams = juce::CameraDevice::getAvailableDevices();
        if (cams.isEmpty()) return;
        juce::PopupMenu menu;
        for (int i = 0; i < cams.size(); ++i)
            menu.addItem(i + 1, cams[i], true, cams[i] == comp.cameraDeviceName);
        showAnchoredMenu(comp, menu, anchor, [&comp, cams](int res)
        {
            if (res >= 1 && res <= cams.size())
            {
                comp.cameraDeviceIndex.store(res - 1);
                comp.cameraDeviceName = cams[res - 1];
                comp.preferredCameraName = cams[res - 1];
                if (comp.cameraWorker != nullptr)
                    comp.cameraWorker->requestReopen();
                comp.saveSettings();
                comp.repaint();
            }
        });
    };

    if (curTab == 0)
    {
        y += 20.0f;
        const juce::Rectangle<float> micMasterBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> camMasterBtn(micMasterBtn.getRight() + 8.0f, y, halfW, 60.0f);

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
            showAnchoredMenu(comp, menu, micMasterBtn, [&comp, mics](int res)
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
            openWebcamMenu(camMasterBtn);
            return true;
        }

        y += 68.0f + 20.0f;
        const float colW = (w - 16.0f) / 3.0f;
        const juce::Rectangle<float> drvBtn(x, y, colW, 50.0f);
        const juce::Rectangle<float> srBtn(drvBtn.getRight() + 8.0f, y, colW, 50.0f);
        const juce::Rectangle<float> bufBtn(srBtn.getRight() + 8.0f, y, colW, 50.0f);
        const auto st = comp.audioEngine.getAudioStudioStatus();

        if (drvBtn.contains(pt))
        {
            const auto types = comp.audioEngine.getAvailableAudioDeviceTypes();
            if (types.isEmpty()) return true;
            juce::PopupMenu menu;
            for (int i = 0; i < types.size(); ++i)
                menu.addItem(i + 1, types[i], true, types[i] == st.deviceTypeName);
            showAnchoredMenu(comp, menu, drvBtn, [&comp, types](int res)
            {
                if (res >= 1 && res <= types.size())
                {
                    comp.audioEngine.setAudioDeviceType(types[res - 1]);
                    comp.repaint();
                }
            });
            return true;
        }
        if (srBtn.contains(pt))
        {
            const auto rates = comp.audioEngine.getAvailableSampleRates();
            if (rates.isEmpty()) return true;
            juce::PopupMenu menu;
            for (int i = 0; i < rates.size(); ++i)
                menu.addItem(i + 1, juce::String(static_cast<int>(rates[i])) + " Hz", true, std::abs(rates[i] - st.sampleRate) < 1.0);
            showAnchoredMenu(comp, menu, srBtn, [&comp, rates](int res)
            {
                if (res >= 1 && res <= rates.size())
                {
                    comp.audioEngine.setSampleRate(rates[res - 1]);
                    comp.repaint();
                }
            });
            return true;
        }
        if (bufBtn.contains(pt))
        {
            const auto sizes = comp.audioEngine.getAvailableBufferSizes();
            if (sizes.isEmpty()) return true;
            juce::PopupMenu menu;
            for (int i = 0; i < sizes.size(); ++i)
                menu.addItem(i + 1, juce::String(sizes[i]) + " smp", true, sizes[i] == st.bufferSize);
            showAnchoredMenu(comp, menu, bufBtn, [&comp, sizes](int res)
            {
                if (res >= 1 && res <= sizes.size())
                {
                    comp.audioEngine.setBufferSize(sizes[res - 1]);
                    comp.repaint();
                }
            });
            return true;
        }

        y += 58.0f + 20.0f;
        const juce::Rectangle<float> inBox(x, y, w, 90.0f);
        const juce::Rectangle<float> ioToggleBtn(inBox.getRight() - 188.0f, inBox.getY() + 6.0f, 176.0f, 22.0f);
        if (ioToggleBtn.contains(pt)) { comp.audioEngine.toggleMultiChannelStudioIo(); comp.repaint(); return true; }

        y += 98.0f;
        const juce::Rectangle<float> cueBtn(x, y, halfW, 52.0f);
        const juce::Rectangle<float> pdcBtn(cueBtn.getRight() + 8.0f, y, halfW, 52.0f);
        if (cueBtn.contains(pt)) { comp.audioEngine.setCueOutputEnabled(!st.cueOutputEnabled); comp.repaint(); return true; }
        if (pdcBtn.contains(pt)) { comp.audioEngine.setPdcEnabled(!st.pdcEnabled); comp.repaint(); return true; }

        y += 60.0f;
        const juce::Rectangle<float> cpuBox(x, y, w, 54.0f);
        const juce::Rectangle<float> resetXrunBtn(cpuBox.getRight() - 118.0f, cpuBox.getY() + 6.0f, 106.0f, 22.0f);
        if (resetXrunBtn.contains(pt)) { comp.audioEngine.resetXRunCounter(); comp.repaint(); return true; }
    }
    else if (curTab == 1)
    {
        y += 20.0f;
        const juce::Rectangle<float> camMasterBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> fovBtn(camMasterBtn.getRight() + 8.0f, y, halfW, 60.0f);
        if (camMasterBtn.contains(pt)) { openWebcamMenu(camMasterBtn); return true; }
        if (fovBtn.contains(pt))
        {
            static const char* kFovLabels[4] = { "Auto Intera (FOV Max)", "4:3 Alta (Corpo)", "16:9 Wide", "Verticale 9:16" };
            juce::PopupMenu menu;
            for (int i = 0; i < 4; ++i)
                menu.addItem(i + 1, kFovLabels[i], true, comp.cameraFovMode == i);
            showAnchoredMenu(comp, menu, fovBtn, [&comp](int res)
            {
                if (res >= 1 && res <= 4)
                {
                    comp.cameraFovMode = res - 1;
                    comp.saveSettings();
                    comp.repaint();
                }
            });
            return true;
        }

        y += 68.0f;
        const juce::Rectangle<float> mirrorBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> fastResBtn(mirrorBtn.getRight() + 8.0f, y, halfW, 56.0f);
        if (mirrorBtn.contains(pt)) { comp.cameraMirror = !comp.cameraMirror; comp.saveSettings(); comp.repaint(); return true; }
        if (fastResBtn.contains(pt)) { comp.visionFastRes = !comp.visionFastRes; comp.saveSettings(); comp.repaint(); return true; }

        y += 68.0f + 20.0f;
        const juce::Rectangle<float> modeBox(x, y, w, 64.0f);
        if (modeBox.contains(pt))
        {
            const float gap = 6.0f;
            const float btnW = (modeBox.getWidth() - 20.0f - gap * 2.0f) / 3.0f;
            for (int i = 0; i < 3; ++i)
            {
                const juce::Rectangle<float> br(modeBox.getX() + 10.0f + static_cast<float>(i) * (btnW + gap),
                                                modeBox.getY() + 24.0f, btnW, modeBox.getHeight() - 32.0f);
                if (br.contains(pt))
                {
                    comp.cameraTrackingMode = static_cast<MainComponent::CameraTrackingMode>(i);
                    comp.saveSettings();
                    comp.repaint();
                    return true;
                }
            }
        }

        y += 72.0f;
        const juce::Rectangle<float> handBox(x, y, w, 64.0f);
        if (handBox.contains(pt))
        {
            const float gap = 6.0f;
            const float btnW = (handBox.getWidth() - 20.0f - gap * 2.0f) / 3.0f;
            for (int i = 0; i < 3; ++i)
            {
                const juce::Rectangle<float> br(handBox.getX() + 10.0f + static_cast<float>(i) * (btnW + gap),
                                                handBox.getY() + 24.0f, btnW, handBox.getHeight() - 32.0f);
                if (br.contains(pt))
                {
                    comp.eyeHandFilter = i;
                    comp.syncEyeNodeOutputsWithDetailSettings();
                    comp.saveSettings();
                    comp.repaint();
                    return true;
                }
            }
        }

        y += 72.0f;
        const juce::Rectangle<float> invBtn(x, y, w, 54.0f);
        if (invBtn.contains(pt))
        {
            comp.eyeInvertSides = !comp.eyeInvertSides;
            comp.syncEyeNodeOutputsWithDetailSettings();
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }
    else if (curTab == 2)
    {
        y += 20.0f;
        const juce::Rectangle<float> libMgrBtn(x, y, halfW, 60.0f);
        const juce::Rectangle<float> vstAddBtn(libMgrBtn.getRight() + 8.0f, y, halfW, 60.0f);
        if (libMgrBtn.contains(pt))
        {
            comp.returnToSettingsOnClose = true;
            comp.audioStudioModalOpen = false;
            comp.libraryModalOpen = true;
            comp.repaint();
            return true;
        }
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

        y += 70.0f + 20.0f;
        const juce::Rectangle<float> scanBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> mktBtn(scanBtn.getRight() + 8.0f, y, halfW, 54.0f);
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
    else if (curTab == 3)
    {
        y += 20.0f;
        const juce::Rectangle<float> themeBtn(x, y, halfW, 54.0f);
        if (themeBtn.contains(pt)) { comp.toggleDarkMode(); comp.saveSettings(); comp.repaint(); return true; }

        const juce::Rectangle<float> styleBtn(themeBtn.getRight() + 8.0f, y, halfW, 54.0f);
        if (styleBtn.contains(pt))
        {
            const juce::String nextTheme = MiMOLookAndFeel::isComicStyle ? "default_sketchbook" : "mimo_comic_sketch";
            comp.setVisualThemeId(nextTheme, true);
            return true;
        }

        y += 64.0f;
        const auto track = getVolumeSliderTrackBounds(L, y);
        if (track.expanded(4.0f, 8.0f).contains(pt))
        {
            comp.settingsVolumeDragging = true;
            const float norm = juce::jlimit(0.0f, 1.0f, (pt.x - track.getX()) / track.getWidth());
            comp.setAppMasterVolume(juce::jlimit(0.05f, 2.0f, norm * 2.0f));
            comp.repaint();
            return true;
        }

        juce::Rectangle<float> presets[4];
        getVolumePresetBounds(L, y, presets);
        if (presets[0].contains(pt)) { comp.setAppMasterVolume(juce::jlimit(0.05f, 2.0f, comp.appMasterVolume.load() - 0.10f)); comp.saveSettings(); comp.repaint(); return true; }
        if (presets[1].contains(pt)) { comp.setAppMasterVolume(1.0f); comp.saveSettings(); comp.repaint(); return true; }
        if (presets[2].contains(pt)) { comp.setAppMasterVolume(1.5f); comp.saveSettings(); comp.repaint(); return true; }
        if (presets[3].contains(pt)) { comp.setAppMasterVolume(juce::jlimit(0.05f, 2.0f, comp.appMasterVolume.load() + 0.10f)); comp.saveSettings(); comp.repaint(); return true; }

        y += 100.0f + 20.0f;
        const juce::Rectangle<float> creatorBtn(x, y, w, 54.0f);
        if (creatorBtn.contains(pt))
        {
            comp.creatorModeEnabled = !comp.creatorModeEnabled;
            if (!comp.creatorModeEnabled && comp.activeTab == ActiveTab::Design)
                comp.activeTab = ActiveTab::Studio;
            comp.saveSettings();
            comp.repaint();
            return true;
        }

        y += 62.0f;
        const juce::Rectangle<float> qwertyBtn(x, y, halfW, 54.0f);
        const juce::Rectangle<float> audBtn(qwertyBtn.getRight() + 8.0f, y, halfW, 54.0f);
        if (qwertyBtn.contains(pt))
        {
            comp.qwertyKeyboardEnabled = !comp.qwertyKeyboardEnabled;
            for (auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-keyboard"))
                    n.pcKeyboardMode = comp.qwertyKeyboardEnabled;
            if (!comp.qwertyKeyboardEnabled)
                QwertyKeyboardController::releaseAllActiveNotes(comp);
            comp.saveSettings();
            comp.repaint();
            return true;
        }
        if (audBtn.contains(pt))    { comp.sidebarAuditionEnabled = !comp.sidebarAuditionEnabled; comp.saveSettings(); comp.repaint(); return true; }

        y += 64.0f + 20.0f;
        const juce::Rectangle<float> fpsBox(x, y, halfW, 58.0f);
        if (fpsBox.contains(pt))
        {
            const float gap = 6.0f;
            const float btnW = (fpsBox.getWidth() - 20.0f - gap) * 0.5f;
            const juce::Rectangle<float> b30(fpsBox.getX() + 10.0f, fpsBox.getY() + 24.0f, btnW, fpsBox.getHeight() - 32.0f);
            const juce::Rectangle<float> b60(b30.getRight() + gap, fpsBox.getY() + 24.0f, btnW, fpsBox.getHeight() - 32.0f);
            if (b30.contains(pt)) { comp.setUiTargetFps(30); return true; }
            if (b60.contains(pt)) { comp.setUiTargetFps(60); return true; }
        }
        const juce::Rectangle<float> gpuBox(fpsBox.getRight() + 8.0f, y, halfW, 58.0f);
        if (gpuBox.contains(pt))
        {
            const float gap = 6.0f;
            const float btnW = (gpuBox.getWidth() - 20.0f - gap) * 0.5f;
            const juce::Rectangle<float> bCpu(gpuBox.getX() + 10.0f, gpuBox.getY() + 24.0f, btnW, gpuBox.getHeight() - 32.0f);
            const juce::Rectangle<float> bGl(bCpu.getRight() + gap, gpuBox.getY() + 24.0f, btnW, gpuBox.getHeight() - 32.0f);
            if (bCpu.contains(pt)) { comp.setOpenGlEnabled(false, true); return true; }
            if (bGl.contains(pt))  { comp.setOpenGlEnabled(true, true);  return true; }
        }
    }
    else
    {
        y += 20.0f;
        const juce::Rectangle<float> scBtn(x, y, halfW, 62.0f);
        const juce::Rectangle<float> legBtn(scBtn.getRight() + 8.0f, y, halfW, 62.0f);
        if (scBtn.contains(pt))
        {
            comp.returnToSettingsOnClose = true;
            comp.audioStudioModalOpen = false;
            comp.shortcutsModalOpen = true;
            comp.repaint();
            return true;
        }
        if (legBtn.contains(pt))
        {
            comp.returnToSettingsOnClose = true;
            comp.audioStudioModalOpen = false;
            comp.colorLegendModalOpen = true;
            comp.repaint();
            return true;
        }

        y += 70.0f;
        const juce::Rectangle<float> manifestoBtn(x, y, halfW, 56.0f);
        const juce::Rectangle<float> badgesBtn(manifestoBtn.getRight() + 8.0f, y, halfW, 56.0f);
        if (manifestoBtn.contains(pt))
        {
            comp.audioStudioModalOpen = false;
            ManifestoPosterView::open(comp, false, 0);
            return true;
        }
        if (badgesBtn.contains(pt))
        {
            comp.audioStudioModalOpen = false;
            BadgeShowcaseOverlay::open(comp);
            return true;
        }

        y += 64.0f;
        const juce::Rectangle<float> adaptiveBox(x, y, w, 54.0f);
        if (adaptiveBox.contains(pt))
        {
            const float gap = 6.0f;
            const float btnW = (adaptiveBox.getWidth() - 20.0f - gap * 2.0f) / 3.0f;
            for (int i = 0; i < 3; ++i)
            {
                const juce::Rectangle<float> br(adaptiveBox.getX() + 10.0f + static_cast<float>(i) * (btnW + gap),
                                                adaptiveBox.getY() + 24.0f, btnW, adaptiveBox.getHeight() - 32.0f);
                if (br.contains(pt))
                {
                    comp.badgeStore.setAdaptiveViewLevel(static_cast<mimo::data::AdaptiveViewLevel>(i));
                    comp.badgeStore.save();
                    comp.repaint();
                    return true;
                }
            }
        }

        y += 62.0f + 20.0f;
        const juce::Rectangle<float> openDirBtn(x, y, halfW, 62.0f);
        const juce::Rectangle<float> resetBtn(openDirBtn.getRight() + 8.0f, y, halfW, 62.0f);
        if (openDirBtn.contains(pt))
        {
            const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub");
            dir.createDirectory();
            dir.revealToUser();
            return true;
        }
        if (resetBtn.contains(pt))
        {
            if (comp.settingsResetArmed)
                comp.resetSettingsToDefaults();
            else
            {
                comp.settingsResetArmed = true;
                comp.repaint();
            }
            return true;
        }
        comp.settingsResetArmed = false;
    }

    return true;
}

} // namespace mimo
