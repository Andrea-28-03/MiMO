#include "CommunityView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "PresetCatalog.h"

namespace mimo
{

namespace
{

struct CommunityLayout
{
    juce::Rectangle<float> panel;
    juce::Rectangle<float> statusBadge;
    juce::Rectangle<float> importBtn;
    juce::Rectangle<float> scanVstBtn;
    juce::Rectangle<float> refreshBtn;

    juce::Rectangle<float> searchBox;
    juce::Rectangle<float> searchClearBtn;
    std::vector<juce::Rectangle<float>> filterChips;
    juce::Rectangle<float> cat7Btn;
    juce::Rectangle<float> resetFiltersBtn;

    juce::Rectangle<float> bannerRect;
    juce::Rectangle<float> bannerActionBtn;

    juce::Rectangle<float> listArea;
    juce::Rectangle<float> inspectorArea;

    juce::Rectangle<float> primaryCtaBtn;
    juce::Rectangle<float> openFolderBtn;
    juce::Rectangle<float> removeBtn;
    juce::Rectangle<float> confirmRemoveBtn;
    juce::Rectangle<float> cancelRemoveBtn;
};

constexpr float kCardHeight = 68.0f;
constexpr float kCardGap = 8.0f;

CommunityLayout computeLayout(MainComponent& comp, bool hasBanner)
{
    CommunityLayout l;
    l.panel = CommunityView::getPanelBounds(comp);

    const float pad = 16.0f;
    const float innerW = l.panel.getWidth() - pad * 2.0f;
    const float x0 = l.panel.getX() + pad;
    const float y0 = l.panel.getY() + 14.0f;

    // Header actions on top-right
    const float rightX = l.panel.getRight() - pad;
    l.refreshBtn = { rightX - 118.0f, y0, 118.0f, 28.0f };
    l.scanVstBtn = { l.refreshBtn.getX() - 122.0f, y0, 114.0f, 28.0f };
    l.importBtn = { l.scanVstBtn.getX() - 168.0f, y0, 160.0f, 28.0f };
    l.statusBadge = { x0 + 278.0f, y0 + 3.0f, juce::jmax(110.0f, l.importBtn.getX() - x0 - 290.0f), 22.0f };

    // Search + filter bar
    const float row2Y = y0 + 38.0f;
    const float searchW = juce::jmin(250.0f, innerW * 0.30f);
    l.searchBox = { x0, row2Y, searchW, 28.0f };
    l.searchClearBtn = { l.searchBox.getRight() - 24.0f, row2Y + 4.0f, 20.0f, 20.0f };

    const float chipXStart = l.searchBox.getRight() + 10.0f;
    const float chipWidths[6] = { 54.0f, 76.0f, 58.0f, 54.0f, 56.0f, 76.0f };
    float cx = chipXStart;
    for (int i = 0; i < 6; ++i)
    {
        if (cx + chipWidths[i] > l.panel.getRight() - 86.0f)
        {
            l.filterChips.push_back({});
            continue;
        }
        l.filterChips.push_back({ cx, row2Y + 2.0f, chipWidths[i], 24.0f });
        cx += chipWidths[i] + 6.0f;
    }
    l.cat7Btn = { cx + 4.0f, row2Y + 2.0f, juce::jmin(132.0f, juce::jmax(88.0f, l.panel.getRight() - 96.0f - cx - 8.0f)), 24.0f };

    const float bodyTop = row2Y + 38.0f + (hasBanner ? 34.0f : 0.0f);
    if (hasBanner)
    {
        l.bannerRect = { x0, row2Y + 34.0f, innerW, 28.0f };
        l.bannerActionBtn = { l.bannerRect.getRight() - 92.0f, l.bannerRect.getY() + 3.0f, 84.0f, 22.0f };
    }

    const float bodyH = juce::jmax(180.0f, l.panel.getBottom() - 14.0f - bodyTop);
    const float listW = std::floor(innerW * 0.54f);
    l.listArea = { x0, bodyTop, listW, bodyH };
    l.inspectorArea = { l.listArea.getRight() + 14.0f, bodyTop, innerW - listW - 14.0f, bodyH };

    l.resetFiltersBtn = { l.listArea.getCentreX() - 78.0f, l.listArea.getCentreY() + 18.0f, 156.0f, 30.0f };

    // Inspector CTA footer buttons
    const float insPad = 14.0f;
    const float insInnerW = l.inspectorArea.getWidth() - insPad * 2.0f;
    const float insX = l.inspectorArea.getX() + insPad;
    const float secY = l.inspectorArea.getBottom() - 40.0f;
    const float primY = secY - 40.0f;

    l.primaryCtaBtn = { insX, primY, insInnerW, 32.0f };
    l.openFolderBtn = { insX, secY, juce::jmin(148.0f, insInnerW * 0.54f), 26.0f };
    l.removeBtn = { l.inspectorArea.getRight() - insPad - 92.0f, secY, 92.0f, 26.0f };
    l.confirmRemoveBtn = { l.inspectorArea.getRight() - insPad - 156.0f, secY, 82.0f, 26.0f };
    l.cancelRemoveBtn = { l.confirmRemoveBtn.getRight() + 6.0f, secY, 68.0f, 26.0f };

    return l;
}

juce::Colour colourForItemType(const juce::String& type)
{
    if (type == "vst3_scanned")   return MiMOLookAndFeel::crayonLilac;
    if (type == "mimo_pack")      return MiMOLookAndFeel::crayonMint;
    if (type == "lua_script")     return MiMOLookAndFeel::crayonOchre;
    if (type == "sf2_bank")       return MiMOLookAndFeel::crayonSage;
    return MiMOLookAndFeel::crayonCyan;
}

juce::String shortBadgeForType(const juce::String& type)
{
    if (type == "vst3_scanned")   return "VST3";
    if (type == "vst3_directory") return "WEB";
    if (type == "mimo_pack")      return "MIMO";
    if (type == "lua_script")     return "LUA";
    if (type == "sf2_bank")       return "SF2";
    return "PACK";
}

bool shouldShowBanner(const CommunityViewState& st, juce::String& outText, bool& outIsError, bool& outIsScanning)
{
    auto& host = mimo::dsp::PluginHostManager::instance();
    if (host.isScanning())
    {
        outIsScanning = true;
        outIsError = false;
        const int pct = juce::jlimit(0, 100, static_cast<int>(std::round(host.getScanProgress() * 100.0f)));
        outText = "Scansione VST3 (" + juce::String(pct) + "%): " + host.getScanStatusText();
        return true;
    }

    if (st.marketplace.getSyncStatus() == mimo::data::MarketplaceSyncStatus::SyncError)
    {
        outIsScanning = false;
        outIsError = true;
        outText = st.marketplace.getSyncStatusText();
        return true;
    }

    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (st.feedbackBannerText.isNotEmpty() && now < st.feedbackExpireTimeSec)
    {
        outIsScanning = false;
        outIsError = st.feedbackIsError;
        outText = st.feedbackBannerText;
        return true;
    }

    return false;
}

} // namespace

juce::Rectangle<float> CommunityView::getPanelBounds(const MainComponent& comp) noexcept
{
    const float left = 18.0f;
    const float top = 66.0f;
    const float rightPad = comp.sidebarOpen ? 316.0f : 18.0f;
    const float bottomPad = 94.0f;
    const float w = juce::jmax(560.0f, static_cast<float>(comp.getWidth()) - left - rightPad);
    const float h = juce::jmax(340.0f, static_cast<float>(comp.getHeight()) - top - bottomPad);
    return { left, top, w, h };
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
    juce::String bannerText;
    bool bannerIsError = false;
    bool bannerIsScanning = false;
    const bool hasBanner = shouldShowBanner(st, bannerText, bannerIsError, bannerIsScanning);

    const auto l = computeLayout(comp, hasBanner);
    const auto baseFiltered = st.marketplace.getFilteredItems(st.filter, st.searchQuery);
    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(baseFiltered, st.category7);

    // Ensure valid selection when list is non-empty
    bool selectedPresent = false;
    mimo::data::CommunityItem selectedItem;
    for (const auto& it : filtered)
    {
        if (it.id == st.selectedItemId)
        {
            selectedItem = it;
            selectedPresent = true;
            break;
        }
    }
    if (!selectedPresent && !filtered.empty())
    {
        selectedItem = filtered.front();
        st.selectedItemId = selectedItem.id;
        st.pendingRemoveConfirm = false;
        selectedPresent = true;
    }

    // Outer pastel card container
    MiMOLookAndFeel::drawSketchBox(g, l.panel, 8201, MiMOLookAndFeel::paperCard, 0.94f,
                                   juce::Colours::transparentBlack, 1.9f);

    // Header title + sync badge
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 15.5f, juce::Font::bold));
    g.drawText("MARKETPLACE & LIBRERIA COMMUNITY",
               static_cast<int>(l.panel.getX() + 18.0f), static_cast<int>(l.panel.getY() + 14.0f),
               270, 28, juce::Justification::centredLeft, true);

    if (l.statusBadge.getWidth() > 90.0f)
    {
        const auto syncState = st.marketplace.getSyncStatus();
        juce::Colour badgeCol = MiMOLookAndFeel::crayonMint;
        if (syncState == mimo::data::MarketplaceSyncStatus::Refreshing) badgeCol = MiMOLookAndFeel::crayonOchre;
        else if (syncState == mimo::data::MarketplaceSyncStatus::OfflineFallback) badgeCol = MiMOLookAndFeel::crayonPeach;
        else if (syncState == mimo::data::MarketplaceSyncStatus::SyncError) badgeCol = MiMOLookAndFeel::crayonCherry;

        MiMOLookAndFeel::drawSketchBox(g, l.statusBadge, 8202, badgeCol, 0.38f, juce::Colours::transparentBlack, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
        g.drawText(st.marketplace.getSyncStatusText(), l.statusBadge.reduced(6, 0).toNearestInt(),
                   juce::Justification::centred, true);
    }

    // Header CTA buttons
    const bool isScanning = mimo::dsp::PluginHostManager::instance().isScanning();
    auto drawHeaderBtn = [&](const juce::Rectangle<float>& r, int seed, const juce::Colour col, const juce::String& txt)
    {
        MiMOLookAndFeel::drawSketchBox(g, r, seed, col, 0.45f, juce::Colours::transparentBlack, 1.4f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred, true);
    };
    drawHeaderBtn(l.importBtn, 8203, MiMOLookAndFeel::crayonMint, "+ Importa .mimo/.sf2/.lua");
    drawHeaderBtn(l.scanVstBtn, 8204, isScanning ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonLilac,
                  isScanning ? "Stop Scansione" : "Scansiona VST3");
    drawHeaderBtn(l.refreshBtn, 8205, MiMOLookAndFeel::crayonCyan,
                  st.marketplace.isRefreshing() ? "Aggiornamento..." : "Aggiorna Indice");

    // Search input box
    MiMOLookAndFeel::drawSketchBox(g, l.searchBox, 8206,
                                   st.searchFocused ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                   st.searchFocused ? 0.25f : 0.85f,
                                   st.searchFocused ? MiMOLookAndFeel::crayonCyan : juce::Colours::transparentBlack,
                                   st.searchFocused ? 1.8f : 1.3f);
    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::plain));
    if (st.searchQuery.isNotEmpty())
    {
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText(st.searchQuery + (st.searchFocused ? "|" : ""),
                   l.searchBox.withTrimmedRight(24).reduced(8, 0).toNearestInt(),
                   juce::Justification::centredLeft, true);
        MiMOLookAndFeel::drawSketchBox(g, l.searchClearBtn, 8207, MiMOLookAndFeel::crayonPeach, 0.50f,
                                       juce::Colours::transparentBlack, 1.0f);
        g.drawText("X", l.searchClearBtn.toNearestInt(), juce::Justification::centred);
    }
    else
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.drawText(st.searchFocused ? "Scrivi per filtrare...|" : "Cerca plugin, pack, script...",
                   l.searchBox.reduced(8, 0).toNearestInt(),
                   juce::Justification::centredLeft, true);
    }

    // Filter chips
    const char* chipLabels[6] = { "Tutti", "Installati", ".mimo", ".lua", "VST3", "SoundFont" };
    for (int i = 0; i < static_cast<int>(l.filterChips.size()); ++i)
    {
        const auto& r = l.filterChips[static_cast<size_t>(i)];
        if (r.isEmpty()) continue;
        const bool active = (static_cast<int>(st.filter) == i);
        MiMOLookAndFeel::drawSketchBox(g, r, 8210 + i,
                                       active ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       active ? 0.65f : 0.45f,
                                       juce::Colours::transparentBlack, active ? 1.6f : 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.5f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(chipLabels[i], r.toNearestInt(), juce::Justification::centred);
    }

    // Result count
    if (l.cat7Btn.getWidth() >= 70.0f)
    {
        const bool catActive = (st.category7 != mimo::data::CommunityCategory7::All);
        MiMOLookAndFeel::drawSketchBox(g, l.cat7Btn, 8218,
                                       catActive ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                                       catActive ? 0.65f : 0.45f,
                                       juce::Colours::transparentBlack, catActive ? 1.6f : 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.5f, catActive ? juce::Font::bold : juce::Font::plain));
        g.drawText("Cat: " + mimo::data::CommunityMarketplace::getCategory7Label(st.category7),
                   l.cat7Btn.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
    }

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
    g.drawText(juce::String(static_cast<int>(filtered.size())) + " elementi",
               static_cast<int>(l.panel.getRight() - 96.0f), static_cast<int>(l.searchBox.getY()),
               80, 28, juce::Justification::centredRight);

    // Optional feedback / scan progress banner
    if (hasBanner)
    {
        const auto bCol = bannerIsError ? MiMOLookAndFeel::crayonCherry
                                        : (bannerIsScanning ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::crayonMint);
        MiMOLookAndFeel::drawSketchBox(g, l.bannerRect, 8220, bCol, 0.35f, juce::Colours::transparentBlack, 1.3f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
        g.drawText(bannerText, l.bannerRect.withTrimmedRight(98).reduced(10, 0).toNearestInt(),
                   juce::Justification::centredLeft, true);

        if (bannerIsError)
        {
            drawHeaderBtn(l.bannerActionBtn, 8221, MiMOLookAndFeel::crayonOchre, "Riprova");
        }
        else if (bannerIsScanning)
        {
            const float prog = juce::jlimit(0.0f, 1.0f, mimo::dsp::PluginHostManager::instance().getScanProgress());
            auto bar = l.bannerActionBtn.reduced(2.0f, 5.0f);
            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(bar, 4.0f);
            g.setColour(MiMOLookAndFeel::crayonLilac);
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * prog), 4.0f);
        }
    }

    // Master List Container
    MiMOLookAndFeel::drawSketchBox(g, l.listArea, 8225, MiMOLookAndFeel::paperBg, 0.72f,
                                   juce::Colours::transparentBlack, 1.4f);

    if (filtered.empty())
    {
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 13.0f, juce::Font::bold));
        g.drawText("Nessuna risorsa trovata per i filtri correnti",
                   l.listArea.reduced(18).withHeight(34).withY(l.listArea.getCentreY() - 26.0f).toNearestInt(),
                   juce::Justification::centred, true);

        drawHeaderBtn(l.resetFiltersBtn, 8226, MiMOLookAndFeel::crayonCyan, "Azzera Filtri");
    }
    else
    {
        const float totalContentH = static_cast<float>(filtered.size()) * (kCardHeight + kCardGap) + 12.0f;
        const float maxScroll = juce::jmax(0.0f, totalContentH - l.listArea.getHeight());
        st.listScrollY = juce::jlimit(0.0f, maxScroll, st.listScrollY);

        juce::Graphics::ScopedSaveState clipGuard(g);
        g.reduceClipRegion(l.listArea.reduced(4.0f).toNearestInt());

        float cy = l.listArea.getY() + 8.0f - st.listScrollY;
        for (size_t i = 0; i < filtered.size(); ++i)
        {
            const auto& item = filtered[i];
            juce::Rectangle<float> card(l.listArea.getX() + 8.0f, cy, l.listArea.getWidth() - 16.0f, kCardHeight);
            cy += kCardHeight + kCardGap;

            if (card.getBottom() < l.listArea.getY() || card.getY() > l.listArea.getBottom())
                continue;

            const bool isSel = (item.id == st.selectedItemId);
            const auto typeCol = colourForItemType(item.type);

            MiMOLookAndFeel::drawSketchBox(g, card, 8300 + static_cast<int>(i),
                                           isSel ? typeCol : MiMOLookAndFeel::paperCard,
                                           isSel ? 0.34f : 0.86f,
                                           isSel ? typeCol : juce::Colours::transparentBlack,
                                           isSel ? 2.0f : 1.2f);

            // Type pill
            juce::Rectangle<float> badge(card.getX() + 10.0f, card.getY() + 10.0f, 44.0f, 20.0f);
            MiMOLookAndFeel::drawSketchBox(g, badge, 8400 + static_cast<int>(i), typeCol, 0.72f,
                                           juce::Colours::transparentBlack, 1.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 9.5f, juce::Font::bold));
            g.drawText(shortBadgeForType(item.type), badge.toNearestInt(), juce::Justification::centred);

            // Status pill top-right
            const juce::String statusTxt = item.type == "vst3_scanned" ? "VST3 Pronto"
                                         : (item.isBuiltin ? "Incluso"
                                         : (item.isInstalled ? "Installato" : "Disponibile"));
            const auto statusCol = item.isInstalled ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::crayonPeach;
            juce::Rectangle<float> stPill(card.getRight() - 86.0f, card.getY() + 10.0f, 76.0f, 19.0f);
            MiMOLookAndFeel::drawSketchBox(g, stPill, 8500 + static_cast<int>(i), statusCol, 0.45f,
                                           juce::Colours::transparentBlack, 1.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 9.5f, juce::Font::bold));
            g.drawText(statusTxt, stPill.toNearestInt(), juce::Justification::centred);

            // Name & Author
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font("Segoe UI", 13.0f, juce::Font::bold));
            g.drawText(item.name,
                       static_cast<int>(badge.getRight() + 8.0f), static_cast<int>(card.getY() + 8.0f),
                       static_cast<int>(stPill.getX() - badge.getRight() - 14.0f), 20,
                       juce::Justification::centredLeft, true);

            // Summary
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::plain));
            g.drawText(item.author + " • " + item.summary,
                       static_cast<int>(card.getX() + 10.0f), static_cast<int>(card.getY() + 36.0f),
                       static_cast<int>(card.getWidth() - 20.0f), 24,
                       juce::Justification::centredLeft, true);
        }
    }

    // Right Detail Inspector
    MiMOLookAndFeel::drawSketchBox(g, l.inspectorArea, 8230, MiMOLookAndFeel::paperBg, 0.80f,
                                   juce::Colours::transparentBlack, 1.5f);

    if (!selectedPresent)
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 12.5f, juce::Font::plain));
        g.drawFittedText("Seleziona una voce a sinistra per visualizzare licenza, requisiti e opzioni di installazione.",
                         l.inspectorArea.reduced(22).toNearestInt(), juce::Justification::centred, 3);
        return;
    }

    const float ix = l.inspectorArea.getX() + 16.0f;
    const float iw = l.inspectorArea.getWidth() - 32.0f;
    float iy = l.inspectorArea.getY() + 16.0f;

    const auto typeCol = colourForItemType(selectedItem.type);
    juce::Rectangle<float> catPill(ix, iy, juce::jmin(165.0f, iw * 0.55f), 22.0f);
    MiMOLookAndFeel::drawSketchBox(g, catPill, 8231, typeCol, 0.58f, juce::Colours::transparentBlack, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 10.0f, juce::Font::bold));
    g.drawText(selectedItem.category, catPill.reduced(6, 0).toNearestInt(), juce::Justification::centred, true);

    juce::Rectangle<float> licPill(catPill.getRight() + 8.0f, iy, l.inspectorArea.getRight() - 16.0f - (catPill.getRight() + 8.0f), 22.0f);
    if (licPill.getWidth() > 54.0f)
    {
        MiMOLookAndFeel::drawSketchBox(g, licPill, 8232, MiMOLookAndFeel::crayonOchre, 0.32f, juce::Colours::transparentBlack, 1.0f);
        g.drawText("Licenza: " + selectedItem.license, licPill.reduced(5, 0).toNearestInt(), juce::Justification::centred, true);
    }

    iy += 30.0f;
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 17.0f, juce::Font::bold));
    g.drawText(selectedItem.name, static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), 24,
               juce::Justification::centredLeft, true);

    iy += 24.0f;
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::plain));
    g.drawText("di " + selectedItem.author + "  •  v" + selectedItem.version,
               static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), 18,
               juce::Justification::centredLeft, true);

    iy += 26.0f;
    const float descMaxH = juce::jmax(48.0f, l.primaryCtaBtn.getY() - iy - 76.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 12.2f, juce::Font::plain));
    g.drawFittedText(selectedItem.description.isNotEmpty() ? selectedItem.description : selectedItem.summary,
                     static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(iw), static_cast<int>(descMaxH),
                     juce::Justification::topLeft, 5);

    const float reqY = l.primaryCtaBtn.getY() - 68.0f;
    if (reqY > iy + 24.0f)
    {
        juce::Rectangle<float> reqBox(ix, reqY, iw, 56.0f);
        MiMOLookAndFeel::drawSketchBox(g, reqBox, 8233, MiMOLookAndFeel::paperCard, 0.72f,
                                       juce::Colours::transparentBlack, 1.1f, true);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::plain));
        const juce::String pathLine = selectedItem.localInstalledPath.isNotEmpty()
                                          ? ("File: " + juce::File(selectedItem.localInstalledPath).getFileName()
                                             + " (" + selectedItem.localInstalledPath + ")")
                                          : (selectedItem.sourceUrl.isNotEmpty() ? ("URL: " + selectedItem.sourceUrl) : "Incluso nel catalogo");
        g.drawText("Requisiti: " + selectedItem.requirements,
                   reqBox.reduced(8, 5).withHeight(18).toNearestInt(), juce::Justification::centredLeft, true);
        g.drawText(pathLine,
                   reqBox.reduced(8, 5).withTrimmedTop(22).toNearestInt(), juce::Justification::centredLeft, true);
    }

    // 1 Primary CTA button
    juce::String primaryText = "Apri Sito Ufficiale";
    juce::Colour primaryCol = MiMOLookAndFeel::crayonCyan;
    if (selectedItem.type == "vst3_scanned")
    {
        primaryText = "Apri nello Studio (Bridge VST3)";
        primaryCol = MiMOLookAndFeel::crayonLilac;
    }
    else if (selectedItem.type == "mimo_pack" && selectedItem.isInstalled)
    {
        primaryText = "Carica Pack (.mimo) in Live & Studio";
        primaryCol = MiMOLookAndFeel::crayonMint;
    }
    else if (selectedItem.type == "lua_script" && selectedItem.isInstalled)
    {
        primaryText = "Apri Script Lua nello Studio";
        primaryCol = MiMOLookAndFeel::crayonOchre;
    }
    else if (selectedItem.type == "sf2_bank" && selectedItem.isInstalled)
    {
        primaryText = "Vai allo Studio (SoundBank Pronto)";
        primaryCol = MiMOLookAndFeel::crayonSage;
    }
    else if (selectedItem.bundledRelativePath.isNotEmpty() && !selectedItem.isInstalled)
    {
        primaryText = "Installa in CommunityPacks";
        primaryCol = MiMOLookAndFeel::crayonMint;
    }
    drawHeaderBtn(l.primaryCtaBtn, 8234, primaryCol, primaryText);

    // Secondary buttons
    drawHeaderBtn(l.openFolderBtn, 8235, MiMOLookAndFeel::paperCard, "Apri Cartella Packs");

    const bool canRemove = !selectedItem.isBuiltin && !selectedItem.isExternalScanItem && selectedItem.isInstalled;
    if (canRemove)
    {
        if (!st.pendingRemoveConfirm)
        {
            drawHeaderBtn(l.removeBtn, 8236, MiMOLookAndFeel::crayonCherry, "Rimuovi");
        }
        else
        {
            drawHeaderBtn(l.confirmRemoveBtn, 8237, MiMOLookAndFeel::crayonCherry, "Conferma");
            drawHeaderBtn(l.cancelRemoveBtn, 8238, MiMOLookAndFeel::paperCard, "Annulla");
        }
    }
}

