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
constexpr float kSidebarMacroHeaderH  = 34.0f;
constexpr float kSidebarSectionGap    = 12.0f;
constexpr float kSidebarBodyTopGap    = 4.0f;
constexpr float kSidebarSubHdrStep    = 28.0f;
constexpr float kSidebarItemCardH     = 36.0f;
constexpr float kSidebarItemCardStep  = 42.0f;
constexpr float kSidebarVoiceCardH    = 32.0f;
constexpr float kSidebarVoiceCardStep = 38.0f;
constexpr float kSidebarOpenSubGap    = 6.0f;
constexpr float kSidebarClosedSubGap  = 4.0f;
constexpr float kSidebarBodyPadV      = 8.0f;

// Offset interni Sezione 0 (Input & Hardware) relativi a body.getY()
constexpr float kIntSubSensorHdrRelY  = 6.0f;
constexpr float kIntDrumCardRelY      = 28.0f;
constexpr float kIntMicCardRelY       = 78.0f;
constexpr float kIntSubVisionHdrRelY  = 130.0f;
constexpr float kIntCamCardRelY       = 152.0f;

float getSidebarSearchContentHeight(const MainComponent& comp)
{
    const auto matches = SidebarComponent::collectFilteredSidebarItems(comp);
    if (matches.empty())
        return 100.0f;
    return 28.0f + static_cast<float>(matches.size()) * 46.0f + 40.0f;
}

void drawSidebarSubHeader(juce::Graphics& g, float x, float y, float w, const juce::String& title, juce::Colour dotColour)
{
    g.setColour(dotColour);
    g.fillEllipse(x + 2.0f, y + 5.0f, 7.0f, 7.0f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(title, static_cast<int>(x + 14), static_cast<int>(y), static_cast<int>(w - 18), 18, juce::Justification::centredLeft, true);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.75f));
    g.drawLine(x, y + 17.5f, x + w, y + 17.5f, 1.0f);
}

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
        { "hw-brows",       "Sopracciglia AI",  "Modulo Sopracciglia",    "Alzata e aggrottamento DX/SX",     juce::Colour(0xFF0EA5E9) },
        { "hw-eyes",        "Occhi AI",         "Modulo Occhi",           "Blink, aperture e sguardo DX/SX",  juce::Colour(0xFF06B6D4) },
        { "hw-smile",       "Sorriso AI",       "Modulo Sorriso",         "Sorriso e apertura bocca",         juce::Colour(0xFF14B8A6) },
        { "hw-mustache",    "Baffi AI",         "Modulo Baffi",           "Arriccio e micro-guizzi baffi",    juce::Colour(0xFF2DD4BF) },
        { "hw-body",        "Corpo Intero AI",  "Modulo Corpo Intero",    "Arti DX/SX, busto e gambe",        juce::Colour(0xFF10B981) },
        { "hw-gest-hands",  "Gesture Mani",     "Gesture Mani AI",        "Categorie pose mani ON/OFF",       juce::Colour(0xFF3B82F6) },
        { "hw-gest-face",   "Gesture Volto",    "Gesture Volto & Testa",  "Occhiolino, cenni & smirk ON/OFF", juce::Colour(0xFF6366F1) },
        { "hw-gest-body",   "Gesture Corpo",    "Gesture Corpo & Pose",   "Braccia su, T-Pose, salto ON/OFF", juce::Colour(0xFF4F46E5) },
        { "hw-gest-social", "Gesture Social",   "Gesture Social Multi-P.", "Cinque, pugni, spalla & abbraccio",juce::Colour(0xFF8B5CF6) },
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

float SidebarComponent::getIntegratedBodyHeight(bool cameraSettingsOpen)
{
    const float faceGridRelY = kIntCamCardRelY + (cameraSettingsOpen ? 128.0f : 50.0f);
    const float extraHdrRelY = faceGridRelY + 162.0f;
    const float ctrlBottomRelY = extraHdrRelY + 72.0f + 44.0f;
    return ctrlBottomRelY + 12.0f; // 492px chiusa, 570px aperta (single source of truth)
}

juce::Rectangle<float> SidebarComponent::getIntegratedBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto header = getIntegratedHeaderBounds(compWidth, compHeight, sidebarScrollY);
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), getIntegratedBodyHeight(cameraSettingsOpen) };
}
juce::Rectangle<float> SidebarComponent::getDrumSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + kIntDrumCardRelY + 11.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getMicSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + kIntMicCardRelY + 11.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getCameraSwitchBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 82.0f, body.getY() + kIntCamCardRelY + 11.0f, 68.0f, 18.0f };
}
juce::Rectangle<float> SidebarComponent::getCameraSettingsButtonBounds(int compWidth, int compHeight, float sidebarScrollY, bool cameraSettingsOpen)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, cameraSettingsOpen);
    return { body.getRight() - 62.0f, body.getY() + kIntCamCardRelY + 11.0f, 34.0f, 22.0f };
}

juce::Rectangle<float> SidebarComponent::getCameraModePillBounds(int compWidth, int compHeight, float sidebarScrollY, int modeIdx)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, true);
    const float cardX = body.getX() + 8.0f;
    const float camY = body.getY() + kIntCamCardRelY;
    if (modeIdx == 0) return { cardX + 66.0f,  camY + 46.0f, 62.0f, 18.0f };
    if (modeIdx == 1) return { cardX + 132.0f, camY + 46.0f, 44.0f, 18.0f };
    return { cardX + 180.0f, camY + 46.0f, 78.0f, 18.0f };
}

