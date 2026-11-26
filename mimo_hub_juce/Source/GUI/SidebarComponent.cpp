#include "SidebarComponent.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include <algorithm>

namespace mimo
{

// =============================================================================
// Calcoli dei Rettangoli di Layout della Sidebar
// =============================================================================

juce::Rectangle<float> SidebarComponent::getSidebarToggleBounds(int compWidth, int /*compHeight*/, bool sidebarOpen)
{
    return { static_cast<float>(compWidth - (sidebarOpen ? 300 : 44)), 16.0f, 32.0f, 32.0f };
}
juce::Rectangle<float> SidebarComponent::getCameraButtonBounds(int compWidth, int /*compHeight*/, bool /*sidebarOpen*/)
{
    return { static_cast<float>(compWidth - 300) + 38.0f, 16.0f, 208.0f, 32.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsButtonBounds(int compWidth, int /*compHeight*/, bool /*sidebarOpen*/)
{
    return { static_cast<float>(compWidth - 48), 16.0f, 32.0f, 32.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsPanelBounds(int compWidth, int /*compHeight*/)
{
    return { static_cast<float>(compWidth - 316), 54.0f, 300.0f, 418.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsVolumeTrackBounds(int compWidth, int compHeight)
{
    const auto p = getSettingsPanelBounds(compWidth, compHeight);
    return { p.getX() + 14.0f, p.getY() + 102.0f, p.getWidth() - 28.0f, 20.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsVolDownBtnBounds(int compWidth, int compHeight)
{
    const auto p = getSettingsPanelBounds(compWidth, compHeight);
    return { p.getX() + 14.0f, p.getY() + 130.0f, 54.0f, 26.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsVol100BtnBounds(int compWidth, int compHeight)
{
    const auto p = getSettingsPanelBounds(compWidth, compHeight);
    return { p.getX() + 74.0f, p.getY() + 130.0f, 68.0f, 26.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsVol150BtnBounds(int compWidth, int compHeight)
{
    const auto p = getSettingsPanelBounds(compWidth, compHeight);
    return { p.getX() + 148.0f, p.getY() + 130.0f, 78.0f, 26.0f };
}
juce::Rectangle<float> SidebarComponent::getSettingsVolUpBtnBounds(int compWidth, int compHeight)
{
    const auto p = getSettingsPanelBounds(compWidth, compHeight);
    return { p.getX() + 232.0f, p.getY() + 130.0f, 54.0f, 26.0f };
}
juce::Rectangle<float> SidebarComponent::getSidebarSearchBounds(int compWidth, int /*compHeight*/)
{
    return { static_cast<float>(compWidth - 300), 54.0f, 284.0f, 28.0f };
}
juce::Rectangle<float> SidebarComponent::getSidebarSearchClearBounds(int compWidth, int /*compHeight*/)
{
    return { static_cast<float>(compWidth - 38), 58.0f, 20.0f, 20.0f };
}
juce::Rectangle<float> SidebarComponent::getIntegratedHeaderBounds(int compWidth, int /*compHeight*/, float sidebarScrollY)
{
    return { static_cast<float>(compWidth - 300), 90.0f - sidebarScrollY, 284.0f, 32.0f };
}
namespace
{
struct SidebarVisionCardSpec
{
    const char* id;
    const char* title;
    const char* dragName;
    const char* hint;
    juce::Colour colour;
};

const std::array<SidebarVisionCardSpec, 9>& getSidebarVisionCardSpecs()
{
    static const std::array<SidebarVisionCardSpec, 9> specs {{
        { "hw-brows",       "Sopracciglia AI",  "Modulo Sopracciglia",    "Alzata e aggrottamento DX/SX",    MiMOLookAndFeel::crayonLilac },
        { "hw-eyes",        "Occhi AI",         "Modulo Occhi",           "Blink, aperture e sguardo DX/SX", MiMOLookAndFeel::crayonCyan  },
        { "hw-smile",       "Sorriso AI",       "Modulo Sorriso",         "Sorriso e apertura bocca",        MiMOLookAndFeel::crayonPeach },
        { "hw-mustache",    "Baffi AI",         "Modulo Baffi",           "Arriccio e micro-guizzi baffi",   MiMOLookAndFeel::crayonOchre },
        { "hw-body",        "Corpo Intero AI",  "Modulo Corpo Intero",    "Arti DX/SX, busto e gambe",       MiMOLookAndFeel::crayonMint  },
        { "hw-gest-hands",  "Gesture Mani",     "Gesture Mani AI",        "Categorie pose mani ON/OFF",      MiMOLookAndFeel::crayonCyan  },
        { "hw-gest-face",   "Gesture Volto",    "Gesture Volto & Testa",  "Occhiolino, cenni & smirk ON/OFF",MiMOLookAndFeel::crayonLilac },
        { "hw-gest-body",   "Gesture Corpo",    "Gesture Corpo & Pose",   "Braccia su, T-Pose, salto ON/OFF",MiMOLookAndFeel::crayonSage  },
        { "hw-gest-social", "Gesture Social",   "Gesture Social Multi-P.", "Cinque, pugni, spalla & abbraccio",MiMOLookAndFeel::crayonPeach },
    }};
    return specs;
}

juce::Rectangle<float> getSidebarVisionCardBounds(float cardX, float cardW, float gridY, int index)
{
    const float halfW = (cardW - 6.0f) * 0.5f;
    if (index < 4)
        return { cardX + static_cast<float>(index % 2) * (halfW + 6.0f), gridY + static_cast<float>(index / 2) * 32.0f, halfW, 28.0f };
    if (index == 4)
        return { cardX, gridY + 64.0f, cardW, 28.0f };
    const int gi = index - 5;
    return { cardX + static_cast<float>(gi % 2) * (halfW + 6.0f), gridY + 96.0f + static_cast<float>(gi / 2) * 32.0f, halfW, 28.0f };
}
} // namespace

std::vector<CatalogItem> SidebarComponent::collectFilteredSidebarItems(const MainComponent& comp)
{
    std::vector<CatalogItem> matches;
    const juce::String q = comp.sidebarSearchQuery.trim().toLowerCase();
    if (q.isEmpty())
        return matches;

    auto matchesQuery = [&](const CatalogItem& item) -> bool
    {
        return item.name.toLowerCase().contains(q)
            || item.id.toLowerCase().contains(q)
            || item.category.toLowerCase().contains(q)
            || item.subCategory.toLowerCase().contains(q)
            || item.hint.toLowerCase().contains(q);
    };

    const std::vector<CatalogItem> hwItems = {
        { "hw-drum",          "Moduli", "Batteria USB",         "Hardware", "Trigger 4 pad + rimshot",        MiMOLookAndFeel::crayonOchre, false, true, {} },
        { "hw-mic",           "Moduli", "Microfono Voce",       "Hardware", "Audio IN + soglia VOX",          MiMOLookAndFeel::crayonSage,  false, true, {} },
        { "hw-eye",           "Vision", "Modulo Mani AI",       "MediaPipe", "Tracking mani 3D DX/SX",        MiMOLookAndFeel::crayonCyan,  false, true, {} },
        { "hw-midi-keyboard", "Moduli", "Tastiera MIDI USB",    "MIDI / CV", "Mini-Tastiera 1 Ottava & Pitch CV", MiMOLookAndFeel::crayonLilac, false, true, {} },
        { "hw-midi-ctrl",     "Moduli", "Controller MIDI Macro","MIDI / CV", "4 Manopole CC & Trigger",       MiMOLookAndFeel::crayonPeach, false, true, {} },
    };
    for (const auto& it : hwItems)
        if (matchesQuery(it)) matches.push_back(it);

    for (const auto& sp : getSidebarVisionCardSpecs())
    {
        CatalogItem it { sp.id, "Vision", sp.dragName, "MediaPipe", sp.hint, sp.colour, false, true, {} };
        if (matchesQuery(it)) matches.push_back(std::move(it));
    }

    for (const auto& it : comp.instrumentCatalog)
        if (matchesQuery(it)) matches.push_back(it);
    for (const auto& it : comp.effectCatalog)
        if (matchesQuery(it)) matches.push_back(it);
    for (const auto& it : comp.utilityCatalog)
        if (matchesQuery(it)) matches.push_back(it);

    for (const auto& d : mimo::dsp::PluginHostManager::instance().getKnownPlugins())
    {
        CatalogItem it {
            "vst3-" + d.identifier,
            d.isInstrument ? "STRUMENTI" : "EFFETTI",
            d.name,
            "VST3",
            d.vendor.isNotEmpty() ? d.vendor : "Plugin VST3 Locale",
            d.isInstrument ? MiMOLookAndFeel::crayonPeach : MiMOLookAndFeel::crayonCyan,
            false,
            true,
            {}
        };
        if (matchesQuery(it)) matches.push_back(std::move(it));
    }
    return matches;
}

juce::Rectangle<float> SidebarComponent::getIntegratedBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto header = getIntegratedHeaderBounds(compWidth, compHeight, sidebarScrollY);
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), cameraSettingsOpen ? 510.0f : 430.0f };
}
juce::Rectangle<float> SidebarComponent::getDrumSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + 11.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getMicSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + 59.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getCameraSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + 107.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getCameraSettingsButtonBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 62.0f, body.getY() + 117.0f, 34.0f, 22.0f };
}

juce::Rectangle<float> SidebarComponent::getCameraModePillBounds(int compWidth, int compHeight, float sidebarScrollY, int modeIdx)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, true);
    const float cardX = body.getX() + 8.0f;
    const float camY = body.getY() + 106.0f;
    if (modeIdx == 0) return { cardX + 66.0f,  camY + 46.0f, 62.0f, 18.0f };
    if (modeIdx == 1) return { cardX + 132.0f, camY + 46.0f, 44.0f, 18.0f };
    return { cardX + 180.0f, camY + 46.0f, 78.0f, 18.0f };
}

juce::Rectangle<float> SidebarComponent::getCameraMirrorCheckboxBounds(int compWidth, int compHeight, float sidebarScrollY)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, true);
    const float cardX = body.getX() + 8.0f;
    const float cardW = body.getWidth() - 16.0f;
    const float camY = body.getY() + 106.0f;
    return { cardX + 10.0f, camY + 70.0f, cardW - 20.0f, 16.0f };
}

juce::Rectangle<float> SidebarComponent::getInstrumentsHeaderBounds(const MainComponent& comp)
{
    return getInstrumentsHeaderBounds(comp.getWidth(), comp.getHeight(), comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
}

juce::Rectangle<float> SidebarComponent::getInstrumentsHeaderBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen)
{
    const float x = static_cast<float>(compWidth - 300);
    const auto integH = getIntegratedHeaderBounds(compWidth, compHeight, sidebarScrollY);
    float y = integH.getBottom();
    if (integratedOpen)
    {
        const auto integB = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
        y = integB.getBottom();
    }
    y += 10.0f;
    return { x, y, 284.0f, 32.0f };
}

float SidebarComponent::getCategoryBodyHeight(const std::vector<CatalogItem>& catalog, const MainComponent& comp, bool isInstSection)
{
    if (catalog.empty()) return 0.0f;

    std::vector<juce::String> subCats;
    for (const auto& item : catalog)
    {
        const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
        if (std::find(subCats.begin(), subCats.end(), cat) == subCats.end())
            subCats.push_back(cat);
    }

    const auto singleVoices = PresetCatalog::getDrumSingleVoices();
    float h = 6.0f;

    for (const auto& sc : subCats)
    {
        h += 26.0f; // Header sottocartella
        if (comp.isSubFolderOpen(sc))
        {
            for (const auto& item : catalog)
            {
                const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                if (cat == sc)
                {
                    h += 42.0f;
                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                    {
                        h += static_cast<float>(singleVoices.size()) * 38.0f;
                    }
                }
            }
            h += 4.0f;
        }
        else
        {
            h += 4.0f;
        }
    }
    h += 6.0f;
    return h;
}

juce::Rectangle<float> SidebarComponent::getInstrumentsBodyBounds(const MainComponent& comp)
{
    const auto header = getInstrumentsHeaderBounds(comp.getWidth(), comp.getHeight(), comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
    const float h = getCategoryBodyHeight(comp.instrumentCatalog, comp, true);
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getInstrumentsBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, size_t instrumentCount)
{
    const auto header = getInstrumentsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen);
    const float count = static_cast<float>(instrumentCount);
    const float h = count * 42.0f + 8.0f;
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getEffectsHeaderBounds(const MainComponent& comp)
{
    const auto instH = getInstrumentsHeaderBounds(comp.getWidth(), comp.getHeight(), comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
    float y = instH.getBottom();
    if (comp.instrumentsSectionOpen)
    {
        const auto instB = getInstrumentsBodyBounds(comp);
        y = instB.getBottom();
    }
    y += 10.0f;
    return { instH.getX(), y, 284.0f, 32.0f };
}

juce::Rectangle<float> SidebarComponent::getEffectsHeaderBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount)
{
    const auto instH = getInstrumentsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen);
    float y = instH.getBottom();
    if (instOpen)
    {
        const auto instB = getInstrumentsBodyBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instrumentCount);
        y = instB.getBottom();
    }
    y += 10.0f;
    return { instH.getX(), y, 284.0f, 32.0f };
}

juce::Rectangle<float> SidebarComponent::getEffectsBodyBounds(const MainComponent& comp)
{
    const auto header = getEffectsHeaderBounds(comp);
    const float h = getCategoryBodyHeight(comp.effectCatalog, comp, false);
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getEffectsBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount, size_t effectCount)
{
    const auto header = getEffectsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount);
    const float count = static_cast<float>(effectCount);
    const float h = count * 42.0f + 8.0f;
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesHeaderBounds(const MainComponent& comp)
{
    const auto fxH = getEffectsHeaderBounds(comp);
    float y = fxH.getBottom();
    if (comp.effectsSectionOpen)
    {
        const auto fxB = getEffectsBodyBounds(comp);
        y = fxB.getBottom();
    }
    y += 10.0f;
    return { fxH.getX(), y, 284.0f, 32.0f };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesHeaderBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount, bool fxOpen, size_t effectCount)
{
    const auto fxH = getEffectsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount);
    float y = fxH.getBottom();
    if (fxOpen)
    {
        const auto fxB = getEffectsBodyBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount, effectCount);
        y = fxB.getBottom();
    }
    y += 10.0f;
    return { fxH.getX(), y, 284.0f, 32.0f };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesBodyBounds(const MainComponent& comp)
{
    const auto header = getUtilitiesHeaderBounds(comp);
    const float h = getCategoryBodyHeight(comp.utilityCatalog, comp, false);
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount, bool fxOpen, size_t effectCount, size_t utilCount)
{
    const auto header = getUtilitiesHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount, fxOpen, effectCount);
    const float count = static_cast<float>(utilCount);
    const float h = count * 42.0f + 8.0f;
    return { header.getX(), header.getBottom() + 4.0f, header.getWidth(), h };
}

float SidebarComponent::getSidebarContentHeight(const MainComponent& comp)
{
    float h = 0.0f;
    h += 32.0f + 4.0f + (comp.integratedSectionOpen ? (comp.cameraSettingsOpen ? 390.0f : 310.0f) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (comp.instrumentsSectionOpen ? getCategoryBodyHeight(comp.instrumentCatalog, comp, true) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (comp.effectsSectionOpen ? getCategoryBodyHeight(comp.effectCatalog, comp, false) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (comp.utilitiesSectionOpen ? getCategoryBodyHeight(comp.utilityCatalog, comp, false) : 0.0f) + 24.0f;
    return h;
}

float SidebarComponent::getSidebarContentHeight(bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instCount, bool fxOpen, size_t fxCount, bool utilOpen, size_t utilCount)
{
    float h = 0.0f;
    h += 32.0f + 4.0f + (integratedOpen ? (cameraSettingsOpen ? 390.0f : 310.0f) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (instOpen ? (static_cast<float>(instCount) * 42.0f + 8.0f) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (fxOpen ? (static_cast<float>(fxCount) * 42.0f + 8.0f) : 0.0f) + 10.0f;
    h += 32.0f + 4.0f + (utilOpen ? (static_cast<float>(utilCount) * 42.0f + 8.0f) : 0.0f) + 24.0f;
    return h;
}

float SidebarComponent::getSidebarMaxScroll(int compHeight, float contentHeight)
{
    const float viewportH = static_cast<float>(compHeight) - 90.0f - 16.0f;
    return std::max(0.0f, contentHeight - viewportH);
}

juce::Rectangle<float> SidebarComponent::getSidebarViewportBounds(int compWidth, int compHeight)
{
    const float x = static_cast<float>(compWidth - 308);
    const float y = 88.0f;
    const float w = 308.0f;
    const float h = std::max(10.0f, static_cast<float>(compHeight) - 88.0f);
    return { x, y, w, h };
}

// =============================================================================
// Rendering della Sidebar Destra
// =============================================================================

void SidebarComponent::paintRightSidebar(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();

    // 1. Quadratino con freccina a sinistra
    const auto toggleRect = getSidebarToggleBounds(w, h, comp.sidebarOpen);
    MiMOLookAndFeel::drawSketchBox(g, toggleRect, 301,
                                   comp.sidebarOpen ? MiMOLookAndFeel::paperCard : MiMOLookAndFeel::crayonOchre,
                                   comp.sidebarOpen ? 0.35f : 0.65f, juce::Colours::transparentBlack, 1.6f);

    {
        const float cx = toggleRect.getCentreX();
        const float cy = toggleRect.getCentreY();
        juce::Path p;
        if (comp.sidebarOpen)
        {
            p.addTriangle(cx - 3.5f, cy - 5.5f, cx - 3.5f, cy + 5.5f, cx + 4.5f, cy);
        }
        else
        {
            p.addTriangle(cx + 3.5f, cy - 5.5f, cx + 3.5f, cy + 5.5f, cx - 4.5f, cy);
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.fillPath(p);
    }

    if (!comp.sidebarOpen)
        return;

    // 2. Pulsante Fotocamera Polaroid
    const auto camBtn = getCameraButtonBounds(w, h, comp.sidebarOpen);
    MiMOLookAndFeel::drawSketchBox(g, camBtn, 302, MiMOLookAndFeel::crayonOchre, 0.60f, juce::Colours::transparentBlack, 1.8f);
    const juce::Point<float> c = camBtn.getCentre();
    MiMOLookAndFeel::drawCameraIcon(g, { c.x - 14.0f, c.y - 11.0f, 28.0f, 22.0f });

    // 3. Pulsante Ingranaggio Impostazioni
    const auto gearBtn = getSettingsButtonBounds(w, h, comp.sidebarOpen);
    MiMOLookAndFeel::drawSketchBox(g, gearBtn, 304,
                                   comp.settingsOpen ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperCard,
                                   comp.settingsOpen ? 0.60f : 0.35f, juce::Colours::transparentBlack, 1.6f);

    {
        const float gx = gearBtn.getCentreX();
        const float gy = gearBtn.getCentreY();
        const float rOut = 9.0f;
        const float rIn = 6.0f;
        juce::Path gear;
        for (int tooth = 0; tooth < 8; ++tooth)
        {
            const float a0 = static_cast<float>(tooth) * juce::MathConstants<float>::twoPi / 8.0f;
            const float a1 = a0 + 0.35f;
            const float a2 = a0 + juce::MathConstants<float>::twoPi / 8.0f * 0.5f;
            const float a3 = a2 + 0.35f;

            if (tooth == 0)
                gear.startNewSubPath(gx + rIn * std::cos(a0), gy + rIn * std::sin(a0));
            else
                gear.lineTo(gx + rIn * std::cos(a0), gy + rIn * std::sin(a0));

            gear.lineTo(gx + rOut * std::cos(a1), gy + rOut * std::sin(a1));
            gear.lineTo(gx + rOut * std::cos(a2), gy + rOut * std::sin(a2));
            gear.lineTo(gx + rIn * std::cos(a3), gy + rIn * std::sin(a3));
        }
        gear.closeSubPath();
        g.setColour(comp.settingsOpen ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::fountainInk);
        g.strokePath(gear, juce::PathStrokeType(1.6f));
        g.drawEllipse(gx - 3.0f, gy - 3.0f, 6.0f, 6.0f, 1.4f);
    }

    // 3b. Barra di Ricerca Plugin / Moduli (sticky)
    {
        const auto sBox = getSidebarSearchBounds(w, h);
        const bool hasQ = comp.sidebarSearchQuery.isNotEmpty();
        MiMOLookAndFeel::drawSketchBox(
            g, sBox, 309,
            comp.sidebarSearchFocused ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::paperBg.darker(0.03f),
            0.95f,
            comp.sidebarSearchFocused ? MiMOLookAndFeel::crayonCyan : juce::Colours::transparentBlack,
            comp.sidebarSearchFocused ? 2.0f : 1.3f
        );
        g.setColour(hasQ ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(11.5f, hasQ ? juce::Font::bold : juce::Font::plain));
        const juce::String disp = hasQ
            ? comp.sidebarSearchQuery + (comp.sidebarSearchFocused ? "|" : "")
            : (comp.sidebarSearchFocused ? "Scrivi per cercare...|" : "Cerca plugin, synth, FX, AI...");
        g.drawText(disp,
                   static_cast<int>(sBox.getX() + 10), static_cast<int>(sBox.getY()),
                   static_cast<int>(sBox.getWidth() - (hasQ ? 34 : 16)), static_cast<int>(sBox.getHeight()),
                   juce::Justification::centredLeft, true);

        if (hasQ)
        {
            const auto clr = getSidebarSearchClearBounds(w, h);
            g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(0.25f));
            g.fillRoundedRectangle(clr, 5.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText("X", clr.toNearestInt(), juce::Justification::centred);
        }
    }

    // 4. Clip Region e Viewport di Scorrimento
    const auto viewportBounds = getSidebarViewportBounds(w, h);
    juce::Graphics::ScopedSaveState clipState(g);
    g.reduceClipRegion(viewportBounds.toNearestInt());

    if (comp.sidebarSearchQuery.trim().isNotEmpty())
    {
        const auto matches = collectFilteredSidebarItems(comp);
        if (matches.empty())
        {
            juce::Rectangle<float> emptyCard(static_cast<float>(w - 300), 94.0f, 284.0f, 74.0f);
            MiMOLookAndFeel::drawSketchBox(g, emptyCard, 319, MiMOLookAndFeel::paperBg, 0.85f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(11.5f, juce::Font::bold));
            g.drawText("Nessun plugin trovato per \"" + comp.sidebarSearchQuery.trim() + "\"",
                       static_cast<int>(emptyCard.getX() + 10), static_cast<int>(emptyCard.getY() + 10),
                       static_cast<int>(emptyCard.getWidth() - 20), 22, juce::Justification::centred, true);

            juce::Rectangle<float> resetBtn(emptyCard.getCentreX() - 58.0f, emptyCard.getY() + 38.0f, 116.0f, 24.0f);
            MiMOLookAndFeel::drawSketchBox(g, resetBtn, 320, MiMOLookAndFeel::crayonCyan, 0.55f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.5f, juce::Font::bold));
            g.drawText("Reset ricerca", resetBtn.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(juce::String(static_cast<int>(matches.size())) + " risultati (trascina sul canvas)",
                       w - 298, static_cast<int>(90.0f - comp.sidebarScrollY), 280, 16, juce::Justification::centredLeft);

            float cy = 110.0f - comp.sidebarScrollY;
            for (size_t i = 0; i < matches.size(); ++i)
            {
                const auto& item = matches[i];
                juce::Rectangle<float> card(static_cast<float>(w - 300), cy, 284.0f, 40.0f);
                if (card.getBottom() >= viewportBounds.getY() && card.getY() <= viewportBounds.getBottom())
                {
                    MiMOLookAndFeel::drawSketchBox(g, card, 330 + static_cast<int>(i), item.colour, 0.52f, juce::Colours::transparentBlack, 1.3f);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.5f, juce::Font::bold));
                    g.drawText(item.name, static_cast<int>(card.getX() + 10), static_cast<int>(card.getY() + 3), 196, 18, juce::Justification::centredLeft, true);

                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.5f, juce::Font::plain));
                    g.drawText(item.hint, static_cast<int>(card.getX() + 10), static_cast<int>(card.getY() + 20), 210, 16, juce::Justification::centredLeft, true);

                    juce::Rectangle<float> badge(card.getRight() - 72.0f, card.getY() + 10.0f, 64.0f, 20.0f);
                    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.75f));
                    g.fillRoundedRectangle(badge, 5.0f);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(8.5f, juce::Font::bold));
                    g.drawText(item.subCategory.isNotEmpty() ? item.subCategory : item.category, badge.toNearestInt(), juce::Justification::centred, true);
                }
                cy += 46.0f;
            }
        }
        return;
    }