bool CommunityView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& /*e*/)
{
    auto& st = comp.communityState;
    juce::String unusedText;
    bool unusedErr = false, unusedScan = false;
    const bool hasBanner = shouldShowBanner(st, unusedText, unusedErr, unusedScan);
    const auto l = computeLayout(comp, hasBanner);

    if (!l.panel.contains(pt))
    {
        st.searchFocused = false;
        st.pendingRemoveConfirm = false;
        return false;
    }

    // Header CTA clicks
    if (l.importBtn.contains(pt))
    {
        st.searchFocused = false;
        st.activeChooser = std::make_unique<juce::FileChooser>(
            "Importa pacchetto .mimo, SoundFont .sf2 o script .lua",
            mimo::data::CommunityMarketplace::getCommunityPacksDirectory(),
            "*.mimo;*.sf2;*.lua");
        st.activeChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [&comp](const juce::FileChooser& chooser)
            {
                const auto file = chooser.getResult();
                comp.communityState.activeChooser.reset();
                if (!file.existsAsFile()) return;
                juce::String newId, msg;
                const bool ok = comp.communityState.marketplace.importLocalFile(file, newId, msg);
                if (ok && newId.isNotEmpty())
                    comp.communityState.selectedItemId = newId;
                CommunityView::setFeedback(comp, msg, !ok);
                PresetCatalog::initCatalogs(comp.instrumentCatalog, comp.effectCatalog, comp.utilityCatalog);
                comp.repaint();
            });
        return true;
    }

    if (l.scanVstBtn.contains(pt))
    {
        st.searchFocused = false;
        auto& host = mimo::dsp::PluginHostManager::instance();
        if (host.isScanning())
            host.cancelScan();
        else
            host.startBackgroundScan(false);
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

    if (hasBanner && l.bannerActionBtn.contains(pt)
        && st.marketplace.getSyncStatus() == mimo::data::MarketplaceSyncStatus::SyncError)
    {
        st.marketplace.clearSyncError();
        st.marketplace.refreshIndexAsync();
        comp.repaint();
        return true;
    }

    // Search box click & clear
    if (st.searchQuery.isNotEmpty() && l.searchClearBtn.contains(pt))
    {
        st.searchQuery.clear();
        st.listScrollY = 0.0f;
        st.searchFocused = true;
        comp.repaint();
        return true;
    }
    if (l.searchBox.contains(pt))
    {
        st.searchFocused = true;
        comp.repaint();
        return true;
    }
    st.searchFocused = false;

    // Filter chips
    for (int i = 0; i < static_cast<int>(l.filterChips.size()); ++i)
    {
        if (l.filterChips[static_cast<size_t>(i)].contains(pt))
        {
            st.filter = static_cast<mimo::data::CommunityFilterKind>(i);
            st.listScrollY = 0.0f;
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
                comp.communityState.listScrollY = 0.0f;
                comp.repaint();
            }
        });
        return true;
    }

    const auto baseFiltered = st.marketplace.getFilteredItems(st.filter, st.searchQuery);
    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(baseFiltered, st.category7);
    if (filtered.empty() && l.resetFiltersBtn.contains(pt))
    {
        st.filter = mimo::data::CommunityFilterKind::All;
        st.searchQuery.clear();
        st.listScrollY = 0.0f;
        comp.repaint();
        return true;
    }

    // Left list card selection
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

    // Inspector actions
    mimo::data::CommunityItem selectedItem;
    if (l.inspectorArea.contains(pt) && st.marketplace.getItemById(st.selectedItemId, selectedItem))
    {
        if (l.openFolderBtn.contains(pt))
        {
            mimo::data::CommunityMarketplace::getCommunityPacksDirectory().revealToUser();
            return true;
        }

        const bool canRemove = !selectedItem.isBuiltin && !selectedItem.isExternalScanItem && selectedItem.isInstalled;
        if (canRemove)
        {
            if (!st.pendingRemoveConfirm && l.removeBtn.contains(pt))
            {
                st.pendingRemoveConfirm = true;
                comp.repaint();
                return true;
            }
            if (st.pendingRemoveConfirm && l.cancelRemoveBtn.contains(pt))
            {
                st.pendingRemoveConfirm = false;
                comp.repaint();
                return true;
            }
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

bool CommunityView::handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY)
{
    auto& st = comp.communityState;
    const auto l = computeLayout(comp, false);
    if (!l.listArea.contains(pt))
        return l.panel.contains(pt);

    const auto baseFiltered = st.marketplace.getFilteredItems(st.filter, st.searchQuery);
    const auto filtered = mimo::data::CommunityMarketplace::filterByCategory7(baseFiltered, st.category7);
    const float totalH = static_cast<float>(filtered.size()) * (kCardHeight + kCardGap) + 12.0f;
    const float maxScroll = juce::jmax(0.0f, totalH - l.listArea.getHeight());
    st.listScrollY = juce::jlimit(0.0f, maxScroll, st.listScrollY - deltaY * 42.0f);
    comp.repaint();
    return true;
}

bool CommunityView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = comp.communityState;
    if (key == juce::KeyPress::escapeKey)
    {
        if (st.searchFocused)
        {
            st.searchFocused = false;
            comp.repaint();
            return true;
        }
        if (st.searchQuery.isNotEmpty())
        {
            st.searchQuery.clear();
            st.listScrollY = 0.0f;
            comp.repaint();
            return true;
        }
        return false;
    }

    if (!st.searchFocused)
        return false;

    if (key == juce::KeyPress::backspaceKey)
    {
        if (st.searchQuery.isNotEmpty())
        {
            st.searchQuery = st.searchQuery.dropLastCharacters(1);
            st.listScrollY = 0.0f;
            comp.repaint();
        }
        return true;
    }

    const juce::juce_wchar ch = key.getTextCharacter();
    if (ch >= 32 && ch != 127)
    {
        st.searchQuery += juce::String::charToString(ch);
        st.listScrollY = 0.0f;
        comp.repaint();
        return true;
    }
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
        cat.name = item.name;
        cat.engine = item.author;
        cat.hint = "VST3 Bridge";
        cat.colour = item.isInstrument ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::crayonCyan;
        cat.isEffect = !item.isInstrument;
        cat.vst3PluginId = item.vst3Identifier;
        cat.vst3PluginPath = item.localInstalledPath;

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
        cat.id = "ext-lua-script";
        cat.category = "Scripting Lua (MIT)";
        cat.name = item.name;
        cat.engine = "Lua 5.4 Sandbox";
        cat.hint = item.author;
        cat.colour = MiMOLookAndFeel::crayonOchre;
        cat.isEffect = false;
        cat.luaScriptPath = path;

        comp.pushUndoSnapshot();
        CanvasNode newNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(cat, dropPos, static_cast<int>(comp.nodes.size()) + 10);
        newNode.luaScriptPath = path;
        newNode.label = item.name;
        comp.nodes.push_back(std::move(newNode));
        comp.selectSingleNode(comp.nodes.back().id);
        comp.syncAudioRoutes();
        comp.activeTab = ActiveTab::Studio;
        comp.repaint();
        return;
    }

    if (item.type == "sf2_bank")
    {
        comp.activeTab = ActiveTab::Studio;
        comp.repaint();
    }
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

    // Applica il BPM del pack ai nodi Clock/Sequencer esistenti se presenti
    for (auto& n : comp.nodes)
    {
        for (auto& p : n.directParams)
        {
            if (p.key == "bpm")
                p.value = juce::jlimit(p.minVal, p.maxVal, static_cast<float>(parsed.studioBpm));
        }
    }

    // Popola gli slot Scene Live (1..5) con titoli e snapshot correnti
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
