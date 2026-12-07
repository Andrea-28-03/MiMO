#include "CommunityView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include "PresetCatalog.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

constexpr float kCardHeight = 76.0f;
constexpr float kCardGap = 8.0f;

struct CommunityLayout
{
    juce::Rectangle<float> panel, statusBadge, importBtn, scanVstBtn, refreshBtn;
    juce::Rectangle<float> searchBox, searchClearBtn, filterRail, cat7Btn, clearAllChipBtn;
    juce::Rectangle<float> bannerRect, bannerActionBtn, listArea, listScrollTrack, inspectorArea, resetFiltersBtn;
    juce::Rectangle<float> primaryCtaBtn, openFolderBtn, removeBtn, confirmRemoveBtn, cancelRemoveBtn;
    std::vector<juce::Rectangle<float>> filterChips;
};

CommunityLayout computeLayout(const MainComponent& comp, bool hasBanner, bool hasAnyFilter)
{
    CommunityLayout l;
    l.panel = CommunityView::getPanelBounds(comp);
    const float pad = 18.0f, innerW = l.panel.getWidth() - pad * 2.0f;
    const float x0 = l.panel.getX() + pad, y0 = l.panel.getY() + 14.0f, rightX = l.panel.getRight() - pad;

    l.refreshBtn = { rightX - 134.0f, y0, 134.0f, 30.0f };
    l.scanVstBtn = { l.refreshBtn.getX() - 132.0f, y0, 124.0f, 30.0f };
    l.importBtn  = { l.scanVstBtn.getX() - 178.0f, y0, 170.0f, 30.0f };
    l.statusBadge = { x0 + 258.0f, y0 + 2.0f, juce::jmax(118.0f, l.importBtn.getX() - x0 - 270.0f), 26.0f };

    const float row2Y = y0 + 42.0f;
    l.searchBox = { x0, row2Y, juce::jlimit(190.0f, 270.0f, innerW * 0.25f), 30.0f };
    l.searchClearBtn = { l.searchBox.getRight() - 25.0f, row2Y + 5.0f, 20.0f, 20.0f };

    const float chipWidths[6] = { 54.0f, 76.0f, 60.0f, 54.0f, 56.0f, 78.0f };
    const float totalChipsW = 384.0f, railX = l.searchBox.getRight() + 12.0f;
    const float rightControlsSpace = 104.0f + 138.0f + (hasAnyFilter ? 74.0f : 0.0f);
    if (railX + totalChipsW <= rightX - rightControlsSpace)
    {
        l.filterRail = { railX, row2Y, totalChipsW, 30.0f };
        float cx = railX + 3.0f;
        for (int i = 0; i < 6; ++i) { l.filterChips.push_back({ cx, row2Y + 3.0f, chipWidths[i], 24.0f }); cx += chipWidths[i]; }
    }
    else
    {
        l.filterRail = { railX, row2Y, juce::jmax(160.0f, rightX - rightControlsSpace - railX), 30.0f };
        const float eachW = (l.filterRail.getWidth() - 6.0f) / 6.0f;
        for (int i = 0; i < 6; ++i)
            l.filterChips.push_back({ l.filterRail.getX() + 3.0f + static_cast<float>(i) * eachW, row2Y + 3.0f, eachW, 24.0f });
    }

    l.cat7Btn = { l.filterRail.getRight() + 10.0f, row2Y + 1.0f, 136.0f, 28.0f };
    if (hasAnyFilter) l.clearAllChipBtn = { l.cat7Btn.getRight() + 8.0f, row2Y + 1.0f, 68.0f, 28.0f };

    const float bodyTop = row2Y + 42.0f + (hasBanner ? 36.0f : 0.0f);
    if (hasBanner)
    {
        l.bannerRect = { x0, row2Y + 38.0f, innerW, 30.0f };
        l.bannerActionBtn = { l.bannerRect.getRight() - 102.0f, l.bannerRect.getY() + 4.0f, 94.0f, 22.0f };
    }

    const float bodyH = juce::jmax(190.0f, l.panel.getBottom() - 16.0f - bodyTop);
    const float listW = std::floor(juce::jlimit(340.0f, 540.0f, innerW * 0.45f));
    l.listArea = { x0, bodyTop, listW, bodyH };
    l.listScrollTrack = { l.listArea.getRight() - 9.0f, l.listArea.getY() + 8.0f, 4.0f, juce::jmax(20.0f, bodyH - 16.0f) };
    l.inspectorArea = { l.listArea.getRight() + 14.0f, bodyTop, innerW - listW - 14.0f, bodyH };
    l.resetFiltersBtn = { l.listArea.getCentreX() - 84.0f, l.listArea.getCentreY() + 20.0f, 168.0f, 32.0f };

    const float insPad = 18.0f, insInnerW = l.inspectorArea.getWidth() - insPad * 2.0f;
    const float insX = l.inspectorArea.getX() + insPad, secY = l.inspectorArea.getBottom() - 44.0f;
    l.primaryCtaBtn    = { insX, secY - 46.0f, insInnerW, 36.0f };
    l.openFolderBtn    = { insX, secY, juce::jmin(168.0f, insInnerW * 0.54f), 28.0f };
    l.removeBtn        = { l.inspectorArea.getRight() - insPad - 96.0f, secY, 96.0f, 28.0f };
    l.confirmRemoveBtn = { l.inspectorArea.getRight() - insPad - 172.0f, secY, 90.0f, 28.0f };
    l.cancelRemoveBtn  = { l.confirmRemoveBtn.getRight() + 8.0f, secY, 74.0f, 28.0f };
    return l;
}

juce::Colour colourForItem(const mimo::data::CommunityItem& item) noexcept
{
    if (item.type == "vst3_scanned") return item.isInstrument ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::familyEffect;
    if (item.type == "mimo_pack")    return MiMOLookAndFeel::familyMix;
    if (item.type == "lua_script")   return MiMOLookAndFeel::familyTempo;
    if (item.type == "sf2_bank")     return MiMOLookAndFeel::familyInstrument;
    return MiMOLookAndFeel::familyInput;
}