    // Sezione 0: Moduli Integrati (Famiglia Input & Sensori: Ciano #0EA5E9 / #38BDF8)
    {
        const auto hdr = getIntegratedHeaderBounds(w, h, comp.sidebarScrollY);
        MiMOLookAndFeel::drawSketchBox(g, hdr, 310, MiMOLookAndFeel::familyInput, 0.24f, juce::Colours::transparentBlack, 1.6f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText(comp.integratedSectionOpen ? "v  HARDWARE & VISION AI (14)" : ">  HARDWARE & VISION AI (14)",
                   static_cast<int>(hdr.getX() + 10), static_cast<int>(hdr.getY()), static_cast<int>(hdr.getWidth() - 20), static_cast<int>(hdr.getHeight()),
                   juce::Justification::centredLeft);

        if (comp.integratedSectionOpen)
        {
            const auto body = getIntegratedBodyBounds(w, h, comp.sidebarScrollY, comp.cameraSettingsOpen);
            MiMOLookAndFeel::drawSketchBox(g, body, 311, MiMOLookAndFeel::paperBg, 0.50f, juce::Colours::transparentBlack, 1.2f);

            const float cardX = body.getX() + 8.0f;
            const float cardW = body.getWidth() - 16.0f;

            // Scheda 1: Modulo Pad Percussivi Piezo
            const float drumY = body.getY() + 6.0f;
            juce::Rectangle<float> drumCard(cardX, drumY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, drumCard, 312, MiMOLookAndFeel::familyInput, 0.18f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Modulo Pad Piezo", static_cast<int>(cardX + 10), static_cast<int>(drumY + 6), static_cast<int>(cardW - 40), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("1-5 Sensori I2C / Trigger QWER", static_cast<int>(cardX + 10), static_cast<int>(drumY + 23), static_cast<int>(cardW - 40), 14, juce::Justification::centredLeft);
            if (comp.isDrumInCanvas())
            {
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillEllipse(drumCard.getRight() - 20.0f, drumY + 17.0f, 10.0f, 10.0f);
            }

            // Scheda 2: Microfono Reale del Laptop
            const float micY = body.getY() + 56.0f;
            juce::Rectangle<float> micCard(cardX, micY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, micCard, 314, MiMOLookAndFeel::familyInput, 0.18f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Microfono Laptop", static_cast<int>(cardX + 10), static_cast<int>(micY + 6), static_cast<int>(cardW - 40), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText(comp.getMicDeviceLabel(), static_cast<int>(cardX + 10), static_cast<int>(micY + 23), static_cast<int>(cardW - 40), 14, juce::Justification::centredLeft);
            if (comp.isMicInCanvas())
            {
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillEllipse(micCard.getRight() - 20.0f, micY + 17.0f, 10.0f, 10.0f);
            }

            // Scheda 3: MiMO Vision — Mani AI (Webcam / Camo)
            const float camY = body.getY() + 106.0f;
            juce::Rectangle<float> camCard(cardX, camY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, camCard, 316, MiMOLookAndFeel::familyInput, 0.18f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("MiMO Vision — Mani AI", static_cast<int>(cardX + 10), static_cast<int>(camY + 6), static_cast<int>(cardW - 75), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText(comp.getCameraDeviceLabel(), static_cast<int>(cardX + 10), static_cast<int>(camY + 23), static_cast<int>(cardW - 75), 14, juce::Justification::centredLeft);

            // Pulsante Opzioni Fotocamera
            juce::Rectangle<float> camOptBtn(camCard.getRight() - 62.0f, camY + 11.0f, 34.0f, 22.0f);
            MiMOLookAndFeel::drawSketchBox(g, camOptBtn, 319, comp.cameraSettingsOpen ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                           comp.cameraSettingsOpen ? 0.70f : 0.40f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText(comp.cameraSettingsOpen ? juce::String(juce::CharPointer_UTF8("▲")) : juce::String("OPZ"), camOptBtn.toNearestInt(), juce::Justification::centred);

            if (comp.isAnyHandModuleInCanvas())
            {
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillEllipse(camCard.getRight() - 18.0f, camY + 17.0f, 10.0f, 10.0f);
            }

            if (comp.cameraSettingsOpen)
            {
                g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.25f));
                g.drawLine(cardX + 6.0f, camY + 44.0f, cardX + cardW - 6.0f, camY + 44.0f, 1.0f);

                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.5f, juce::Font::bold));
                g.drawText(juce::String(juce::CharPointer_UTF8("Modalità:")), static_cast<int>(cardX + 8), static_cast<int>(camY + 48), 54, 16, juce::Justification::centredLeft);

                const char* modeNames[3] = { "Movimento", "Luce", "Presenza" };
                for (int m = 0; m < 3; ++m)
                {
                    const auto pill = getCameraModePillBounds(w, h, comp.sidebarScrollY, m);
                    const bool isSel = (static_cast<int>(comp.cameraTrackingMode) == m);
                    MiMOLookAndFeel::drawSketchBox(g, pill, 320 + m, isSel ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                                   isSel ? 0.65f : 0.40f);
                    g.setColour(isSel ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.0f, isSel ? juce::Font::bold : juce::Font::plain));
                    g.drawText(modeNames[m], pill.toNearestInt(), juce::Justification::centred);
                }

                const auto mirBox = getCameraMirrorCheckboxBounds(w, h, comp.sidebarScrollY);
                juce::Rectangle<float> chk(mirBox.getX(), mirBox.getY() + 1.0f, 14.0f, 14.0f);
                MiMOLookAndFeel::drawSketchBox(g, chk, 325, comp.cameraMirror ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                               comp.cameraMirror ? 0.70f : 0.35f);
                if (comp.cameraMirror)
                {
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(10.0f, juce::Font::bold));
                    g.drawText("v", chk.toNearestInt(), juce::Justification::centred);
                }
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.0f, juce::Font::plain));
                g.drawText("Specchia orizzontalmente (Mirror)", static_cast<int>(mirBox.getX() + 20), static_cast<int>(mirBox.getY()),
                           static_cast<int>(mirBox.getWidth() - 20), 16, juce::Justification::centredLeft);
            }