juce::Rectangle<float> SidebarComponent::getCameraMirrorCheckboxBounds(int compWidth, int compHeight, float sidebarScrollY)
{
    const auto body = getIntegratedBodyBounds(compWidth, compHeight, sidebarScrollY, true);
    const float cardX = body.getX() + 8.0f;
    const float cardW = body.getWidth() - 16.0f;
    const float camY = body.getY() + kIntCamCardRelY;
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
    y += kSidebarSectionGap;
    return { x, y, 284.0f, kSidebarMacroHeaderH };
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
    float h = kSidebarBodyPadV;

    for (const auto& sc : subCats)
    {
        h += kSidebarSubHdrStep;
        if (comp.isSubFolderOpen(sc))
        {
            for (const auto& item : catalog)
            {
                const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                if (cat == sc)
                {
                    h += kSidebarItemCardStep;
                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                        h += static_cast<float>(singleVoices.size()) * kSidebarVoiceCardStep;
                }
            }
            h += kSidebarOpenSubGap;
        }
        else
        {
            h += kSidebarClosedSubGap;
        }
    }
    h += kSidebarBodyPadV;
    return h;
}

juce::Rectangle<float> SidebarComponent::getInstrumentsBodyBounds(const MainComponent& comp)
{
    const auto header = getInstrumentsHeaderBounds(comp.getWidth(), comp.getHeight(), comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
    const float h = getCategoryBodyHeight(comp.instrumentCatalog, comp, true);
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getInstrumentsBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, size_t instrumentCount)
{
    const auto header = getInstrumentsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen);
    const float count = static_cast<float>(instrumentCount);
    const float h = count * kSidebarItemCardStep + 16.0f;
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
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
    y += kSidebarSectionGap;
    return { instH.getX(), y, 284.0f, kSidebarMacroHeaderH };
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
    y += kSidebarSectionGap;
    return { instH.getX(), y, 284.0f, kSidebarMacroHeaderH };
}

juce::Rectangle<float> SidebarComponent::getEffectsBodyBounds(const MainComponent& comp)
{
    const auto header = getEffectsHeaderBounds(comp);
    const float h = getCategoryBodyHeight(comp.effectCatalog, comp, false);
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getEffectsBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount, size_t effectCount)
{
    const auto header = getEffectsHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount);
    const float count = static_cast<float>(effectCount);
    const float h = count * kSidebarItemCardStep + 16.0f;
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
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
    y += kSidebarSectionGap;
    return { fxH.getX(), y, 284.0f, kSidebarMacroHeaderH };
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
    y += kSidebarSectionGap;
    return { fxH.getX(), y, 284.0f, kSidebarMacroHeaderH };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesBodyBounds(const MainComponent& comp)
{
    const auto header = getUtilitiesHeaderBounds(comp);
    const float h = getCategoryBodyHeight(comp.utilityCatalog, comp, false);
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
}

juce::Rectangle<float> SidebarComponent::getUtilitiesBodyBounds(int compWidth, int compHeight, float sidebarScrollY, bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instrumentCount, bool fxOpen, size_t effectCount, size_t utilCount)
{
    const auto header = getUtilitiesHeaderBounds(compWidth, compHeight, sidebarScrollY, integratedOpen, cameraSettingsOpen, instOpen, instrumentCount, fxOpen, effectCount);
    const float count = static_cast<float>(utilCount);
    const float h = count * kSidebarItemCardStep + 16.0f;
    return { header.getX(), header.getBottom() + kSidebarBodyTopGap, header.getWidth(), h };
}

float SidebarComponent::getSidebarContentHeight(const MainComponent& comp)
{
    const float utilBottom = comp.utilitiesSectionOpen
        ? (getUtilitiesBodyBounds(comp).getBottom() + comp.sidebarScrollY)
        : (getUtilitiesHeaderBounds(comp).getBottom() + comp.sidebarScrollY);
    // Span esatto dal top della prima sezione (y=90) al fondo dell'ultima sezione + margine inferiore generoso
    return std::max(0.0f, (utilBottom - 90.0f) + 40.0f);
}

float SidebarComponent::getSidebarContentHeight(bool integratedOpen, bool cameraSettingsOpen, bool instOpen, size_t instCount, bool fxOpen, size_t fxCount, bool utilOpen, size_t utilCount)
{
    float h = 0.0f;
    h += kSidebarMacroHeaderH + (integratedOpen ? (kSidebarBodyTopGap + getIntegratedBodyHeight(cameraSettingsOpen)) : 0.0f) + kSidebarSectionGap;
    h += kSidebarMacroHeaderH + (instOpen ? (kSidebarBodyTopGap + static_cast<float>(instCount) * kSidebarItemCardStep + 16.0f) : 0.0f) + kSidebarSectionGap;
    h += kSidebarMacroHeaderH + (fxOpen ? (kSidebarBodyTopGap + static_cast<float>(fxCount) * kSidebarItemCardStep + 16.0f) : 0.0f) + kSidebarSectionGap;
    h += kSidebarMacroHeaderH + (utilOpen ? (kSidebarBodyTopGap + static_cast<float>(utilCount) * kSidebarItemCardStep + 16.0f) : 0.0f) + 40.0f;
    return h;
}

float SidebarComponent::getSidebarMaxScroll(int compHeight, float contentHeight)
{
    const float viewportH = std::max(10.0f, static_cast<float>(compHeight) - 88.0f);
    return std::max(0.0f, contentHeight - viewportH);
}