juce::Colour colourForCategory7(mimo::data::CommunityCategory7 cat) noexcept
{
    switch (cat)
    {
        case mimo::data::CommunityCategory7::Instruments:  return MiMOLookAndFeel::familyInstrument;
        case mimo::data::CommunityCategory7::Effects:      return MiMOLookAndFeel::familyEffect;
        case mimo::data::CommunityCategory7::TempoBuddy:   return MiMOLookAndFeel::familyTempo;
        case mimo::data::CommunityCategory7::SamplesKits:  return MiMOLookAndFeel::familyInstrument;
        case mimo::data::CommunityCategory7::VisualLights: return MiMOLookAndFeel::familyVisual;
        case mimo::data::CommunityCategory7::PatchScenes:  return MiMOLookAndFeel::familyMix;
        default:                                           return MiMOLookAndFeel::familyInput;
    }
}

juce::Colour colourForFilterChip(int idx) noexcept
{
    static const juce::Colour* cols[6]; (void)cols;
    if (idx == 1 || idx == 2) return MiMOLookAndFeel::familyMix;
    if (idx == 3) return MiMOLookAndFeel::familyTempo;
    if (idx == 4) return MiMOLookAndFeel::familyEffect;
    if (idx == 5) return MiMOLookAndFeel::familyInstrument;
    return MiMOLookAndFeel::familyInput;
}

juce::String shortBadgeForItem(const mimo::data::CommunityItem& item)
{
    if (item.type == "vst3_scanned")   return item.isInstrument ? "VST INST" : "VST FX";
    if (item.type == "vst3_directory") return "WEB";
    if (item.type == "mimo_pack")      return "MIMO";
    if (item.type == "lua_script")     return "LUA";
    if (item.type == "sf2_bank")       return "SF2";
    return "PACK";
}

bool shouldShowBanner(const CommunityViewState& st, juce::String& outText, bool& outIsError, bool& outIsScanning)
{
    auto& host = mimo::dsp::PluginHostManager::instance();
    if (host.isScanning())
    {
        outIsScanning = true; outIsError = false;
        outText = "Scansione VST3 (" + juce::String(juce::jlimit(0, 100, static_cast<int>(std::round(host.getScanProgress() * 100.0f))))
                  + "%): " + host.getScanStatusText();
        return true;
    }
    if (st.marketplace.getSyncStatus() == mimo::data::MarketplaceSyncStatus::SyncError)
    {
        outIsScanning = false; outIsError = true;
        outText = st.marketplace.getSyncStatusText();
        return true;
    }
    if (st.feedbackBannerText.isNotEmpty() && (juce::Time::getMillisecondCounterHiRes() * 0.001) < st.feedbackExpireTimeSec)
    {
        outIsScanning = false; outIsError = st.feedbackIsError;
        outText = st.feedbackBannerText;
        return true;
    }
    return false;
}

bool hasActiveFilters(const CommunityViewState& st) noexcept
{
    return st.filter != mimo::data::CommunityFilterKind::All
           || st.category7 != mimo::data::CommunityCategory7::All
           || st.searchQuery.isNotEmpty();
}

void resetAllFilters(CommunityViewState& st) noexcept
{
    st.filter = mimo::data::CommunityFilterKind::All;
    st.category7 = mimo::data::CommunityCategory7::All;
    st.searchQuery.clear();
    st.searchFocused = false;
    st.targetListScrollY = 0.0f;
    st.listScrollY = 0.0f;
}