            // Moduli Vision AI (Volto, Corpo Intero & Gesture Categorizzate ON/OFF) — trascinabili nel Canvas
            const float faceGridY = camY + (comp.cameraSettingsOpen ? 128.0f : 50.0f);
            const auto& vSpecs = getSidebarVisionCardSpecs();
            for (int fi = 0; fi < static_cast<int>(vSpecs.size()); ++fi)
            {
                const auto fCard = getSidebarVisionCardBounds(cardX, cardW, faceGridY, fi);
                const bool isIn = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                              [&](const CanvasNode& n) { return n.id == vSpecs[static_cast<size_t>(fi)].id; });
                MiMOLookAndFeel::drawSketchBox(g, fCard, 330 + fi, vSpecs[static_cast<size_t>(fi)].colour, isIn ? 0.58f : 0.30f, juce::Colours::transparentBlack, 1.1f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.8f, juce::Font::bold));
                g.drawText(vSpecs[static_cast<size_t>(fi)].title, static_cast<int>(fCard.getX() + 6), static_cast<int>(fCard.getY()),
                           static_cast<int>(fCard.getWidth() - 20), 28, juce::Justification::centredLeft, true);
                if (isIn)
                {
                    g.setColour(MiMOLookAndFeel::crayonSage);
                    g.fillEllipse(fCard.getRight() - 13.0f, fCard.getY() + 10.0f, 8.0f, 8.0f);
                }
            }

            const float extraBaseY = faceGridY + 166.0f;

            // Scheda 4: Tastiera MIDI USB
            const float kbdY = extraBaseY;
            juce::Rectangle<float> kbdCard(cardX, kbdY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, kbdCard, 317, MiMOLookAndFeel::crayonLilac, 0.38f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Tastiera MIDI USB", static_cast<int>(cardX + 10), static_cast<int>(kbdY + 6), static_cast<int>(cardW - 40), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("Mini-Tastiera 1 Ottava & Pitch CV", static_cast<int>(cardX + 10), static_cast<int>(kbdY + 23), static_cast<int>(cardW - 40), 14, juce::Justification::centredLeft);

            bool isKbdIn = false;
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-keyboard")) { isKbdIn = true; break; }
            if (isKbdIn)
            {
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillEllipse(kbdCard.getRight() - 20.0f, kbdY + 17.0f, 10.0f, 10.0f);
            }

            // Scheda 5: Controller MIDI Macro
            const float ctrlY = extraBaseY + 50.0f;
            juce::Rectangle<float> ctrlCard(cardX, ctrlY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, ctrlCard, 318, MiMOLookAndFeel::crayonPeach, 0.38f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Controller Fader Macro", static_cast<int>(cardX + 10), static_cast<int>(ctrlY + 6), static_cast<int>(cardW - 40), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("4 Fader CC per Modulazione CV", static_cast<int>(cardX + 10), static_cast<int>(ctrlY + 23), static_cast<int>(cardW - 40), 14, juce::Justification::centredLeft);

            bool isCtrlIn = false;
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-controller")) { isCtrlIn = true; break; }
            if (isCtrlIn)
            {
                g.setColour(MiMOLookAndFeel::crayonSage);
                g.fillEllipse(ctrlCard.getRight() - 20.0f, ctrlY + 17.0f, 10.0f, 10.0f);
            }
        }
    }

    auto paintCatalogSection = [&](const std::vector<CatalogItem>& catalog, juce::Rectangle<float> body, bool isInstSection, int seedBase, juce::Colour sectionFamilyCol)
    {
        MiMOLookAndFeel::drawSketchBox(g, body, seedBase, MiMOLookAndFeel::paperBg, 0.50f, juce::Colours::transparentBlack, 1.2f);

        std::vector<juce::String> subCats;
        for (const auto& item : catalog)
        {
            const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
            if (std::find(subCats.begin(), subCats.end(), cat) == subCats.end())
                subCats.push_back(cat);
        }

        const auto singleVoices = PresetCatalog::getDrumSingleVoices();
        float cy = body.getY() + 6.0f;

        for (size_t scIdx = 0; scIdx < subCats.size(); ++scIdx)
        {
            const juce::String& sc = subCats[scIdx];
            const bool isOpen = comp.isSubFolderOpen(sc);

            int countInSub = 0;
            for (const auto& item : catalog)
                if ((item.category.isNotEmpty() ? item.category : "Altro") == sc)
                    countInSub++;

            juce::Rectangle<float> folderHdr(body.getX() + 6.0f, cy, body.getWidth() - 12.0f, 24.0f);
            MiMOLookAndFeel::drawSketchBox(g, folderHdr, seedBase + 50 + static_cast<int>(scIdx),
                                           sectionFamilyCol, isOpen ? 0.20f : 0.14f,
                                           juce::Colours::transparentBlack, 1.1f);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.5f, juce::Font::bold));
            const juce::String fldTxt = (isOpen ? "[-] " : "[+] ") + sc + " (" + juce::String(countInSub) + ")";
            g.drawText(fldTxt, static_cast<int>(folderHdr.getX() + 8), static_cast<int>(folderHdr.getY()),
                       static_cast<int>(folderHdr.getWidth() - 16), static_cast<int>(folderHdr.getHeight()),
                       juce::Justification::centredLeft);

            cy += 28.0f;

            if (isOpen)
            {
                for (const auto& item : catalog)
                {
                    const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                    if (cat != sc) continue;

                    juce::Rectangle<float> itemCard(body.getX() + 10.0f, cy, body.getWidth() - 20.0f, 36.0f);
                    const int textMaxW = (isInstSection && item.id == "ins-drum-analog")
                                         ? static_cast<int>(itemCard.getWidth() - 95)
                                         : static_cast<int>(itemCard.getWidth() - 16);
                    MiMOLookAndFeel::drawSketchBox(g, itemCard, item.id.hashCode(), item.colour, 0.45f);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.5f, juce::Font::bold));
                    g.drawText(item.name, static_cast<int>(itemCard.getX() + 8), static_cast<int>(itemCard.getY() + 3), textMaxW, 16, juce::Justification::centredLeft);
                    g.setColour(MiMOLookAndFeel::inkMuted);
                    g.setFont(juce::Font(9.0f, juce::Font::plain));
                    const juce::String hintStr = item.hint.isNotEmpty() ? item.hint : (item.category + " (" + item.engine + ")");
                    g.drawText(hintStr, static_cast<int>(itemCard.getX() + 8), static_cast<int>(itemCard.getY() + 18), textMaxW, 14, juce::Justification::centredLeft);

                    if (isInstSection && item.id == "ins-drum-analog")
                    {
                        juce::Rectangle<float> dropBtn(itemCard.getRight() - 86.0f, itemCard.getY() + 7.0f, 78.0f, 22.0f);
                        MiMOLookAndFeel::drawSketchBox(g, dropBtn, 332, comp.drumVoicesDropdownOpen ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperCard,
                                                       comp.drumVoicesDropdownOpen ? 0.85f : 0.75f);
                        g.setColour(MiMOLookAndFeel::fountainInk);
                        g.setFont(juce::Font(9.0f, juce::Font::bold));
                        g.drawText(comp.drumVoicesDropdownOpen ? "v Voci (8)" : "> Voci (8)", dropBtn.toNearestInt(), juce::Justification::centred);
                    }

                    cy += 42.0f;

                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                    {
                        for (const auto& sv : singleVoices)
                        {
                            juce::Rectangle<float> svCard(body.getX() + 20.0f, cy, body.getWidth() - 30.0f, 32.0f);
                            MiMOLookAndFeel::drawSketchBox(g, svCard, sv.id.hashCode(), sv.colour, 0.35f);
                            g.setColour(MiMOLookAndFeel::fountainInk);
                            g.setFont(juce::Font(10.5f, juce::Font::bold));
                            g.drawText("- " + sv.name, static_cast<int>(svCard.getX() + 6), static_cast<int>(svCard.getY() + 2), static_cast<int>(svCard.getWidth() - 60), 15, juce::Justification::centredLeft);
                            g.setColour(MiMOLookAndFeel::inkMuted);
                            g.setFont(juce::Font(8.5f, juce::Font::plain));
                            g.drawText(sv.hint, static_cast<int>(svCard.getX() + 12), static_cast<int>(svCard.getY() + 16), static_cast<int>(svCard.getWidth() - 60), 13, juce::Justification::centredLeft);

                            juce::Rectangle<float> svPill(svCard.getRight() - 44.0f, svCard.getY() + 5.0f, 38.0f, 20.0f);
                            MiMOLookAndFeel::drawSketchBox(g, svPill, sv.id.hashCode() + 2, MiMOLookAndFeel::paperCard, 0.40f);
                            g.setColour(MiMOLookAndFeel::fountainInk);
                            g.setFont(juce::Font(8.0f, juce::Font::bold));
                            g.drawText("Voce", svPill.toNearestInt(), juce::Justification::centred);

                            cy += 38.0f;
                        }
                    }
                }
                cy += 4.0f;
            }
            else
            {
                cy += 4.0f;
            }
        }
    };

    // Sezione 1: Catalogo Strumenti Sonori (Famiglia Corallo #E05A47 / #F27464)
    {
        const auto hdr = getInstrumentsHeaderBounds(w, h, comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
        MiMOLookAndFeel::drawSketchBox(g, hdr, 330, MiMOLookAndFeel::familyInstrument, 0.24f, juce::Colours::transparentBlack, 1.6f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        const juce::String instHdrTxt = (comp.instrumentsSectionOpen ? "v  STRUMENTI SONORI (" : ">  STRUMENTI SONORI (")
                                        + juce::String(comp.instrumentCatalog.size()) + ")";
        g.drawText(instHdrTxt,
                   static_cast<int>(hdr.getX() + 10), static_cast<int>(hdr.getY()), static_cast<int>(hdr.getWidth() - 20), static_cast<int>(hdr.getHeight()),
                   juce::Justification::centredLeft);

        if (comp.instrumentsSectionOpen)
        {
            const auto body = getInstrumentsBodyBounds(comp);
            paintCatalogSection(comp.instrumentCatalog, body, true, 331, MiMOLookAndFeel::familyInstrument);
        }
    }

    // Sezione 2: Catalogo Effetti & Filtri (Famiglia Viola #8B5CF6 / #A78BFA)
    {
        const auto hdr = getEffectsHeaderBounds(comp);
        MiMOLookAndFeel::drawSketchBox(g, hdr, 340, MiMOLookAndFeel::familyEffect, 0.24f, juce::Colours::transparentBlack, 1.6f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        const juce::String fxHdrTxt = (comp.effectsSectionOpen ? "v  EFFETTI & FILTRI (" : ">  EFFETTI & FILTRI (")
                                      + juce::String(comp.effectCatalog.size()) + ")";
        g.drawText(fxHdrTxt,
                   static_cast<int>(hdr.getX() + 10), static_cast<int>(hdr.getY()), static_cast<int>(hdr.getWidth() - 20), static_cast<int>(hdr.getHeight()),
                   juce::Justification::centredLeft);

        if (comp.effectsSectionOpen)
        {
            const auto body = getEffectsBodyBounds(comp);
            paintCatalogSection(comp.effectCatalog, body, false, 341, MiMOLookAndFeel::familyEffect);
        }
    }

    // Sezione 3: Catalogo Buddy & Utility (Famiglia Ocra/Ambra #D99B26 / #F4B942)
    {
        const auto hdr = getUtilitiesHeaderBounds(comp);
        MiMOLookAndFeel::drawSketchBox(g, hdr, 350, MiMOLookAndFeel::familyTempo, 0.24f, juce::Colours::transparentBlack, 1.6f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        const juce::String utHdrTxt = (comp.utilitiesSectionOpen ? "v  BUDDY & UTILITY (" : ">  BUDDY & UTILITY (")
                                      + juce::String(comp.utilityCatalog.size()) + ")";
        g.drawText(utHdrTxt,
                   static_cast<int>(hdr.getX() + 10), static_cast<int>(hdr.getY()), static_cast<int>(hdr.getWidth() - 20), static_cast<int>(hdr.getHeight()),
                   juce::Justification::centredLeft);

        if (comp.utilitiesSectionOpen)
        {
            const auto body = getUtilitiesBodyBounds(comp);
            paintCatalogSection(comp.utilityCatalog, body, false, 351, MiMOLookAndFeel::familyTempo);
        }
    }

    // 5. Barra di scorrimento laterale pastello
    const float contentH = getSidebarContentHeight(comp);
    const float maxScroll = getSidebarMaxScroll(h, contentH);
    if (maxScroll > 0.0f)
    {
        const float sbX = static_cast<float>(w - 8);
        const float sbY = viewportBounds.getY() + 4.0f;
        const float sbH = viewportBounds.getHeight() - 8.0f;
        const float thumbH = std::max(24.0f, sbH * (viewportBounds.getHeight() / contentH));
        const float thumbY = sbY + (comp.sidebarScrollY / maxScroll) * (sbH - thumbH);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.20f));
        g.fillRoundedRectangle(sbX, sbY, 4.0f, sbH, 2.0f);
        g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(0.75f));
        g.fillRoundedRectangle(sbX, thumbY, 4.0f, thumbH, 2.0f);
    }

    // 6. Pannello Popup Impostazioni
    if (comp.settingsOpen)
        paintSettingsPanel(g, comp);
}