void SidebarComponent::clampSidebarScroll(MainComponent& comp)
{
    const float contentH = comp.sidebarSearchQuery.trim().isNotEmpty()
        ? getSidebarSearchContentHeight(comp)
        : getSidebarContentHeight(comp);
    const float maxScroll = getSidebarMaxScroll(comp.getHeight(), contentH);
    comp.sidebarScrollY = juce::jlimit(0.0f, maxScroll, comp.sidebarScrollY);
}

juce::Rectangle<float> SidebarComponent::getSidebarScrollbarTrackBounds(int compWidth, int compHeight)
{
    const auto vp = getSidebarViewportBounds(compWidth, compHeight);
    return { static_cast<float>(compWidth - 11), vp.getY() + 4.0f, 6.0f, std::max(24.0f, vp.getHeight() - 8.0f) };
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

    // 0. Pannello di sfondo laterale dietro ai controlli sticky e al catalogo
    if (comp.sidebarOpen)
    {
        clampSidebarScroll(comp);
        const juce::Rectangle<float> panelBg(static_cast<float>(w - 308), 8.0f, 302.0f, static_cast<float>(h - 16));
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(comp.isDarkMode ? 0.88f : 0.90f));
        g.fillRoundedRectangle(panelBg, 10.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(panelBg, 10.0f, 1.2f);
    }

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

    // Helper per dipingere la scrollbar cliccabile/trascinabile (normale + ricerca)
    auto paintScrollbarOverlay = [&](float contentH)
    {
        const float maxScroll = getSidebarMaxScroll(h, contentH);
        if (maxScroll <= 0.0f)
            return;

        const auto sb = getSidebarScrollbarTrackBounds(w, h);
        const auto vp = getSidebarViewportBounds(w, h);
        const float thumbH = std::max(28.0f, sb.getHeight() * (vp.getHeight() / std::max(vp.getHeight(), contentH)));
        const float thumbY = sb.getY() + (comp.sidebarScrollY / maxScroll) * (sb.getHeight() - thumbH);

        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.22f));
        g.fillRoundedRectangle(sb, 3.0f);
        g.setColour((comp.dragMode == MainComponent::DragMode::DragSidebarScroll)
                        ? MiMOLookAndFeel::crayonCyan
                        : MiMOLookAndFeel::crayonOchre.withAlpha(0.85f));
        g.fillRoundedRectangle(sb.getX(), thumbY, sb.getWidth(), thumbH, 3.0f);
    };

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
    {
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

            const float cardFillAlpha = comp.isDarkMode ? 0.44f : 0.62f;
            float cy = 110.0f - comp.sidebarScrollY;
            for (size_t i = 0; i < matches.size(); ++i)
            {
                const auto& item = matches[i];
                juce::Rectangle<float> card(static_cast<float>(w - 300), cy, 284.0f, 40.0f);
                if (card.getBottom() >= viewportBounds.getY() && card.getY() <= viewportBounds.getBottom())
                {
                    MiMOLookAndFeel::drawSketchBox(g, card, 330 + static_cast<int>(i), item.colour, cardFillAlpha,
                                                   juce::Colours::transparentBlack, 1.3f, false, MiMOLookAndFeel::paperCard);
                    g.setColour(item.colour.withAlpha(0.95f));
                    g.fillRoundedRectangle(card.getX() + 2.0f, card.getY() + 3.0f, 4.0f, card.getHeight() - 6.0f, 2.0f);

                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.5f, juce::Font::bold));
                    g.drawText(item.name, static_cast<int>(card.getX() + 11), static_cast<int>(card.getY() + 3), 192, 18, juce::Justification::centredLeft, true);

                    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
                    g.setFont(juce::Font(9.5f, juce::Font::plain));
                    g.drawText(item.hint, static_cast<int>(card.getX() + 11), static_cast<int>(card.getY() + 20), 196, 16, juce::Justification::centredLeft, true);

                    juce::Rectangle<float> badge(card.getRight() - 74.0f, card.getY() + 10.0f, 66.0f, 20.0f);
                    g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.85f));
                    g.fillRoundedRectangle(badge, 5.0f);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(8.5f, juce::Font::bold));
                    g.drawText(item.subCategory.isNotEmpty() ? item.subCategory : item.category, badge.toNearestInt(), juce::Justification::centred, true);
                }
                cy += 46.0f;
            }
            paintScrollbarOverlay(getSidebarSearchContentHeight(comp));
        }
    }
    else
    {

    auto paintMacroHeader = [&](juce::Rectangle<float> hdr, int seed, juce::Colour famCol, bool isOpen, const juce::String& title, int itemCount)
    {
        const float fillAlpha = comp.isDarkMode ? 0.44f : 0.62f;
        MiMOLookAndFeel::drawSketchBox(g, hdr, seed, famCol, fillAlpha, juce::Colours::transparentBlack, 1.5f, false, MiMOLookAndFeel::paperCard);
        g.setColour(famCol);
        g.fillRoundedRectangle(hdr.getX() + 2.0f, hdr.getY() + 3.0f, 5.0f, hdr.getHeight() - 6.0f, 2.5f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(12.5f, juce::Font::bold));
        const juce::String prefix = isOpen ? "v  " : ">  ";
        g.drawText(prefix + title, static_cast<int>(hdr.getX() + 12), static_cast<int>(hdr.getY()),
                   static_cast<int>(hdr.getWidth() - 56), static_cast<int>(hdr.getHeight()), juce::Justification::centredLeft, true);

        juce::Rectangle<float> pill(hdr.getRight() - 38.0f, hdr.getY() + 7.0f, 30.0f, 20.0f);
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.86f));
        g.fillRoundedRectangle(pill, 6.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String(itemCount), pill.toNearestInt(), juce::Justification::centred);
    };

    const float itemFillAlpha = comp.isDarkMode ? 0.42f : 0.60f;
    auto paintItemStripeAndGrip = [&](const juce::Rectangle<float>& r, juce::Colour accent)
    {
        g.setColour(accent.withAlpha(0.95f));
        g.fillRoundedRectangle(r.getX() + 2.0f, r.getY() + 3.0f, 4.0f, r.getHeight() - 6.0f, 2.0f);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.35f));
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
                g.fillEllipse(r.getRight() - 12.0f + static_cast<float>(col) * 4.0f,
                              r.getCentreY() - 5.0f + static_cast<float>(row) * 4.0f, 2.2f, 2.2f);
    };

    // Sezione 0: Moduli Integrati (Famiglia Input & Sensori: Ciano #0EA5E9)
    {
        const auto hdr = getIntegratedHeaderBounds(w, h, comp.sidebarScrollY);
        paintMacroHeader(hdr, 310, MiMOLookAndFeel::familyInput, comp.integratedSectionOpen, "HARDWARE & VISION AI", 14);

        if (comp.integratedSectionOpen)
        {
            const auto body = getIntegratedBodyBounds(w, h, comp.sidebarScrollY, comp.cameraSettingsOpen);
            MiMOLookAndFeel::drawSketchBox(g, body, 311, MiMOLookAndFeel::paperBg, 0.72f, juce::Colours::transparentBlack, 1.1f);

            const float cardX = body.getX() + 8.0f;
            const float cardW = body.getWidth() - 16.0f;

            // Sotto-gruppo 0.1: Sensori Fisici & Audio
            drawSidebarSubHeader(g, cardX, body.getY() + kIntSubSensorHdrRelY, cardW, "Sensori Fisici & Audio", juce::Colour(0xFFD97724));

            // Scheda 1: Modulo Pad Percussivi Piezo
            const float drumY = body.getY() + kIntDrumCardRelY;
            const juce::Colour colDrum(0xFFD97724);
            juce::Rectangle<float> drumCard(cardX, drumY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, drumCard, 312, colDrum, itemFillAlpha, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
            paintItemStripeAndGrip(drumCard, colDrum);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Modulo Pad Piezo", static_cast<int>(cardX + 11), static_cast<int>(drumY + 5), static_cast<int>(cardW - 42), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("1-5 Sensori I2C / Trigger QWER", static_cast<int>(cardX + 11), static_cast<int>(drumY + 23), static_cast<int>(cardW - 42), 14, juce::Justification::centredLeft);
            if (comp.isDrumInCanvas())
            {
                g.setColour(MiMOLookAndFeel::familyMix);
                g.fillEllipse(drumCard.getRight() - 26.0f, drumY + 17.0f, 10.0f, 10.0f);
            }

            // Scheda 2: Microfono Reale del Laptop
            const float micY = body.getY() + kIntMicCardRelY;
            const juce::Colour colMic(0xFF2D9C7A);
            juce::Rectangle<float> micCard(cardX, micY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, micCard, 314, colMic, itemFillAlpha, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
            paintItemStripeAndGrip(micCard, colMic);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Microfono Laptop", static_cast<int>(cardX + 11), static_cast<int>(micY + 5), static_cast<int>(cardW - 42), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText(comp.getMicDeviceLabel(), static_cast<int>(cardX + 11), static_cast<int>(micY + 23), static_cast<int>(cardW - 42), 14, juce::Justification::centredLeft);
            if (comp.isMicInCanvas())
            {
                g.setColour(MiMOLookAndFeel::familyMix);
                g.fillEllipse(micCard.getRight() - 26.0f, micY + 17.0f, 10.0f, 10.0f);
            }

            // Sotto-gruppo 0.2: MiMO Vision AI (Turchese Volto/Corpo, Indaco Gesture)
            drawSidebarSubHeader(g, cardX, body.getY() + kIntSubVisionHdrRelY, cardW, "MiMO Vision AI (Camera & Gesture)", MiMOLookAndFeel::familyInput);

            const float camY = body.getY() + kIntCamCardRelY;
            juce::Rectangle<float> camCard(cardX, camY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, camCard, 316, MiMOLookAndFeel::familyInput, itemFillAlpha, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
            paintItemStripeAndGrip(camCard, MiMOLookAndFeel::familyInput);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText(juce::String(juce::CharPointer_UTF8("MiMO Vision — Mani AI")), static_cast<int>(cardX + 11), static_cast<int>(camY + 5), static_cast<int>(cardW - 84), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText(comp.getCameraDeviceLabel(), static_cast<int>(cardX + 11), static_cast<int>(camY + 23), static_cast<int>(cardW - 84), 14, juce::Justification::centredLeft);

            juce::Rectangle<float> camOptBtn(camCard.getRight() - 64.0f, camY + 11.0f, 34.0f, 22.0f);
            MiMOLookAndFeel::drawSketchBox(g, camOptBtn, 319, comp.cameraSettingsOpen ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperCard,
                                           comp.cameraSettingsOpen ? 0.70f : 0.75f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.8f, juce::Font::bold));
            g.drawText(comp.cameraSettingsOpen ? juce::String(juce::CharPointer_UTF8("▲")) : juce::String("OPZ"), camOptBtn.toNearestInt(), juce::Justification::centred);

            if (comp.isAnyHandModuleInCanvas())
            {
                g.setColour(MiMOLookAndFeel::familyMix);
                g.fillEllipse(camCard.getRight() - 24.0f, camY + 17.0f, 9.0f, 9.0f);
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

            const float faceGridY = camY + (comp.cameraSettingsOpen ? 128.0f : 50.0f);
            const auto& vSpecs = getSidebarVisionCardSpecs();
            for (int fi = 0; fi < static_cast<int>(vSpecs.size()); ++fi)
            {
                const auto fCard = getSidebarVisionCardBounds(cardX, cardW, faceGridY, fi);
                const bool isIn = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                              [&](const CanvasNode& n) { return n.id == vSpecs[static_cast<size_t>(fi)].id; });
                const juce::Colour vCol = vSpecs[static_cast<size_t>(fi)].colour;
                MiMOLookAndFeel::drawSketchBox(g, fCard, 330 + fi, vCol, isIn ? 0.68f : itemFillAlpha,
                                               juce::Colours::transparentBlack, 1.1f, false, MiMOLookAndFeel::paperCard);
                g.setColour(vCol);
                g.fillRoundedRectangle(fCard.getX() + 2.0f, fCard.getY() + 3.0f, 3.5f, fCard.getHeight() - 6.0f, 1.5f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.6f, juce::Font::bold));
                g.drawText(vSpecs[static_cast<size_t>(fi)].title, static_cast<int>(fCard.getX() + 8), static_cast<int>(fCard.getY()),
                           static_cast<int>(fCard.getWidth() - 20), 28, juce::Justification::centredLeft, true);
                if (isIn)
                {
                    g.setColour(MiMOLookAndFeel::familyMix);
                    g.fillEllipse(fCard.getRight() - 13.0f, fCard.getY() + 10.0f, 8.0f, 8.0f);
                }
            }

            // Sotto-gruppo 0.3: Controller MIDI & CV
            const float extraHdrY = faceGridY + 162.0f;
            drawSidebarSubHeader(g, cardX, extraHdrY, cardW, "Controller MIDI & CV", juce::Colour(0xFF7B61FF));

            const float kbdY = extraHdrY + 22.0f;
            const juce::Colour colKbd(0xFF7B61FF);
            juce::Rectangle<float> kbdCard(cardX, kbdY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, kbdCard, 317, colKbd, itemFillAlpha, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
            paintItemStripeAndGrip(kbdCard, colKbd);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Tastiera MIDI USB", static_cast<int>(cardX + 11), static_cast<int>(kbdY + 5), static_cast<int>(cardW - 42), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("Mini-Tastiera 1 Ottava & Pitch CV", static_cast<int>(cardX + 11), static_cast<int>(kbdY + 23), static_cast<int>(cardW - 42), 14, juce::Justification::centredLeft);

            bool isKbdIn = false;
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-keyboard")) { isKbdIn = true; break; }
            if (isKbdIn)
            {
                g.setColour(MiMOLookAndFeel::familyMix);
                g.fillEllipse(kbdCard.getRight() - 26.0f, kbdY + 17.0f, 10.0f, 10.0f);
            }

            const float ctrlY = extraHdrY + 72.0f;
            const juce::Colour colCtrl(0xFFE05A47);
            juce::Rectangle<float> ctrlCard(cardX, ctrlY, cardW, 44.0f);
            MiMOLookAndFeel::drawSketchBox(g, ctrlCard, 318, colCtrl, itemFillAlpha, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
            paintItemStripeAndGrip(ctrlCard, colCtrl);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(12.0f, juce::Font::bold));
            g.drawText("Controller Fader Macro", static_cast<int>(cardX + 11), static_cast<int>(ctrlY + 5), static_cast<int>(cardW - 42), 16, juce::Justification::centredLeft);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("4 Fader CC per Modulazione CV", static_cast<int>(cardX + 11), static_cast<int>(ctrlY + 23), static_cast<int>(cardW - 42), 14, juce::Justification::centredLeft);

            bool isCtrlIn = false;
            for (const auto& n : comp.nodes)
                if (n.id.startsWith("hw-midi-controller")) { isCtrlIn = true; break; }
            if (isCtrlIn)
            {
                g.setColour(MiMOLookAndFeel::familyMix);
                g.fillEllipse(ctrlCard.getRight() - 26.0f, ctrlY + 17.0f, 10.0f, 10.0f);
            }
        }
    }

    auto paintCatalogSection = [&](const std::vector<CatalogItem>& catalog, juce::Rectangle<float> body, bool isInstSection, int seedBase, juce::Colour sectionFamilyCol)
    {
        MiMOLookAndFeel::drawSketchBox(g, body, seedBase, MiMOLookAndFeel::paperBg, 0.72f, juce::Colours::transparentBlack, 1.1f);

        std::vector<juce::String> subCats;
        for (const auto& item : catalog)
        {
            const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
            if (std::find(subCats.begin(), subCats.end(), cat) == subCats.end())
                subCats.push_back(cat);
        }

        const auto singleVoices = PresetCatalog::getDrumSingleVoices();
        float cy = body.getY() + kSidebarBodyPadV;

        for (size_t scIdx = 0; scIdx < subCats.size(); ++scIdx)
        {
            const juce::String& sc = subCats[scIdx];
            const bool isOpen = comp.isSubFolderOpen(sc);

            int countInSub = 0;
            juce::Colour subDotCol = sectionFamilyCol;
            for (const auto& item : catalog)
            {
                if ((item.category.isNotEmpty() ? item.category : "Altro") == sc)
                {
                    if (countInSub == 0 && !item.colour.isTransparent())
                        subDotCol = item.colour;
                    countInSub++;
                }
            }

            // Livello 2: Sotto-cartella neutra e subordinata con puntino cromatico del gruppo
            juce::Rectangle<float> folderHdr(body.getX() + 6.0f, cy, body.getWidth() - 12.0f, 24.0f);
            g.setColour(MiMOLookAndFeel::paperCard.withAlpha(isOpen ? 0.96f : 0.72f));
            g.fillRoundedRectangle(folderHdr, 5.0f);
            g.setColour(isOpen ? subDotCol.withAlpha(0.65f) : MiMOLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(folderHdr, 5.0f, 1.0f);

            g.setColour(subDotCol);
            g.fillEllipse(folderHdr.getX() + 7.0f, folderHdr.getCentreY() - 3.5f, 7.0f, 7.0f);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.5f, juce::Font::bold));
            g.drawText((isOpen ? "v  " : ">  ") + sc,
                       static_cast<int>(folderHdr.getX() + 18), static_cast<int>(folderHdr.getY()),
                       static_cast<int>(folderHdr.getWidth() - 50), static_cast<int>(folderHdr.getHeight()),
                       juce::Justification::centredLeft, true);

            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText(juce::String(countInSub),
                       static_cast<int>(folderHdr.getRight() - 30), static_cast<int>(folderHdr.getY()),
                       22, static_cast<int>(folderHdr.getHeight()), juce::Justification::centredRight);

            cy += kSidebarSubHdrStep;

            if (isOpen)
            {
                for (const auto& item : catalog)
                {
                    const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                    if (cat != sc) continue;

                    juce::Rectangle<float> itemCard(body.getX() + 10.0f, cy, body.getWidth() - 20.0f, kSidebarItemCardH);
                    const int textMaxW = (isInstSection && item.id == "ins-drum-analog")
                                         ? static_cast<int>(itemCard.getWidth() - 102)
                                         : static_cast<int>(itemCard.getWidth() - 28);
                    MiMOLookAndFeel::drawSketchBox(g, itemCard, item.id.hashCode(), item.colour, itemFillAlpha,
                                                   juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperCard);
                    paintItemStripeAndGrip(itemCard, item.colour);

                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(11.3f, juce::Font::bold));
                    g.drawText(item.name, static_cast<int>(itemCard.getX() + 11), static_cast<int>(itemCard.getY() + 3), textMaxW, 16, juce::Justification::centredLeft, true);
                    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.74f));
                    g.setFont(juce::Font(9.0f, juce::Font::plain));
                    const juce::String hintStr = item.hint.isNotEmpty() ? item.hint : (item.category + " (" + item.engine + ")");
                    g.drawText(hintStr, static_cast<int>(itemCard.getX() + 11), static_cast<int>(itemCard.getY() + 18), textMaxW, 14, juce::Justification::centredLeft, true);

                    if (isInstSection && item.id == "ins-drum-analog")
                    {
                        juce::Rectangle<float> dropBtn(itemCard.getRight() - 94.0f, itemCard.getY() + 7.0f, 76.0f, 22.0f);
                        MiMOLookAndFeel::drawSketchBox(g, dropBtn, 332, comp.drumVoicesDropdownOpen ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperCard,
                                                       comp.drumVoicesDropdownOpen ? 0.85f : 0.85f);
                        g.setColour(MiMOLookAndFeel::fountainInk);
                        g.setFont(juce::Font(9.0f, juce::Font::bold));
                        g.drawText(comp.drumVoicesDropdownOpen ? "v Voci (8)" : "> Voci (8)", dropBtn.toNearestInt(), juce::Justification::centred);
                    }

                    cy += kSidebarItemCardStep;

                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                    {
                        for (const auto& sv : singleVoices)
                        {
                            juce::Rectangle<float> svCard(body.getX() + 20.0f, cy, body.getWidth() - 30.0f, kSidebarVoiceCardH);
                            MiMOLookAndFeel::drawSketchBox(g, svCard, sv.id.hashCode(), sv.colour, itemFillAlpha,
                                                           juce::Colours::transparentBlack, 1.1f, false, MiMOLookAndFeel::paperCard);
                            g.setColour(sv.colour);
                            g.fillRoundedRectangle(svCard.getX() + 2.0f, svCard.getY() + 3.0f, 3.0f, svCard.getHeight() - 6.0f, 1.5f);
                            g.setColour(MiMOLookAndFeel::fountainInk);
                            g.setFont(juce::Font(10.5f, juce::Font::bold));
                            g.drawText("- " + sv.name, static_cast<int>(svCard.getX() + 8), static_cast<int>(svCard.getY() + 2), static_cast<int>(svCard.getWidth() - 60), 15, juce::Justification::centredLeft, true);
                            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.74f));
                            g.setFont(juce::Font(8.5f, juce::Font::plain));
                            g.drawText(sv.hint, static_cast<int>(svCard.getX() + 12), static_cast<int>(svCard.getY() + 16), static_cast<int>(svCard.getWidth() - 60), 13, juce::Justification::centredLeft, true);

                            juce::Rectangle<float> svPill(svCard.getRight() - 44.0f, svCard.getY() + 6.0f, 38.0f, 20.0f);
                            MiMOLookAndFeel::drawSketchBox(g, svPill, sv.id.hashCode() + 2, MiMOLookAndFeel::paperCard, 0.75f);
                            g.setColour(MiMOLookAndFeel::fountainInk);
                            g.setFont(juce::Font(8.0f, juce::Font::bold));
                            g.drawText("Voce", svPill.toNearestInt(), juce::Justification::centred);

                            cy += kSidebarVoiceCardStep;
                        }
                    }
                }
                cy += kSidebarOpenSubGap;
            }
            else
            {
                cy += kSidebarClosedSubGap;
            }
        }
    };

    // Sezione 1: Catalogo Strumenti Sonori
    {
        const auto hdr = getInstrumentsHeaderBounds(w, h, comp.sidebarScrollY, comp.integratedSectionOpen, comp.cameraSettingsOpen);
        paintMacroHeader(hdr, 330, MiMOLookAndFeel::familyInstrument, comp.instrumentsSectionOpen, "STRUMENTI SONORI", static_cast<int>(comp.instrumentCatalog.size()));

        if (comp.instrumentsSectionOpen)
        {
            const auto body = getInstrumentsBodyBounds(comp);
            paintCatalogSection(comp.instrumentCatalog, body, true, 331, MiMOLookAndFeel::familyInstrument);
        }
    }

    // Sezione 2: Catalogo Effetti & Filtri
    {
        const auto hdr = getEffectsHeaderBounds(comp);
        paintMacroHeader(hdr, 340, MiMOLookAndFeel::familyEffect, comp.effectsSectionOpen, "EFFETTI & FILTRI", static_cast<int>(comp.effectCatalog.size()));

        if (comp.effectsSectionOpen)
        {
            const auto body = getEffectsBodyBounds(comp);
            paintCatalogSection(comp.effectCatalog, body, false, 341, MiMOLookAndFeel::familyEffect);
        }
    }

    // Sezione 3: Catalogo Buddy & Utility
    {
        const auto hdr = getUtilitiesHeaderBounds(comp);
        paintMacroHeader(hdr, 350, MiMOLookAndFeel::familyTempo, comp.utilitiesSectionOpen, "BUDDY & UTILITY", static_cast<int>(comp.utilityCatalog.size()));

        if (comp.utilitiesSectionOpen)
        {
            const auto body = getUtilitiesBodyBounds(comp);
            paintCatalogSection(comp.utilityCatalog, body, false, 351, MiMOLookAndFeel::familyTempo);
        }
    }

    // 5. Barra di scorrimento laterale cliccabile e trascinabile
    paintScrollbarOverlay(getSidebarContentHeight(comp));
    } // end else (catalogo non in ricerca)
    } // end clipState

    // 6. Pannello Popup Impostazioni (sempre fuori dalla clip region)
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

    // Hit-test Barra di scorrimento laterale (drag diretto o jump al click)
    {
        const float contentH = comp.sidebarSearchQuery.trim().isNotEmpty()
            ? getSidebarSearchContentHeight(comp)
            : getSidebarContentHeight(comp);
        const float maxScroll = getSidebarMaxScroll(h, contentH);
        const auto sb = getSidebarScrollbarTrackBounds(w, h);
        if (maxScroll > 0.0f && sb.expanded(6.0f, 0.0f).contains(pt))
        {
            const float norm = juce::jlimit(0.0f, 1.0f, (pt.y - sb.getY()) / std::max(1.0f, sb.getHeight()));
            comp.sidebarScrollY = norm * maxScroll;
            comp.dragMode = MainComponent::DragMode::DragSidebarScroll;
            comp.repaint();
            return true;
        }
    }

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

    if (getIntegratedHeaderBounds(w, h, comp.sidebarScrollY).contains(pt))
    {
        comp.integratedSectionOpen = !comp.integratedSectionOpen;
        clampSidebarScroll(comp);
        comp.repaint();
        return true;
    }

    if (comp.integratedSectionOpen)
    {
        const auto integBody = getIntegratedBodyBounds(w, h, comp.sidebarScrollY, comp.cameraSettingsOpen);
        const float cardX = integBody.getX() + 8.0f;
        const float cardW = integBody.getWidth() - 16.0f;

        // Clic sulla card del Modulo Pad Piezo -> Trascina Modulo Pad nel Canvas!
        const juce::Rectangle<float> drumCard(cardX, integBody.getY() + kIntDrumCardRelY, cardW, 44.0f);
        if (drumCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-drum", "Hardware P1", "Modulo Pad Piezo", "1-5 Sensori", "Trigger piezo I2C", juce::Colour(0xFFD97724), false, false, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card del Microfono -> Trascina Microfono nel Canvas!
        const juce::Rectangle<float> micCard(cardX, integBody.getY() + kIntMicCardRelY, cardW, 44.0f);
        if (micCard.contains(pt))
        {
            comp.draggedCatalogItem = { "integrated-mic", "Integrato", "Microfono Live & Pitch", "Audio In", "Trigger audio & Pitch CV", juce::Colour(0xFF2D9C7A), false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card della Webcam (MiMO Eye)
        const float camY = integBody.getY() + kIntCamCardRelY;
        const juce::Rectangle<float> camCardHeader(cardX, camY, cardW, 44.0f);
        const juce::Rectangle<float> camOptBtn(camCardHeader.getRight() - 64.0f, camY + 11.0f, 34.0f, 22.0f);

        // 1. Pulsante Opzioni fotocamera
        if (camOptBtn.contains(pt))
        {
            comp.cameraSettingsOpen = !comp.cameraSettingsOpen;
            clampSidebarScroll(comp);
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
            comp.draggedCatalogItem = { "hw-eye", "Integrato", "Modulo Mani AI", "Vision", "Tracking mani 3D DX/SX", MiMOLookAndFeel::familyInput, false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // 4. Clic sui 9 Moduli Vision AI -> Trascina nel Canvas!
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

        const float extraHdrY = faceGridY + 162.0f;

        // Clic sulla card Tastiera MIDI USB -> Trascina nel Canvas!
        const juce::Rectangle<float> kbdCard(cardX, extraHdrY + 22.0f, cardW, 44.0f);
        if (kbdCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-midi-keyboard", "Moduli", "Tastiera MIDI USB", "MIDI / CV", "Mini-Tastiera 1 Ottava & Pitch CV", juce::Colour(0xFF7B61FF), false, true, {} };
            comp.dragMode = MainComponent::DragMode::DragSidebarItem;
            comp.currentMousePos = pt;
            comp.repaint();
            return true;
        }

        // Clic sulla card Controller MIDI Macro -> Trascina nel Canvas!
        const juce::Rectangle<float> ctrlCard(cardX, extraHdrY + 72.0f, cardW, 44.0f);
        if (ctrlCard.contains(pt))
        {
            comp.draggedCatalogItem = { "hw-midi-controller", "Moduli", "Controller MIDI Macro", "MIDI CC", "4 Fader Macro CC per Modulazione CV", juce::Colour(0xFFE05A47), false, true, {} };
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
        float cy = body.getY() + kSidebarBodyPadV;

        for (size_t scIdx = 0; scIdx < subCats.size(); ++scIdx)
        {
            const juce::String& sc = subCats[scIdx];
            const bool isOpen = comp.isSubFolderOpen(sc);

            juce::Rectangle<float> folderHdr(body.getX() + 6.0f, cy, body.getWidth() - 12.0f, 24.0f);
            if (folderHdr.contains(pt))
            {
                comp.toggleSubFolder(sc);
                clampSidebarScroll(comp);
                comp.repaint();
                return true;
            }

            cy += kSidebarSubHdrStep;

            if (isOpen)
            {
                for (const auto& item : catalog)
                {
                    const juce::String cat = item.category.isNotEmpty() ? item.category : "Altro";
                    if (cat != sc) continue;

                    juce::Rectangle<float> itemCard(body.getX() + 10.0f, cy, body.getWidth() - 20.0f, kSidebarItemCardH);

                    if (isInstSection && item.id == "ins-drum-analog")
                    {
                        juce::Rectangle<float> dropBtn(itemCard.getRight() - 94.0f, itemCard.getY() + 7.0f, 76.0f, 22.0f);
                        if (dropBtn.contains(pt))
                        {
                            comp.drumVoicesDropdownOpen = !comp.drumVoicesDropdownOpen;
                            clampSidebarScroll(comp);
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
                    cy += kSidebarItemCardStep;

                    if (isInstSection && item.id == "ins-drum-analog" && comp.drumVoicesDropdownOpen)
                    {
                        for (const auto& sv : singleVoices)
                        {
                            juce::Rectangle<float> svCard(body.getX() + 20.0f, cy, body.getWidth() - 30.0f, kSidebarVoiceCardH);
                            if (svCard.contains(pt))
                            {
                                comp.dragMode = MainComponent::DragMode::DragSidebarItem;
                                comp.draggedCatalogItem = sv;
                                comp.currentMousePos = pt;
                                comp.repaint();
                                return true;
                            }
                            cy += kSidebarVoiceCardStep;
                        }
                    }
                }
                cy += kSidebarOpenSubGap;
            }
            else
            {
                cy += kSidebarClosedSubGap;
            }
        }
        return false;
    };

    // 6. Header e Catalogo Strumenti
    if (getInstrumentsHeaderBounds(comp).contains(pt))
    {
        comp.instrumentsSectionOpen = !comp.instrumentsSectionOpen;
        clampSidebarScroll(comp);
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
        clampSidebarScroll(comp);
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
        clampSidebarScroll(comp);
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
        const float contentH = comp.sidebarSearchQuery.trim().isNotEmpty()
            ? getSidebarSearchContentHeight(comp)
            : getSidebarContentHeight(comp);
        const float maxScroll = getSidebarMaxScroll(h, contentH);
        comp.sidebarScrollY = juce::jlimit(0.0f, maxScroll, comp.sidebarScrollY - wheel.deltaY * 145.0f);
        comp.repaint();
        return true;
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
    if (comp.dragMode == MainComponent::DragMode::DragSidebarScroll)
    {
        const float contentH = comp.sidebarSearchQuery.trim().isNotEmpty()
            ? getSidebarSearchContentHeight(comp)
            : getSidebarContentHeight(comp);
        const float maxScroll = getSidebarMaxScroll(comp.getHeight(), contentH);
        const auto sb = getSidebarScrollbarTrackBounds(comp.getWidth(), comp.getHeight());
        const float norm = juce::jlimit(0.0f, 1.0f, (pt.y - sb.getY()) / std::max(1.0f, sb.getHeight()));
        comp.sidebarScrollY = norm * maxScroll;
        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