void drawStudioActionBtn(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent,
                         const juce::String& txt, bool hovered, bool solidFill = false)
{
    if (solidFill)
    {
        ui::drawAmbientShadow(g, r, 9.0f, hovered ? 1.25f : 0.75f);
        const auto bg = hovered ? accent.brighter(0.10f) : accent;
        g.setColour(bg);
        g.fillRoundedRectangle(r, 9.0f);
        g.setColour(juce::Colours::white.withAlpha(0.28f));
        g.drawLine(r.getX() + 9.0f, r.getY() + 1.0f, r.getRight() - 9.0f, r.getY() + 1.0f, 1.0f);
        g.setColour(ui::contrastTextOn(bg));
        g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
        g.drawText(txt, r.reduced(10.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
        return;
    }
    const bool dark = MiMOLookAndFeel::isDarkMode;
    ui::drawStudioPanel(g, r, 9.0f, accent, hovered ? (dark ? 0.22f : 0.24f) : (dark ? 0.11f : 0.14f),
                        hovered ? accent.withAlpha(0.90f) : accent.withAlpha(0.55f),
                        hovered ? 1.4f : 1.15f, hovered ? 0.9f : 0.4f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
    g.drawText(txt, r.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
}

} // namespace

juce::Rectangle<float> CommunityView::getPanelBounds(const MainComponent& comp) noexcept
{
    return { 16.0f, 16.0f,
             juce::jmax(540.0f, static_cast<float>(comp.getWidth()) - 32.0f),
             juce::jmax(360.0f, static_cast<float>(comp.getHeight()) - 86.0f) };
}

juce::Rectangle<float> CommunityView::getFilterChipBounds(const MainComponent& comp, int filterIdx) noexcept
{
    const auto l = computeLayout(comp, false, hasActiveFilters(comp.communityState));
    return l.filterChips.empty() ? juce::Rectangle<float>{}
                                 : l.filterChips[static_cast<size_t>(juce::jlimit(0, static_cast<int>(l.filterChips.size()) - 1, filterIdx))];
}

void CommunityView::setFeedback(MainComponent& comp, const juce::String& text, bool isError)
{
    comp.communityState.feedbackBannerText = text;
    comp.communityState.feedbackIsError = isError;
    comp.communityState.feedbackExpireTimeSec = juce::Time::getMillisecondCounterHiRes() * 0.001 + 6.0;
    comp.repaint();
}

void CommunityView::paint(juce::Graphics& g, MainComponent& comp)
{
    auto& st = comp.communityState;
    const bool dark = MiMOLookAndFeel::isDarkMode;
    juce::String bannerText;
    bool bannerIsError = false, bannerIsScanning = false;
    const bool hasBanner = shouldShowBanner(st, bannerText, bannerIsError, bannerIsScanning);
    const bool anyFilter = hasActiveFilters(st);

    const auto l = computeLayout(comp, hasBanner, anyFilter);
    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(
        st.marketplace.getFilteredItems(st.filter, st.searchQuery), st.category7);

    bool selectedPresent = false;
    mimo::data::CommunityItem selectedItem;
    for (const auto& it : filtered)
    {
        if (it.id == st.selectedItemId) { selectedItem = it; selectedPresent = true; break; }
    }
    if (!selectedPresent && !filtered.empty())
    {
        selectedItem = filtered.front();
        st.selectedItemId = selectedItem.id;
        st.pendingRemoveConfirm = false;
        selectedPresent = true;
    }

    ui::drawStudioPanel(g, l.panel, 16.0f, juce::Colours::transparentBlack, 0.0f, juce::Colours::transparentBlack, 1.25f, 1.0f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 17.5f, juce::Font::bold));
    g.drawText("COMMUNITY & LIBRERIA", static_cast<int>(l.panel.getX() + 18.0f),
               static_cast<int>(l.panel.getY() + 14.0f), 245, 30, juce::Justification::centredLeft, true);

    if (l.statusBadge.getWidth() > 90.0f)
    {
        const auto syncState = st.marketplace.getSyncStatus();
        juce::Colour badgeCol = MiMOLookAndFeel::familyMix;
        if (syncState == mimo::data::MarketplaceSyncStatus::Refreshing)           badgeCol = MiMOLookAndFeel::familyTempo;
        else if (syncState == mimo::data::MarketplaceSyncStatus::OfflineFallback) badgeCol = MiMOLookAndFeel::crayonPeach;
        else if (syncState == mimo::data::MarketplaceSyncStatus::SyncError)       badgeCol = MiMOLookAndFeel::crayonCherry;

        const float pulse = (syncState == mimo::data::MarketplaceSyncStatus::Refreshing)
                                ? (0.5f + 0.5f * std::sin(st.uiPulsePhase)) : 0.25f;
        ui::drawStudioPanel(g, l.statusBadge, 9.0f, badgeCol, 0.13f, badgeCol.withAlpha(0.55f), 1.1f, 0.3f);
        ui::drawStatusDot(g, { l.statusBadge.getX() + 12.0f, l.statusBadge.getCentreY() }, 3.4f, badgeCol, pulse);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.6f, juce::Font::bold));
        g.drawText(st.marketplace.getSyncStatusText(), l.statusBadge.withTrimmedLeft(20.0f).reduced(4.0f, 0.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);
    }

    const bool isScanning = mimo::dsp::PluginHostManager::instance().isScanning();
    drawStudioActionBtn(g, l.importBtn, MiMOLookAndFeel::familyMix, "+ Importa .mimo/.sf2/.lua", st.hoveredControlKey == "import");
    drawStudioActionBtn(g, l.scanVstBtn, isScanning ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::familyEffect,
                        isScanning ? "Stop Scansione" : "Scansiona VST3", st.hoveredControlKey == "scan");
    drawStudioActionBtn(g, l.refreshBtn, MiMOLookAndFeel::familyInput,
                        st.marketplace.isRefreshing() ? "Aggiornamento..." : "Aggiorna Indice", st.hoveredControlKey == "refresh");

    // Search Input
    const bool searchHover = (st.hoveredControlKey == "search");
    ui::drawRecessedRail(g, l.searchBox, 9.0f,
                         st.searchFocused ? MiMOLookAndFeel::familyInput
                                          : (searchHover ? MiMOLookAndFeel::familyInput.withAlpha(0.55f) : MiMOLookAndFeel::borderSubtle),
                         st.searchFocused ? 1.6f : 1.1f);
    ui::drawSearchIcon(g, { l.searchBox.getX() + 7.0f, l.searchBox.getCentreY() - 8.0f, 16.0f, 16.0f },
                       st.searchFocused ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::inkMuted);

    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::plain));
    const auto textArea = l.searchBox.withTrimmedLeft(26.0f).withTrimmedRight(st.searchQuery.isNotEmpty() ? 26.0f : 8.0f);
    if (st.searchQuery.isNotEmpty())
    {
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText(st.searchQuery + (st.searchFocused ? "|" : ""), textArea.toNearestInt(), juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::crayonCherry.withAlpha(st.hoveredControlKey == "search_clear" ? 0.28f : 0.16f));
        g.fillRoundedRectangle(l.searchClearBtn, 6.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
        g.drawText("X", l.searchClearBtn.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.drawText(st.searchFocused ? "Scrivi per cercare...|" : "Cerca plugin, pack, script...",
                   textArea.toNearestInt(), juce::Justification::centredLeft, true);
    }

    // Segmented Filter Rail con pillola scorrevole 60 FPS
    ui::drawRecessedRail(g, l.filterRail, 9.0f);
    const int activeFi = juce::jlimit(0, 5, static_cast<int>(st.filter));
    if (activeFi < static_cast<int>(l.filterChips.size()))
    {
        const auto targetChip = l.filterChips[static_cast<size_t>(activeFi)];
        if (!st.filterAnimInit || std::abs(st.filterAnimX - targetChip.getX()) > 500.0f)
        {
            st.filterAnimX = targetChip.getX();
            st.filterAnimW = targetChip.getWidth();
            st.filterAnimInit = true;
        }
        ui::drawSlidingPill(g, { st.filterAnimX, targetChip.getY(), st.filterAnimW, targetChip.getHeight() },
                            colourForFilterChip(activeFi), 7.0f);
    }

    const char* chipLabels[6] = { "Tutti", "Installati", ".mimo", ".lua", "VST3", "SoundFont" };
    for (int i = 0; i < static_cast<int>(l.filterChips.size()); ++i)
    {
        const auto& r = l.filterChips[static_cast<size_t>(i)];
        if (r.isEmpty()) continue;
        const bool active = (activeFi == i);
        if (!active && st.hoveredFilterIndex == i)
        {
            g.setColour(colourForFilterChip(i).withAlpha(dark ? 0.14f : 0.16f));
            g.fillRoundedRectangle(r, 7.0f);
        }
        g.setColour(active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.6f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(chipLabels[i], r.toNearestInt(), juce::Justification::centred, true);
    }

    // Category7 Pill colorata sulla famiglia V4
    {
        const bool catActive = (st.category7 != mimo::data::CommunityCategory7::All), hov = (st.hoveredControlKey == "cat7");
        const auto catCol = colourForCategory7(st.category7);
        ui::drawStudioPanel(g, l.cat7Btn, 9.0f, catCol, catActive ? 0.18f : (hov ? 0.10f : 0.0f),
                            (catActive || hov) ? catCol.withAlpha(0.75f) : juce::Colours::transparentBlack,
                            catActive ? 1.35f : 1.1f, 0.35f);
        ui::drawStatusDot(g, { l.cat7Btn.getX() + 11.0f, l.cat7Btn.getCentreY() }, 3.2f, catCol);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.5f, catActive ? juce::Font::bold : juce::Font::plain));
        g.drawText(mimo::data::CommunityMarketplace::getCategory7Label(st.category7),
                   l.cat7Btn.withTrimmedLeft(18.0f).reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    if (anyFilter && !l.clearAllChipBtn.isEmpty())
        drawStudioActionBtn(g, l.clearAllChipBtn, MiMOLookAndFeel::crayonCherry, "Azzera", st.hoveredControlKey == "clear_all");

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    g.drawText(juce::String(static_cast<int>(filtered.size())) + " elementi",
               static_cast<int>(l.panel.getRight() - 108.0f), static_cast<int>(l.searchBox.getY()), 90, 30, juce::Justification::centredRight);

    if (hasBanner)
    {
        const auto bCol = bannerIsError ? MiMOLookAndFeel::crayonCherry
                                        : (bannerIsScanning ? MiMOLookAndFeel::familyEffect : MiMOLookAndFeel::familyMix);
        ui::drawStudioPanel(g, l.bannerRect, 9.0f, bCol, 0.14f, bCol.withAlpha(0.65f), 1.15f, 0.35f);
        if (bannerIsScanning)
            ui::drawStatusDot(g, { l.bannerRect.getX() + 14.0f, l.bannerRect.getCentreY() }, 3.6f, bCol, 0.5f + 0.5f * std::sin(st.uiPulsePhase * 1.4f));
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText(bannerText, l.bannerRect.withTrimmedLeft(bannerIsScanning ? 24.0f : 12.0f).withTrimmedRight(108.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);

        if (bannerIsError)
            drawStudioActionBtn(g, l.bannerActionBtn, MiMOLookAndFeel::familyTempo, "Riprova", st.hoveredControlKey == "retry");
        else if (bannerIsScanning)
        {
            const float prog = juce::jlimit(0.0f, 1.0f, mimo::dsp::PluginHostManager::instance().getScanProgress());
            const auto bar = l.bannerActionBtn.reduced(2.0f, 6.0f);
            ui::drawRecessedRail(g, bar, 4.5f);
            g.setColour(MiMOLookAndFeel::familyEffect);
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * prog), 4.5f);
        }
    }

    // Master List Container
    ui::drawRecessedRail(g, l.listArea, 13.0f);
    if (filtered.empty())
    {
        ui::drawSearchIcon(g, { l.listArea.getCentreX() - 15.0f, l.listArea.getCentreY() - 52.0f, 30.0f, 30.0f }, MiMOLookAndFeel::inkMuted);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 13.5f, juce::Font::bold));
        g.drawText("Nessuna risorsa trovata per i filtri correnti",
                   l.listArea.reduced(18).withHeight(26.0f).withY(l.listArea.getCentreY() - 16.0f).toNearestInt(), juce::Justification::centred, true);
        drawStudioActionBtn(g, l.resetFiltersBtn, MiMOLookAndFeel::familyInput, "Azzera Tutti i Filtri", st.hoveredControlKey == "empty_reset", true);
    }
    else
    {
        const float totalContentH = static_cast<float>(filtered.size()) * (kCardHeight + kCardGap) + 12.0f;
        const float maxScroll = juce::jmax(0.0f, totalContentH - l.listArea.getHeight());
        st.targetListScrollY = juce::jlimit(0.0f, maxScroll, st.targetListScrollY);
        st.listScrollY = juce::jlimit(0.0f, maxScroll, st.listScrollY);

        juce::Graphics::ScopedSaveState clipGuard(g);
        g.reduceClipRegion(l.listArea.reduced(4.0f).toNearestInt());

        float cy = l.listArea.getY() + 8.0f - st.listScrollY;
        const float cardW = l.listArea.getWidth() - (maxScroll > 2.0f ? 22.0f : 16.0f);
        for (size_t i = 0; i < filtered.size(); ++i)
        {
            const auto& item = filtered[i];
            const juce::Rectangle<float> card(l.listArea.getX() + 8.0f, cy, cardW, kCardHeight);
            cy += kCardHeight + kCardGap;
            if (card.getBottom() < l.listArea.getY() || card.getY() > l.listArea.getBottom()) continue;

            const bool isSel = (item.id == st.selectedItemId), isHov = (st.hoveredCardIndex == static_cast<int>(i));
            const auto typeCol = colourForItem(item);
            const auto drawCard = (isHov && !isSel) ? card.translated(2.0f, 0.0f) : card;

            ui::drawStudioPanel(g, drawCard, 11.0f, typeCol,
                                isSel ? (dark ? 0.16f : 0.19f) : (isHov ? (dark ? 0.09f : 0.11f) : 0.0f),
                                isSel ? typeCol : (isHov ? typeCol.withAlpha(0.62f) : juce::Colours::transparentBlack),
                                isSel ? 1.85f : (isHov ? 1.35f : 1.05f), isSel ? 0.85f : (isHov ? 0.7f : 0.25f));
            ui::drawClippedLeftStripe(g, drawCard, 11.0f, typeCol.withAlpha(isSel || isHov ? 0.95f : 0.72f), 4.5f);

            const juce::String statusTxt = item.type == "vst3_scanned" ? "VST3 Pronto"
                                         : (item.isBuiltin ? "Incluso" : (item.isInstalled ? "Installato" : "Disponibile"));
            const auto statusCol = item.isInstalled ? MiMOLookAndFeel::familyMix : MiMOLookAndFeel::familyInput;
            const juce::Rectangle<float> stPill(drawCard.getRight() - 88.0f, drawCard.getY() + 10.0f, 78.0f, 19.0f);
            g.setColour(statusCol.withAlpha(dark ? 0.18f : 0.22f));
            g.fillRoundedRectangle(stPill, 6.5f);
            ui::drawStatusDot(g, { stPill.getX() + 9.0f, stPill.getCentreY() }, 2.7f, statusCol);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 9.3f, juce::Font::bold));
            g.drawText(statusTxt, stPill.withTrimmedLeft(14.0f).toNearestInt(), juce::Justification::centred);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 13.5f, juce::Font::bold));
            g.drawText(item.name, static_cast<int>(drawCard.getX() + 14.0f), static_cast<int>(drawCard.getY() + 9.0f),
                       static_cast<int>(stPill.getX() - drawCard.getX() - 20.0f), 20, juce::Justification::centredLeft, true);

            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::plain));
            g.drawText(item.summary, static_cast<int>(drawCard.getX() + 14.0f), static_cast<int>(drawCard.getY() + 30.0f),
                       static_cast<int>(drawCard.getWidth() - 24.0f), 17, juce::Justification::centredLeft, true);

            const juce::Rectangle<float> badge(drawCard.getX() + 14.0f, drawCard.getBottom() - 23.0f, 56.0f, 16.0f);
            ui::drawContrastPill(g, badge, 5.0f, typeCol, shortBadgeForItem(item), 8.8f);

            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 9.8f, juce::Font::plain));
            g.drawText(item.author + "  |  v" + item.version, static_cast<int>(badge.getRight() + 8.0f), static_cast<int>(badge.getY()),
                       static_cast<int>(drawCard.getRight() - badge.getRight() - 18.0f), 16, juce::Justification::centredLeft, true);
        }
        ui::drawScrollbarThumb(g, l.listScrollTrack, st.listScrollY, totalContentH, l.listArea.getHeight());
    }

    // Right Detail Inspector
    const auto insTypeCol = selectedPresent ? colourForItem(selectedItem) : juce::Colours::transparentBlack;
    ui::drawStudioPanel(g, l.inspectorArea, 14.0f, insTypeCol, selectedPresent ? 0.04f : 0.0f, juce::Colours::transparentBlack, 1.2f, 0.85f);

    if (!selectedPresent)
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 13.0f, juce::Font::plain));
        g.drawFittedText("Seleziona una risorsa dalla lista per ispezionare licenza, requisiti e azioni Studio.",
                         l.inspectorArea.reduced(26).toNearestInt(), juce::Justification::centred, 3);
    }
    else
    {
        ui::drawClippedTopBar(g, l.inspectorArea, 14.0f, insTypeCol, 4.5f);
        const float ix = l.inspectorArea.getX() + 18.0f, iw = l.inspectorArea.getWidth() - 36.0f;
        float iy = l.inspectorArea.getY() + 18.0f;

        const juce::Rectangle<float> catPill(ix, iy, juce::jmin(185.0f, iw * 0.55f), 23.0f);
        ui::drawContrastPill(g, catPill, 7.0f, insTypeCol, selectedItem.category, 10.2f);

        const juce::Rectangle<float> licPill(catPill.getRight() + 8.0f, iy, l.inspectorArea.getRight() - 18.0f - (catPill.getRight() + 8.0f), 23.0f);
        if (licPill.getWidth() > 54.0f)
        {
            ui::drawRecessedRail(g, licPill, 7.0f);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 10.2f, juce::Font::bold));
            g.drawText("Licenza: " + selectedItem.license, licPill.reduced(6, 0).toNearestInt(), juce::Justification::centred, true);
        }

        iy += 34.0f;
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 20.0f, juce::Font::bold));
        g.drawText(selectedItem.name, static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), 26, juce::Justification::centredLeft, true);

        iy += 28.0f;
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::plain));
        g.drawText("di " + selectedItem.author + "   |   v" + selectedItem.version
                       + (selectedItem.isInstalled ? "   |   Pronto all'uso" : "   |   Catalogo"),
                   static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), 18, juce::Justification::centredLeft, true);

        iy += 28.0f;
        const float descMaxH = juce::jmax(52.0f, l.primaryCtaBtn.getY() - iy - 84.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 12.6f, juce::Font::plain));
        g.drawFittedText(selectedItem.description.isNotEmpty() ? selectedItem.description : selectedItem.summary,
                         static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), static_cast<int>(descMaxH), juce::Justification::topLeft, 6);

        const float reqY = l.primaryCtaBtn.getY() - 74.0f;
        if (reqY > iy + 24.0f)
        {
            const juce::Rectangle<float> reqBox(ix, reqY, iw, 60.0f);
            ui::drawRecessedRail(g, reqBox, 10.0f);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.86f));
            g.setFont(juce::Font("Segoe UI", 10.8f, juce::Font::bold));
            g.drawText("Requisiti: " + selectedItem.requirements, reqBox.reduced(10, 6).withHeight(20).toNearestInt(), juce::Justification::centredLeft, true);

            const juce::String pathLine = selectedItem.localInstalledPath.isNotEmpty()
                                              ? ("Percorso: " + juce::File(selectedItem.localInstalledPath).getFileName() + " (" + selectedItem.localInstalledPath + ")")
                                              : (selectedItem.sourceUrl.isNotEmpty() ? ("Sorgente: " + selectedItem.sourceUrl) : "Incluso nel catalogo Studio");
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 10.3f, juce::Font::plain));
            g.drawText(pathLine, reqBox.reduced(10, 6).withTrimmedTop(24).toNearestInt(), juce::Justification::centredLeft, true);
        }

        juce::String primaryText = "Apri Pagina Ufficiale";
        if (selectedItem.type == "vst3_scanned")                                          primaryText = "Carica nello Studio (Bridge VST3)";
        else if (selectedItem.type == "mimo_pack" && selectedItem.isInstalled)           primaryText = "Carica Pack (.mimo) in Studio & Live";
        else if (selectedItem.type == "lua_script" && selectedItem.isInstalled)          primaryText = "Apri Script Lua nello Studio";
        else if (selectedItem.type == "sf2_bank" && selectedItem.isInstalled)            primaryText = "Usa SoundBank nello Studio";
        else if (selectedItem.bundledRelativePath.isNotEmpty() && !selectedItem.isInstalled) primaryText = "Installa in CommunityPacks";

        drawStudioActionBtn(g, l.primaryCtaBtn, insTypeCol, primaryText, st.hoveredControlKey == "primary_cta", true);
        drawStudioActionBtn(g, l.openFolderBtn, MiMOLookAndFeel::familyInput, "Apri Cartella Packs", st.hoveredControlKey == "open_folder");

        const bool canRemove = !selectedItem.isBuiltin && !selectedItem.isExternalScanItem && selectedItem.isInstalled;
        if (canRemove)
        {
            if (!st.pendingRemoveConfirm)
                drawStudioActionBtn(g, l.removeBtn, MiMOLookAndFeel::crayonCherry, "Rimuovi", st.hoveredControlKey == "remove");
            else
            {
                drawStudioActionBtn(g, l.confirmRemoveBtn, MiMOLookAndFeel::crayonCherry, "Conferma", st.hoveredControlKey == "confirm_remove", true);
                drawStudioActionBtn(g, l.cancelRemoveBtn, MiMOLookAndFeel::familyInput, "Annulla", st.hoveredControlKey == "cancel_remove");
            }
        }
    }

    if (st.hoveredTip.isNotEmpty() && !st.hoveredTipRect.isEmpty())
        ui::drawFloatingTooltip(g, st.hoveredTipRect, st.hoveredTip, comp.getWidth());
}