void SidebarComponent::paintSettingsPanel(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const auto panel = getSettingsPanelBounds(w, h);

    MiMOLookAndFeel::drawSketchBox(g, panel, 850, MiMOLookAndFeel::crayonCyan, 0.20f,
                                   MiMOLookAndFeel::crayonCyan, 2.0f, false, MiMOLookAndFeel::paperBg);

    // 1. Header Impostazioni
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("IMPOSTAZIONI HUB", static_cast<int>(panel.getX() + 14), static_cast<int>(panel.getY() + 10), 180, 20, juce::Justification::centredLeft);

    // Tasto X chiudi
    juce::Rectangle<float> closeBtn(panel.getRight() - 28.0f, panel.getY() + 8.0f, 20.0f, 20.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    // 2. Pulsante Modalita Giorno / Notte
    juce::Rectangle<float> themeBtn(panel.getX() + 14.0f, panel.getY() + 34.0f, panel.getWidth() - 28.0f, 32.0f);
    MiMOLookAndFeel::drawSketchBox(g, themeBtn, 855,
                                   comp.isDarkMode ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::crayonOchre, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawText(comp.isDarkMode ? "Modalita Notte [N] (Attiva)" : "Modalita Giorno [N] (Attiva)",
               themeBtn.toNearestInt(), juce::Justification::centred);

    // 3. Sezione Volume Interno Applicazione
    const float curVol = comp.appMasterVolume.load();
    const int volPercent = static_cast<int>(std::round(curVol * 100.0f));
    const float volDb = juce::Decibels::gainToDecibels(curVol, -48.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("Volume Master Hub", static_cast<int>(panel.getX() + 14), static_cast<int>(panel.getY() + 74), 140, 18, juce::Justification::centredLeft);

    g.setColour(curVol > 1.05f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    const juce::String volStr = juce::String(volPercent) + "% (" + (volDb >= 0.0f ? "+" : "") + juce::String(volDb, 1) + " dB)";
    g.drawText(volStr, static_cast<int>(panel.getRight() - 14.0f - 120.0f), static_cast<int>(panel.getY() + 74), 120, 18, juce::Justification::centredRight);

    // Barra Traccia Volume
    const auto track = getSettingsVolumeTrackBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, track, 860, MiMOLookAndFeel::paperBg, 0.65f, juce::Colours::transparentBlack, 1.2f);

    const float norm = juce::jlimit(0.0f, 1.0f, curVol / 2.0f);
    const float fillW = track.getWidth() * norm;
    if (fillW > 1.0f)
    {
        juce::Rectangle<float> fillRect(track.getX(), track.getY(), fillW, track.getHeight());
        g.setColour(curVol > 1.05f ? MiMOLookAndFeel::crayonCherry.withAlpha(0.70f) : MiMOLookAndFeel::crayonSage.withAlpha(0.70f));
        g.fillRoundedRectangle(fillRect, 3.0f);
    }

    // Linea marcatore 100% (gain unitario nominale)
    const float unityX = track.getX() + track.getWidth() * 0.50f;
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawLine(unityX, track.getY() - 2.0f, unityX, track.getBottom() + 2.0f, 1.5f);

    // Cursore circolare pastello
    const float knobX = track.getX() + fillW;
    const float knobY = track.getCentreY();
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillEllipse(knobX - 8.0f, knobY - 8.0f, 16.0f, 16.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawEllipse(knobX - 8.0f, knobY - 8.0f, 16.0f, 16.0f, 1.6f);

    // 4. Pulsanti Rapidi Preset Volume
    auto drawPresetBtn = [&](juce::Rectangle<float> r, const juce::String& text, int id)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, id, MiMOLookAndFeel::paperCard, 0.40f, juce::Colours::transparentBlack, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText(text, r.toNearestInt(), juce::Justification::centred);
    };

    drawPresetBtn(getSettingsVolDownBtnBounds(w, h), "-10%", 870);
    drawPresetBtn(getSettingsVol100BtnBounds(w, h), "100%", 871);
    drawPresetBtn(getSettingsVol150BtnBounds(w, h), "Boost 150%", 872);
    drawPresetBtn(getSettingsVolUpBtnBounds(w, h), "+10%", 873);

    // 5. Pulsanti Scorciatoie & Legenda Colori (V4.1.2)
    juce::Rectangle<float> shortcutsBtn(panel.getX() + 14.0f, panel.getY() + 164.0f, (panel.getWidth() - 34.0f) * 0.5f, 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, shortcutsBtn, 888, MiMOLookAndFeel::familyInput, 0.30f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::bold));
    g.drawText("Scorciatoie...", shortcutsBtn.toNearestInt(), juce::Justification::centred);

    juce::Rectangle<float> legendBtn(shortcutsBtn.getRight() + 6.0f, panel.getY() + 164.0f, (panel.getWidth() - 34.0f) * 0.5f, 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, legendBtn, 887, MiMOLookAndFeel::familyTempo, 0.32f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::bold));
    g.drawText("Legenda Colori [L]", legendBtn.toNearestInt(), juce::Justification::centred);

    // 6. Sezione Scanner & Cartelle VST3 (Fase 15.2)
    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.35f));
    g.drawLine(panel.getX() + 14.0f, panel.getY() + 202.0f, panel.getRight() - 14.0f, panel.getY() + 202.0f, 1.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("PLUGIN ESTERNI (VST3)",
               static_cast<int>(panel.getX() + 14), static_cast<int>(panel.getY() + 208),
               static_cast<int>(panel.getWidth() - 28), 18, juce::Justification::centredLeft);

    auto& vstHost = mimo::dsp::PluginHostManager::instance();
    const auto searchPaths = vstHost.getSearchPaths();
    const auto knownPlugins = vstHost.getKnownPlugins();
    const bool isScanning = vstHost.isScanning();

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("Cartelle attive: " + juce::String(searchPaths.size()),
               static_cast<int>(panel.getX() + 14), static_cast<int>(panel.getY() + 230),
               160, 24, juce::Justification::centredLeft, true);

    juce::Rectangle<float> addVstDirBtn(panel.getRight() - 114.0f, panel.getY() + 228.0f, 100.0f, 26.0f);
    MiMOLookAndFeel::drawSketchBox(g, addVstDirBtn, 889, MiMOLookAndFeel::crayonPeach, 0.42f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::bold));
    g.drawText("+ Cartella...", addVstDirBtn.toNearestInt(), juce::Justification::centred);

    juce::Rectangle<float> scanVstBtn(panel.getX() + 14.0f, panel.getY() + 262.0f, 150.0f, 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, scanVstBtn, 890,
                                   isScanning ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonLilac, 0.48f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.8f, juce::Font::bold));
    g.drawText(isScanning ? "Stop Scansione" : "Scansiona VST3", scanVstBtn.toNearestInt(), juce::Justification::centred);

    juce::Rectangle<float> openMktBtn(scanVstBtn.getRight() + 8.0f, panel.getY() + 262.0f,
                                      panel.getRight() - 14.0f - (scanVstBtn.getRight() + 8.0f), 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, openMktBtn, 891, MiMOLookAndFeel::crayonMint, 0.44f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("Marketplace", openMktBtn.toNearestInt(), juce::Justification::centred);

    // Barra progresso o stato VST3 rilevati
    juce::Rectangle<float> statusArea(panel.getX() + 14.0f, panel.getY() + 298.0f, panel.getWidth() - 28.0f, 34.0f);
    if (isScanning)
    {
        const float prog = juce::jlimit(0.0f, 1.0f, vstHost.getScanProgress());
        juce::Rectangle<float> bar(statusArea.getX(), statusArea.getY(), statusArea.getWidth(), 8.0f);
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(bar, 4.0f);
        g.setColour(MiMOLookAndFeel::crayonLilac);
        g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * prog), 4.0f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(vstHost.getScanStatusText(),
                   static_cast<int>(statusArea.getX()), static_cast<int>(statusArea.getY() + 12),
                   static_cast<int>(statusArea.getWidth()), 18, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText("VST3 rilevati: " + juce::String(static_cast<int>(knownPlugins.size()))
                       + "  (" + vstHost.getScanStatusText() + ")",
                   statusArea.toNearestInt(), juce::Justification::centredLeft, true);
    }

    // 7. Pulsante Librerie & Cartelle Globali (V4.1.3)
    juce::Rectangle<float> libMgrBtn(panel.getX() + 14.0f, panel.getY() + 338.0f, panel.getWidth() - 28.0f, 28.0f);
    MiMOLookAndFeel::drawSketchBox(g, libMgrBtn, 892, MiMOLookAndFeel::familyInput, 0.32f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.8f, juce::Font::bold));
    g.drawText("Librerie & Cartelle Globali...", libMgrBtn.toNearestInt(), juce::Justification::centred);

    // 8. Nota di sicurezza DSP
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.0f, juce::Font::plain));
    g.drawFittedText("Limitatore analogico tanh attivo. Valori > 100% amplificano i suoni deboli.",
                     static_cast<int>(panel.getX() + 14), static_cast<int>(panel.getY() + 374),
                     static_cast<int>(panel.getWidth() - 28), 30, juce::Justification::centred, 2);
}