bool CommunityView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& /*e*/)
{
    auto& st = comp.communityState;
    juce::String unusedText; bool unusedErr = false, unusedScan = false;
    const bool hasBanner = shouldShowBanner(st, unusedText, unusedErr, unusedScan);
    const auto l = computeLayout(comp, hasBanner, hasActiveFilters(st));

    if (!l.panel.contains(pt)) { st.searchFocused = false; st.pendingRemoveConfirm = false; return false; }

    if (l.importBtn.contains(pt))
    {
        st.searchFocused = false;
        st.activeChooser = std::make_unique<juce::FileChooser>(
            "Importa pacchetto .mimo, SoundFont .sf2 o script .lua",
            mimo::data::CommunityMarketplace::getCommunityPacksDirectory(), "*.mimo;*.sf2;*.lua");
        st.activeChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [&comp](const juce::FileChooser& chooser)
            {
                const auto file = chooser.getResult();
                comp.communityState.activeChooser.reset();
                if (!file.existsAsFile()) return;
                juce::String newId, msg;
                const bool ok = comp.communityState.marketplace.importLocalFile(file, newId, msg);
                if (ok && newId.isNotEmpty()) comp.communityState.selectedItemId = newId;
                CommunityView::setFeedback(comp, msg, !ok);
                PresetCatalog::initCatalogs(comp.instrumentCatalog, comp.effectCatalog, comp.utilityCatalog, comp.visualCatalog);
                comp.repaint();
            });
        return true;
    }

    if (l.scanVstBtn.contains(pt))
    {
        st.searchFocused = false;
        auto& host = mimo::dsp::PluginHostManager::instance();
        if (host.isScanning()) host.cancelScan(); else host.startBackgroundScan(false);
        comp.repaint();
        return true;
    }

    if (l.refreshBtn.contains(pt))
    {
        st.searchFocused = false;
        st.marketplace.refreshIndexAsync();
        comp.repaint();
        return true;
    }

    if (hasBanner && l.bannerActionBtn.contains(pt) && st.marketplace.getSyncStatus() == mimo::data::MarketplaceSyncStatus::SyncError)
    {
        st.marketplace.clearSyncError();
        st.marketplace.refreshIndexAsync();
        comp.repaint();
        return true;
    }

    if (st.searchQuery.isNotEmpty() && l.searchClearBtn.contains(pt))
    {
        st.searchQuery.clear(); st.targetListScrollY = 0.0f; st.searchFocused = true;
        comp.repaint();
        return true;
    }
    if (l.searchBox.contains(pt)) { st.searchFocused = true; comp.repaint(); return true; }
    st.searchFocused = false;

    for (int i = 0; i < static_cast<int>(l.filterChips.size()); ++i)
    {
        if (l.filterChips[static_cast<size_t>(i)].contains(pt))
        {
            st.filter = static_cast<mimo::data::CommunityFilterKind>(i);
            st.targetListScrollY = 0.0f;
            st.pendingRemoveConfirm = false;
            comp.repaint();
            return true;
        }
    }

    if (l.cat7Btn.contains(pt))
    {
        juce::PopupMenu menu;
        for (int c = 0; c <= 7; ++c)
        {
            const auto cat = static_cast<mimo::data::CommunityCategory7>(c);
            menu.addItem(100 + c, mimo::data::CommunityMarketplace::getCategory7Label(cat), true, st.category7 == cat);
        }
        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp](int res)
        {
            if (res >= 100 && res <= 107)
            {
                comp.communityState.category7 = static_cast<mimo::data::CommunityCategory7>(res - 100);
                comp.communityState.targetListScrollY = 0.0f;
                comp.repaint();
            }
        });
        return true;
    }

    if (hasActiveFilters(st) && !l.clearAllChipBtn.isEmpty() && l.clearAllChipBtn.contains(pt))
    {
        resetAllFilters(st);
        comp.repaint();
        return true;
    }

    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(
        st.marketplace.getFilteredItems(st.filter, st.searchQuery), st.category7);
    if (filtered.empty() && l.resetFiltersBtn.contains(pt))
    {
        resetAllFilters(st);
        comp.repaint();
        return true;
    }

    if (l.listArea.contains(pt) && !filtered.empty())
    {
        const float relY = pt.y - (l.listArea.getY() + 8.0f - st.listScrollY);
        if (relY >= 0.0f)
        {
            const size_t idx = static_cast<size_t>(relY / (kCardHeight + kCardGap));
            if (idx < filtered.size())
            {
                st.selectedItemId = filtered[idx].id;
                st.pendingRemoveConfirm = false;
                comp.repaint();
                return true;
            }
        }
        return true;
    }

    mimo::data::CommunityItem selectedItem;
    if (l.inspectorArea.contains(pt) && st.marketplace.getItemById(st.selectedItemId, selectedItem))
    {
        if (l.openFolderBtn.contains(pt)) { mimo::data::CommunityMarketplace::getCommunityPacksDirectory().revealToUser(); return true; }

        const bool canRemove = !selectedItem.isBuiltin && !selectedItem.isExternalScanItem && selectedItem.isInstalled;
        if (canRemove)
        {
            if (!st.pendingRemoveConfirm && l.removeBtn.contains(pt)) { st.pendingRemoveConfirm = true; comp.repaint(); return true; }
            if (st.pendingRemoveConfirm && l.cancelRemoveBtn.contains(pt)) { st.pendingRemoveConfirm = false; comp.repaint(); return true; }
            if (st.pendingRemoveConfirm && l.confirmRemoveBtn.contains(pt))
            {
                juce::String msg;
                const bool ok = st.marketplace.removeInstalledEntry(selectedItem.id, msg);
                st.pendingRemoveConfirm = false;
                if (ok) st.selectedItemId.clear();
                setFeedback(comp, msg, !ok);
                comp.repaint();
                return true;
            }
        }

        if (l.primaryCtaBtn.contains(pt))
        {
            st.pendingRemoveConfirm = false;
            if (!selectedItem.isInstalled && selectedItem.bundledRelativePath.isNotEmpty())
            {
                juce::String msg;
                const bool ok = st.marketplace.installCatalogEntry(selectedItem.id, msg);
                setFeedback(comp, msg, !ok);
            }
            else if (!selectedItem.isInstalled && selectedItem.sourceUrl.isNotEmpty())
            {
                juce::URL(selectedItem.sourceUrl).launchInDefaultBrowser();
                setFeedback(comp, "Pagina ufficiale aperta nel browser: " + selectedItem.name, false);
            }
            else
            {
                openSelectedInStudioOrLive(comp, selectedItem);
            }
            comp.repaint();
            return true;
        }
    }
    return true;
}

bool CommunityView::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.communityState;
    juce::String unusedText; bool unusedErr = false, unusedScan = false;
    const bool hasBanner = shouldShowBanner(st, unusedText, unusedErr, unusedScan);
    const bool anyFilter = hasActiveFilters(st);
    const auto l = computeLayout(comp, hasBanner, anyFilter);

    const int prevCard = st.hoveredCardIndex, prevFilter = st.hoveredFilterIndex;
    const auto prevKey = st.hoveredControlKey, prevTip = st.hoveredTip;

    st.hoveredCardIndex = -1; st.hoveredFilterIndex = -1;
    st.hoveredControlKey.clear(); st.hoveredTip.clear(); st.hoveredTipRect = {};

    juce::MouseCursor::StandardCursorType cursor = juce::MouseCursor::NormalCursor;
    auto setHit = [&](const char* key, const juce::Rectangle<float>& r, const juce::String& tip = {})
    {
        st.hoveredControlKey = key; st.hoveredTip = tip; st.hoveredTipRect = r;
        cursor = juce::MouseCursor::PointingHandCursor;
    };

    if (l.importBtn.contains(pt))      setHit("import", l.importBtn, "Importa un file locale .mimo, .sf2 o script .lua");
    else if (l.scanVstBtn.contains(pt)) setHit("scan", l.scanVstBtn, "Cerca nuovi plugin VST3 installati sul sistema");
    else if (l.refreshBtn.contains(pt)) setHit("refresh", l.refreshBtn, "Sincronizza l'indice Community e i pack locali");
    else if (hasBanner && l.bannerActionBtn.contains(pt) && st.marketplace.getSyncStatus() == mimo::data::MarketplaceSyncStatus::SyncError)
        setHit("retry", l.bannerActionBtn, "Riprova la sincronizzazione");
    else if (st.searchQuery.isNotEmpty() && l.searchClearBtn.contains(pt))
        setHit("search_clear", l.searchClearBtn, "Cancella ricerca");
    else if (l.searchBox.contains(pt)) { st.hoveredControlKey = "search"; cursor = juce::MouseCursor::IBeamCursor; }
    else if (l.cat7Btn.contains(pt))   setHit("cat7", l.cat7Btn, "Filtra per famiglia musicale MiMO");
    else if (anyFilter && !l.clearAllChipBtn.isEmpty() && l.clearAllChipBtn.contains(pt))
        setHit("clear_all", l.clearAllChipBtn, "Azzera ricerca e tutti i filtri");
    else
    {
        for (int i = 0; i < static_cast<int>(l.filterChips.size()); ++i)
        {
            if (l.filterChips[static_cast<size_t>(i)].contains(pt)) { st.hoveredFilterIndex = i; cursor = juce::MouseCursor::PointingHandCursor; break; }
        }
    }

    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(
        st.marketplace.getFilteredItems(st.filter, st.searchQuery), st.category7);

    if (st.hoveredControlKey.isEmpty() && st.hoveredFilterIndex < 0)
    {
        if (filtered.empty() && l.resetFiltersBtn.contains(pt)) setHit("empty_reset", l.resetFiltersBtn);
        else if (l.listArea.contains(pt) && !filtered.empty())
        {
            const float relY = pt.y - (l.listArea.getY() + 8.0f - st.listScrollY);
            if (relY >= 0.0f)
            {
                const size_t idx = static_cast<size_t>(relY / (kCardHeight + kCardGap));
                if (idx < filtered.size()) { st.hoveredCardIndex = static_cast<int>(idx); cursor = juce::MouseCursor::PointingHandCursor; }
            }
        }
        else if (l.inspectorArea.contains(pt) && !filtered.empty())
        {
            mimo::data::CommunityItem sel;
            if (st.marketplace.getItemById(st.selectedItemId, sel))
            {
                const bool canRemove = !sel.isBuiltin && !sel.isExternalScanItem && sel.isInstalled;
                if (l.primaryCtaBtn.contains(pt))                                    setHit("primary_cta", l.primaryCtaBtn);
                else if (l.openFolderBtn.contains(pt))                               setHit("open_folder", l.openFolderBtn, "Apri cartella CommunityPacks in Esplora Risorse");
                else if (canRemove && !st.pendingRemoveConfirm && l.removeBtn.contains(pt))        setHit("remove", l.removeBtn);
                else if (canRemove && st.pendingRemoveConfirm && l.confirmRemoveBtn.contains(pt))  setHit("confirm_remove", l.confirmRemoveBtn);
                else if (canRemove && st.pendingRemoveConfirm && l.cancelRemoveBtn.contains(pt))   setHit("cancel_remove", l.cancelRemoveBtn);
            }
        }
    }

    comp.setMouseCursor(cursor);
    if (prevCard != st.hoveredCardIndex || prevFilter != st.hoveredFilterIndex || prevKey != st.hoveredControlKey || prevTip != st.hoveredTip)
        comp.repaint();
    return cursor != juce::MouseCursor::NormalCursor;
}