// =============================================================================
// Gestione Eventi Mouse della Sidebar
// =============================================================================

bool SidebarComponent::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();

    // 1. Toggle Quadratino Sidebar
    if (getSidebarToggleBounds(w, h, comp.sidebarOpen).contains(pt))
    {
        comp.sidebarOpen = !comp.sidebarOpen;
        if (!comp.sidebarOpen)
            comp.settingsOpen = false;
        comp.repaint();
        return true;
    }

    if (!comp.sidebarOpen)
        return false;

    // 2. Se il pannello impostazioni e' aperto
    if (comp.settingsOpen)
    {
        const auto panel = getSettingsPanelBounds(w, h);
        if (panel.contains(pt))
        {
            juce::Rectangle<float> closeBtn(panel.getRight() - 28.0f, panel.getY() + 8.0f, 20.0f, 20.0f);
            if (closeBtn.contains(pt))
            {
                comp.settingsOpen = false;
                comp.saveSettings();
                comp.repaint();
                return true;
            }

            juce::Rectangle<float> themeBtn(panel.getX() + 14.0f, panel.getY() + 34.0f, panel.getWidth() - 28.0f, 32.0f);
            if (themeBtn.contains(pt))
            {
                comp.toggleDarkMode();
                comp.saveSettings();
                return true;
            }

            const auto volTrack = getSettingsVolumeTrackBounds(w, h);
            if (volTrack.expanded(2.0f, 6.0f).contains(pt))
            {
                comp.dragMode = MainComponent::DragMode::DragSettingsVolume;
                const float norm = juce::jlimit(0.0f, 1.0f, (pt.x - volTrack.getX()) / volTrack.getWidth());
                comp.setAppMasterVolume(norm * 2.0f);
                return true;
            }

            if (getSettingsVolDownBtnBounds(w, h).contains(pt)) { comp.setAppMasterVolume(comp.appMasterVolume.load() - 0.10f); comp.saveSettings(); return true; }
            if (getSettingsVol100BtnBounds(w, h).contains(pt))  { comp.setAppMasterVolume(1.0f); comp.saveSettings(); return true; }
            if (getSettingsVol150BtnBounds(w, h).contains(pt))  { comp.setAppMasterVolume(1.5f); comp.saveSettings(); return true; }
            if (getSettingsVolUpBtnBounds(w, h).contains(pt))   { comp.setAppMasterVolume(comp.appMasterVolume.load() + 0.10f); comp.saveSettings(); return true; }

            juce::Rectangle<float> shortcutsBtn(panel.getX() + 14.0f, panel.getY() + 164.0f, (panel.getWidth() - 34.0f) * 0.5f, 28.0f);
            if (shortcutsBtn.contains(pt)) { comp.settingsOpen = false; comp.shortcutsModalOpen = true; comp.repaint(); return true; }

            juce::Rectangle<float> legendBtn(shortcutsBtn.getRight() + 6.0f, panel.getY() + 164.0f, (panel.getWidth() - 34.0f) * 0.5f, 28.0f);
            if (legendBtn.contains(pt)) { comp.settingsOpen = false; comp.colorLegendModalOpen = true; comp.repaint(); return true; }

            juce::Rectangle<float> addVstDirBtn(panel.getRight() - 114.0f, panel.getY() + 228.0f, 100.0f, 26.0f);
            if (addVstDirBtn.contains(pt))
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

            juce::Rectangle<float> scanVstBtn(panel.getX() + 14.0f, panel.getY() + 262.0f, 150.0f, 28.0f);
            if (scanVstBtn.contains(pt))
            {
                auto& host = mimo::dsp::PluginHostManager::instance();
                if (host.isScanning())
                    host.cancelScan();
                else
                    host.startBackgroundScan(false);
                comp.repaint();
                return true;
            }

            juce::Rectangle<float> openMktBtn(scanVstBtn.getRight() + 8.0f, panel.getY() + 262.0f,
                                              panel.getRight() - 14.0f - (scanVstBtn.getRight() + 8.0f), 28.0f);
            if (openMktBtn.contains(pt))
            {
                comp.settingsOpen = false;
                comp.activeTab = ActiveTab::Community;
                comp.communityState.filter = mimo::data::CommunityFilterKind::Vst3;
                comp.communityState.listScrollY = 0.0f;
                comp.repaint();
                return true;
            }

            juce::Rectangle<float> libMgrBtn(panel.getX() + 14.0f, panel.getY() + 338.0f, panel.getWidth() - 28.0f, 28.0f);
            if (libMgrBtn.contains(pt))
            {
                comp.settingsOpen = false;
                comp.libraryModalOpen = true;
                comp.repaint();
                return true;
            }
            return true;
        }
        else { comp.settingsOpen = false; comp.saveSettings(); comp.repaint(); }
    }

    if (getCameraButtonBounds(w, h, comp.sidebarOpen).contains(pt))   { comp.sidebarSearchFocused = false; comp.triggerSnapPolaroid(); return true; }
    if (getSettingsButtonBounds(w, h, comp.sidebarOpen).contains(pt)) { comp.sidebarSearchFocused = false; comp.settingsOpen = !comp.settingsOpen; comp.repaint(); return true; }

    if (comp.sidebarSearchQuery.isNotEmpty() && getSidebarSearchClearBounds(w, h).contains(pt))
    {
        comp.sidebarSearchQuery.clear();
        comp.sidebarScrollY = 0.0f;
        comp.sidebarSearchFocused = true;
        comp.repaint();
        return true;
    }

    if (getSidebarSearchBounds(w, h).contains(pt))
    {
        comp.sidebarSearchFocused = true;
        comp.repaint();
        return true;
    }

    comp.sidebarSearchFocused = false;

    if (comp.sidebarSearchQuery.trim().isNotEmpty() && getSidebarViewportBounds(w, h).contains(pt))
    {
        const auto matches = collectFilteredSidebarItems(comp);
        if (matches.empty())
        {
            juce::Rectangle<float> emptyCard(static_cast<float>(w - 300), 94.0f, 284.0f, 74.0f);
            juce::Rectangle<float> resetBtn(emptyCard.getCentreX() - 58.0f, emptyCard.getY() + 38.0f, 116.0f, 24.0f);
            if (resetBtn.contains(pt))
            {
                comp.sidebarSearchQuery.clear();
                comp.sidebarScrollY = 0.0f;
                comp.repaint();
            }
            return true;
        }
        float cy = 110.0f - comp.sidebarScrollY;
        for (const auto& item : matches)
        {
            juce::Rectangle<float> card(static_cast<float>(w - 300), cy, 284.0f, 40.0f);
            if (card.contains(pt))
            {
                comp.dragMode = MainComponent::DragMode::DragSidebarItem;
                comp.draggedCatalogItem = item;
                comp.currentMousePos = pt;
                comp.repaint();
                return true;
            }
            cy += 46.0f;
        }
        return true;
    }

    if (getIntegratedHeaderBounds(w, h, comp.sidebarScrollY).contains(pt)) { comp.integratedSectionOpen = !comp.integratedSectionOpen; comp.repaint(); return true; }

    if (comp.integratedSectionOpen)
    {
        const auto integBody = getIntegratedBodyBounds(w, h, comp.sidebarScrollY, comp.cameraSettingsOpen);
        const float cardX = integBody.getX() + 8.0f;
        const float cardW = integBody.getWidth() - 16.0f;

        // Clic sulla card del Modulo Pad Piezo -> Trascina Modulo Pad nel Canvas!
        const juce::Rectangle<float> drumCard(cardX, integBody.getY() + 6.0f, cardW, 44.0f);
        if (drumCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-drum", "Hardware P1", "Modulo Pad Piezo", "1-5 Sensori", "Trigger piezo I2C", MiMOLookAndFeel::crayonSage, false, false, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card del Microfono -> Trascina Microfono nel Canvas!
        const juce::Rectangle<float> micCard(cardX, integBody.getY() + 56.0f, cardW, 44.0f);
        if (micCard.contains(pt))
        {
            comp.draggedCatalogItem = { "integrated-mic", "Integrato", "Microfono Live & Pitch", "Audio In", "Trigger audio & Pitch CV", MiMOLookAndFeel::crayonOchre, false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card della Webcam (MiMO Eye)
        const float camY = integBody.getY() + 106.0f;
        const juce::Rectangle<float> camCardHeader(cardX, camY, cardW, 44.0f);
        const juce::Rectangle<float> camOptBtn(camCardHeader.getRight() - 62.0f, camY + 11.0f, 34.0f, 22.0f);

        // 1. Pulsante Opzioni fotocamera
        if (camOptBtn.contains(pt))
        {
            comp.cameraSettingsOpen = !comp.cameraSettingsOpen;
            comp.repaint();
            return true;
        }

        // 2. Se le opzioni sono aperte, verifica clic su pillole modalità e mirror
        if (comp.cameraSettingsOpen)
        {
            for (int m = 0; m < 3; ++m)
            {
                const auto pill = getCameraModePillBounds(w, h, comp.sidebarScrollY, m);
                if (pill.contains(pt))
                {
                    comp.cameraTrackingMode = static_cast<MainComponent::CameraTrackingMode>(m);
                    comp.repaint();
                    return true;
                }
            }
            const auto mirBox = getCameraMirrorCheckboxBounds(w, h, comp.sidebarScrollY);
            if (mirBox.contains(pt))
            {
                comp.cameraMirror = !comp.cameraMirror;
                comp.syncVisionConfig();
                comp.saveSettings();
                comp.repaint();
                return true;
            }
        }

        // 3. Clic sull'header webcam -> Trascina nel canvas
        if (camCardHeader.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-eye", "Integrato", "Modulo Mani AI", "Vision", "Tracking mani 3D DX/SX", MiMOLookAndFeel::crayonCyan, false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // 4. Clic sui 9 Moduli Vision AI (Volto, Corpo Intero & Gesture Categorizzate/Social) -> Trascina nel Canvas!
        const float faceGridY = camY + (comp.cameraSettingsOpen ? 128.0f : 50.0f);
        const auto& vSpecs = getSidebarVisionCardSpecs();
        for (int fi = 0; fi < static_cast<int>(vSpecs.size()); ++fi)
        {
            const auto fCard = getSidebarVisionCardBounds(cardX, cardW, faceGridY, fi);
            if (fCard.contains(pt))
            {
                const auto& sp = vSpecs[static_cast<size_t>(fi)];
                comp.draggedCatalogItem = { sp.id, "Vision", sp.dragName, "MediaPipe", sp.hint, sp.colour, false, true, {} };
                comp.dragMode = MainComponent::DragMode::DragSidebarItem;
                comp.currentMousePos = pt;
                comp.repaint();
                return true;
            }
        }

        const float extraBaseY = faceGridY + 166.0f;

        // Clic sulla card Tastiera MIDI USB -> Trascina nel Canvas!
        const juce::Rectangle<float> kbdCard(cardX, extraBaseY, cardW, 44.0f);
        if (kbdCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-midi-keyboard", "Moduli", "Tastiera MIDI USB", "MIDI / CV", "Mini-Tastiera 1 Ottava & Pitch CV", MiMOLookAndFeel::crayonLilac, false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card Controller MIDI Macro -> Trascina nel Canvas!
        const juce::Rectangle<float> ctrlCard(cardX, extraBaseY + 50.0f, cardW, 44.0f);
        if (ctrlCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-midi-controller", "Moduli", "Controller MIDI Macro", "MIDI CC", "4 Fader Macro CC per Modulazione CV", MiMOLookAndFeel::crayonPeach, false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        if (integBody.contains(pt))
            return true;
    }

    auto handleCatalogClick = [&](const std::vector<CatalogItem>& catalog, juce::Rectangle<float> body, bool isInstSection) -> bool
    {
        std::vector<juce::String> subCats;
        for (const auto& item : catalog)
        {
            const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
            if (std::find(subCats.begin(), subCats.end(), cat) == subCats.end())
                subCats.push_back(cat);
        }

        const auto singleVoices = PresetCatalog::getDrumSingleVoices();
        float cy = body.getY() + 6.0f;

        for (size_t scIdx = 0; scIdx < subCats.size(); ++scIdx)
        {
            const juce::String& sc = subCats[scIdx];
            const bool isOpen = comp.isSubFolderOpen(sc);

            juce::Rectangle<float> folderHdr(body.getX() + 6.0f, cy, body.getWidth() - 12.0f, 24.0f);
            if (folderHdr.contains(pt))
            {
                comp.toggleSubFolder(sc);
                comp.repaint();
                return true;
            }

            cy += 28.0f;

            if (isOpen)
            {
                for (const auto& item : catalog)
                {
                    const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                    if (cat != sc) continue;

                    juce::Rectangle<float> itemCard(body.getX() + 10.0f, cy, body.getWidth() - 20.0f, 36.0f);

                    if (isInstSection && item.id == "ins-drum-analog")
                    {
                        juce::Rectangle<float> dropBtn(itemCard.getRight() - 86.0f, itemCard.getY() + 7.0f, 78.0f, 22.0f);
                        if (dropBtn.contains(pt))
                        {
                            comp.drumVoicesDropdownOpen = !comp.drumVoicesDropdownOpen;
                            comp.repaint();
                            return true;
                        }
                    }

                    if (itemCard.contains(pt))
                    {
                        comp.dragMode = MainComponent::DragMode::DragSidebarItem;
                        comp.draggedCatalogItem = item;
                        comp.currentMousePos = pt;
                        comp.repaint();
                        return true;
                    }
                    cy += 42.0f;

                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                    {
                        for (const auto& sv : singleVoices)
                        {
                            juce::Rectangle<float> svCard(body.getX() + 20.0f, cy, body.getWidth() - 30.0f, 32.0f);
                            if (svCard.contains(pt))
                            {
                                comp.dragMode = MainComponent::DragMode::DragSidebarItem;
                                comp.draggedCatalogItem = sv;
                                comp.currentMousePos = pt;
                                comp.repaint();
                                return true;
                            }
                            cy += 38.0f;
                        }
                    }
                }
                cy += 4.0f;
            }
            else
            {
                cy += 4.0f;
            }
        }
        return false;
    };

    // 6. Header e Catalogo Strumenti
    if (getInstrumentsHeaderBounds(comp).contains(pt))
    {
        comp.instrumentsSectionOpen = !comp.instrumentsSectionOpen;
        comp.repaint();
        return true;
    }

    if (comp.instrumentsSectionOpen)
    {
        if (handleCatalogClick(comp.instrumentCatalog, getInstrumentsBodyBounds(comp), true))
            return true;
    }

    // 7. Header e Catalogo Effetti
    if (getEffectsHeaderBounds(comp).contains(pt))
    {
        comp.effectsSectionOpen = !comp.effectsSectionOpen;
        comp.repaint();
        return true;
    }

    if (comp.effectsSectionOpen)
    {
        if (handleCatalogClick(comp.effectCatalog, getEffectsBodyBounds(comp), false))
            return true;
    }

    // 8. Header e Catalogo Utility
    if (getUtilitiesHeaderBounds(comp).contains(pt))
    {
        comp.utilitiesSectionOpen = !comp.utilitiesSectionOpen;
        comp.repaint();
        return true;
    }

    if (comp.utilitiesSectionOpen)
    {
        if (handleCatalogClick(comp.utilityCatalog, getUtilitiesBodyBounds(comp), false))
            return true;
    }

    // Se il click è comunque dentro il viewport della sidebar
    if (getSidebarViewportBounds(w, h).contains(pt))
        return true;

    return false;
}

bool SidebarComponent::handleMouseWheel(MainComponent& comp, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();

    if (comp.sidebarOpen && getSidebarViewportBounds(w, h).contains(e.position))
    {
        float contentH = getSidebarContentHeight(comp);
        if (comp.sidebarSearchQuery.trim().isNotEmpty())
            contentH = 28.0f + static_cast<float>(collectFilteredSidebarItems(comp).size()) * 46.0f + 16.0f;
        const float maxScroll = getSidebarMaxScroll(h, contentH);
        if (maxScroll > 0.0f)
        {
            comp.sidebarScrollY = juce::jlimit(0.0f, maxScroll, comp.sidebarScrollY - wheel.deltaY * 120.0f);
            comp.repaint();
            return true;
        }
    }
    return false;
}

bool SidebarComponent::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (!comp.sidebarSearchFocused)
        return false;

    if (key.isKeyCode(juce::KeyPress::escapeKey))
    {
        if (comp.sidebarSearchQuery.isNotEmpty())
        {
            comp.sidebarSearchQuery.clear();
            comp.sidebarScrollY = 0.0f;
        }
        else
        {
            comp.sidebarSearchFocused = false;
        }
        comp.repaint();
        return true;
    }

    if (key.isKeyCode(juce::KeyPress::backspaceKey))
    {
        if (comp.sidebarSearchQuery.isNotEmpty())
        {
            comp.sidebarSearchQuery = comp.sidebarSearchQuery.dropLastCharacters(1);
            comp.sidebarScrollY = 0.0f;
            comp.repaint();
        }
        return true;
    }

    if (key.isKeyCode(juce::KeyPress::returnKey))
    {
        comp.sidebarSearchFocused = false;
        comp.repaint();
        return true;
    }

    const juce::juce_wchar ch = key.getTextCharacter();
    if (ch >= 32 && ch != 127)
    {
        comp.sidebarSearchQuery += juce::String::charToString(ch);
        comp.sidebarScrollY = 0.0f;
        comp.repaint();
        return true;
    }
    return false;
}

bool SidebarComponent::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.dragMode == MainComponent::DragMode::DragSettingsVolume)
    {
        const auto track = getSettingsVolumeTrackBounds(comp.getWidth(), comp.getHeight());
        const float norm = juce::jlimit(0.0f, 1.0f, (pt.x - track.getX()) / track.getWidth());
        comp.setAppMasterVolume(norm * 2.0f);
        return true;
    }
    return false;
}

} // namespace mimo