bool CommunityView::handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY)
{
    auto& st = comp.communityState;
    const auto l = computeLayout(comp, false, hasActiveFilters(st));
    if (!l.listArea.contains(pt)) return l.panel.contains(pt);
    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(
        st.marketplace.getFilteredItems(st.filter, st.searchQuery), st.category7);
    const float maxScroll = juce::jmax(0.0f, static_cast<float>(filtered.size()) * (kCardHeight + kCardGap) + 12.0f - l.listArea.getHeight());
    st.targetListScrollY = juce::jlimit(0.0f, maxScroll, st.targetListScrollY - deltaY * 54.0f);
    comp.repaint();
    return true;
}

bool CommunityView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = comp.communityState;
    if (key == juce::KeyPress::escapeKey)
    {
        if (st.searchFocused) { st.searchFocused = false; comp.repaint(); return true; }
        if (st.searchQuery.isNotEmpty()) { st.searchQuery.clear(); st.targetListScrollY = 0.0f; comp.repaint(); return true; }
        return false;
    }
    if (!st.searchFocused) return false;
    if (key == juce::KeyPress::backspaceKey)
    {
        if (st.searchQuery.isNotEmpty()) { st.searchQuery = st.searchQuery.dropLastCharacters(1); st.targetListScrollY = 0.0f; comp.repaint(); }
        return true;
    }
    const juce::juce_wchar ch = key.getTextCharacter();
    if (ch >= 32 && ch != 127) { st.searchQuery += juce::String::charToString(ch); st.targetListScrollY = 0.0f; comp.repaint(); return true; }
    return false;
}

void CommunityView::openSelectedInStudioOrLive(MainComponent& comp, const mimo::data::CommunityItem& item)
{
    if (item.type == "vst3_scanned")
    {
        const auto viewWorld = CanvasGeometry::screenToWorld(
            { static_cast<float>(comp.getWidth()) * 0.44f, static_cast<float>(comp.getHeight()) * 0.45f },
            comp.canvasOffset, comp.canvasZoom);
        const float stagger = static_cast<float>((comp.nodes.size() % 5) * 32);
        const juce::Point<float> dropPos(viewWorld.x + stagger - 60.0f, viewWorld.y + stagger - 40.0f);

        CatalogItem cat;
        cat.id = item.isInstrument ? "ext-vst3-inst" : "ext-vst3-fx";
        cat.category = "PLUGIN ESTERNI (VST3)";
        cat.name = item.name; cat.engine = item.author; cat.hint = "VST3 Bridge";
        cat.colour = item.isInstrument ? MiMOLookAndFeel::familyInstrument : MiMOLookAndFeel::familyEffect;
        cat.isEffect = !item.isInstrument;
        cat.vst3PluginId = item.vst3Identifier; cat.vst3PluginPath = item.localInstalledPath;

        comp.pushUndoSnapshot();
        CanvasNode newNode = item.isInstrument
                                 ? CanvasGraphHelper::createInstrumentNodeFromCatalog(cat, dropPos, static_cast<int>(comp.nodes.size()) + 10)
                                 : CanvasGraphHelper::createFxNodeFromCatalog(cat, dropPos, static_cast<int>(comp.nodes.size()) + 10);
        newNode.vst3PluginId = item.vst3Identifier;
        newNode.vst3PluginPath = item.localInstalledPath;
        newNode.label = item.name;
        comp.nodes.push_back(std::move(newNode));
        comp.selectSingleNode(comp.nodes.back().id);
        comp.syncAudioRoutes();
        comp.activeTab = ActiveTab::Studio;
        comp.repaint();
        return;
    }

    if (item.type == "mimo_pack" && item.localInstalledPath.isNotEmpty())
    {
        loadMimoPackFile(comp, juce::File(item.localInstalledPath));
        return;
    }

    if (item.type == "lua_script")
    {
        juce::String path = item.localInstalledPath;
        if (path.isEmpty() && item.bundledRelativePath.isNotEmpty())
            path = mimo::data::CommunityMarketplace::findResourcesDirectory().getChildFile(item.bundledRelativePath).getFullPathName();

        const auto viewWorld = CanvasGeometry::screenToWorld(
            { static_cast<float>(comp.getWidth()) * 0.44f, static_cast<float>(comp.getHeight()) * 0.45f },
            comp.canvasOffset, comp.canvasZoom);
        const float stagger = static_cast<float>((comp.nodes.size() % 5) * 32);
        const juce::Point<float> dropPos(viewWorld.x + stagger - 60.0f, viewWorld.y + stagger - 40.0f);

        CatalogItem cat;
        cat.id = "ext-lua-script"; cat.category = "Scripting Lua (MIT)";
        cat.name = item.name; cat.engine = "Lua 5.4 Sandbox"; cat.hint = item.author;
        cat.colour = MiMOLookAndFeel::familyTempo; cat.isEffect = false; cat.luaScriptPath = path;

        comp.pushUndoSnapshot();
        CanvasNode newNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(cat, dropPos, static_cast<int>(comp.nodes.size()) + 10);
        newNode.luaScriptPath = path; newNode.label = item.name;
        comp.nodes.push_back(std::move(newNode));
        comp.selectSingleNode(comp.nodes.back().id);
        comp.syncAudioRoutes();
        comp.activeTab = ActiveTab::Studio;
        comp.repaint();
        return;
    }

    if (item.type == "sf2_bank") { comp.activeTab = ActiveTab::Studio; comp.repaint(); }
}

void CommunityView::loadMimoPackFile(MainComponent& comp, const juce::File& mimoFile)
{
    mimo::data::ParsedMimoPack parsed;
    juce::String err;
    if (!mimo::data::CommunityMarketplace::validateAndParseMimoJson(mimoFile.loadFileAsString(), parsed, err))
    {
        setFeedback(comp, err, true);
        return;
    }
    comp.pushUndoSnapshot();
    for (auto& n : comp.nodes)
        for (auto& p : n.directParams)
            if (p.key == "bpm")
                p.value = juce::jlimit(p.minVal, p.maxVal, static_cast<float>(parsed.studioBpm));

    for (int i = 0; i < 5; ++i)
    {
        if (i < parsed.sceneNames.size() && parsed.sceneNames[i].isNotEmpty())
            comp.sceneSlots[i].title = parsed.sceneNames[i];
        comp.sceneSlots[i].bpm = parsed.studioBpm;
        if (!comp.sceneSlots[i].isValid)
        {
            comp.sceneSlots[i].isValid = true;
            comp.sceneSlots[i].snapshot = { comp.nodes, comp.cables };
        }
    }
    comp.syncAudioRoutes();
    setFeedback(comp, "Pack '" + parsed.name + "' applicato (5 scene Live + BPM " + juce::String(parsed.studioBpm) + ")!", false);
}

} // namespace mimo
