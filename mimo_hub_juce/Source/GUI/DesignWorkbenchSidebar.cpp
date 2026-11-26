#include "DesignWorkbenchSidebar.h"
#include "DesignWorkbenchView.h"
#include "DesignWorkbenchLogic.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>
#include <array>
#include <vector>

namespace mimo
{

namespace
{
struct BrickSpec
{
    mimo::data::ControlWidgetKind kind;
    const char* label;
};

const std::array<BrickSpec, 9>& getBricks() noexcept
{
    static const std::array<BrickSpec, 9> kBricks = {{
        { mimo::data::ControlWidgetKind::Knob,       "Manopola" },
        { mimo::data::ControlWidgetKind::Slider,     "Slider" },
        { mimo::data::ControlWidgetKind::Toggle,     "Toggle" },
        { mimo::data::ControlWidgetKind::Dropdown,   "Tendina" },
        { mimo::data::ControlWidgetKind::LcdNumeric, "LCD Num" },
        { mimo::data::ControlWidgetKind::Waveform,   "Waveform" },
        { mimo::data::ControlWidgetKind::DrumPad,    "Pad" },
        { mimo::data::ControlWidgetKind::VuMeter,    "VU-Meter" },
        { mimo::data::ControlWidgetKind::GroupBox,   "Gruppo" }
    }};
    return kBricks;
}

juce::Rectangle<float> getBrickBounds(const juce::Rectangle<float>& bricksArea, int idx) noexcept
{
    const float topY = bricksArea.getY() + 24.0f;
    const float colW = (bricksArea.getWidth() - 6.0f) * 0.5f;
    return { bricksArea.getX() + static_cast<float>(idx % 2) * (colW + 6.0f),
             topY + static_cast<float>(idx / 2) * 34.0f, colW, 28.0f };
}

juce::Rectangle<float> getFamilyPickerBounds(const juce::Rectangle<float>& leftCol, int famIdx) noexcept
{
    const float px = leftCol.getX() + 10.0f;
    const float py = leftCol.getY() + 72.0f;
    const float cw = (leftCol.getWidth() - 26.0f) * 0.5f;
    return { px + static_cast<float>(famIdx % 2) * (cw + 6.0f),
             py + static_cast<float>(famIdx / 2) * 34.0f, cw, 28.0f };
}

struct SectionDef
{
    const char* title;
    juce::Colour colour;
    std::vector<CatalogItem> items;
};

std::vector<SectionDef> buildSidebarSections(const MainComponent& comp)
{
    std::vector<SectionDef> secs;
    juce::StringArray standardIds;

    auto trackIds = [&](const std::vector<CatalogItem>& cat)
    {
        for (const auto& it : cat)
            standardIds.addIfNotAlreadyThere(it.id);
    };

    const auto& hwCat = PresetCatalog::getHardwareCatalog();
    auto instCat = DesignWorkbenchView::getInstrumentCatalog(comp);
    auto fxCat = DesignWorkbenchView::getEffectCatalog(comp);
    const auto& utilCat = DesignWorkbenchView::getUtilityCatalog(comp);
    for (const auto& d : mimo::dsp::PluginHostManager::instance().getKnownPlugins())
    {
        auto alreadyHas = [&](const std::vector<CatalogItem>& list)
        {
            for (const auto& item : list)
                if (item.vst3PluginId.isNotEmpty() && item.vst3PluginId == d.identifier)
                    return true;
            return false;
        };
        if (alreadyHas(instCat) || alreadyHas(fxCat))
            continue;
        const juce::String fmt = mimo::dsp::PluginHostManager::formatToString(d.format);
        CatalogItem vst {
            "vst3-" + d.identifier,
            d.isInstrument ? "STRUMENTI" : "EFFETTI",
            d.name,
            fmt,
            d.vendor.isNotEmpty() ? d.vendor : ("Plugin " + fmt + " Locale"),
            d.isInstrument ? MiMOLookAndFeel::crayonPeach : MiMOLookAndFeel::crayonCyan,
            !d.isInstrument,
            true,
            {}
        };
        vst.vst3PluginId = d.identifier;
        vst.vst3PluginPath = d.fileOrIdentifier;
        if (d.isInstrument)
            instCat.push_back(std::move(vst));
        else
            fxCat.push_back(std::move(vst));
    }
    trackIds(hwCat);
    trackIds(instCat);
    trackIds(fxCat);
    trackIds(utilCat);

    secs.push_back({ "HARDWARE & INPUT",  MiMOLookAndFeel::familyInput,      hwCat });
    secs.push_back({ "STRUMENTI SONORI",  MiMOLookAndFeel::familyInstrument, std::move(instCat) });
    secs.push_back({ "EFFETTI & FILTRI",  MiMOLookAndFeel::familyEffect,     std::move(fxCat) });
    secs.push_back({ "BUDDY & UTILITY",   MiMOLookAndFeel::familyTempo,      utilCat });

    std::vector<CatalogItem> customItems;
    for (const auto& man : mimo::data::MimoModRegistry::instance().getAllManifests())
    {
        if (standardIds.contains(man.id))
            continue;
        CatalogItem ci;
        ci.id = man.id;
        ci.category = ThemeManager::getFamilyBadge(man.family);
        ci.name = man.name;
        ci.engine = mimo::data::MimoModParser::engineKindToString(man.engine);
        ci.hint = man.summary.isNotEmpty() ? man.summary : "Modulo custom .mimomod";
        ci.colour = MiMOLookAndFeel::familyColour(man.family);
        customItems.push_back(std::move(ci));
    }
    if (!customItems.empty())
        secs.push_back({ "MODULI CUSTOM (.mimomod)", MiMOLookAndFeel::familyVisual, std::move(customItems) });

    return secs;
}

bool isSubOpen(const DesignWorkbenchState& st, const juce::String& secTitle, const juce::String& subCat) noexcept
{
    return st.leftOpenSubFolders.contains(secTitle + "::" + subCat);
}

void toggleSub(DesignWorkbenchState& st, const juce::String& secTitle, const juce::String& subCat)
{
    const juce::String key = secTitle + "::" + subCat;
    const int idx = st.leftOpenSubFolders.indexOf(key);
    if (idx >= 0)
        st.leftOpenSubFolders.remove(idx);
    else
        st.leftOpenSubFolders.add(key);
}

float computeSectionsContentHeight(const MainComponent& comp, const DesignWorkbenchState& st)
{
    const auto secs = buildSidebarSections(comp);
    if (st.leftSearchQuery.trim().isNotEmpty())
    {
        const juce::String q = st.leftSearchQuery.trim().toLowerCase();
        int matches = 0;
        for (const auto& s : secs)
            for (const auto& it : s.items)
                if (it.name.toLowerCase().contains(q) || it.id.toLowerCase().contains(q)
                    || it.category.toLowerCase().contains(q) || it.hint.toLowerCase().contains(q))
                    matches++;
        return std::max(40.0f, static_cast<float>(matches) * 38.0f + 12.0f);
    }

    float h = 4.0f;
    for (size_t si = 0; si < secs.size(); ++si)
    {
        h += 32.0f;
        if (st.leftSecOpen[si])
        {
            std::vector<juce::String> subCats;
            for (const auto& it : secs[si].items)
            {
                const juce::String sc = it.category.isNotEmpty() ? it.category : "Altro";
                if (std::find(subCats.begin(), subCats.end(), sc) == subCats.end())
                    subCats.push_back(sc);
            }
            for (const auto& sc : subCats)
            {
                h += 26.0f;
                if (isSubOpen(st, secs[si].title, sc))
                {
                    for (const auto& it : secs[si].items)
                        if ((it.category.isNotEmpty() ? it.category : "Altro") == sc)
                            h += 36.0f;
                    h += 4.0f;
                }
            }
            h += 6.0f;
        }
    }
    return h + 16.0f;
}

void loadModuleIntoWorkbench(MainComponent& comp, DesignWorkbenchState& st, const juce::String& modId)
{
    if (st.isDirty && (!st.pendingDiscardConfirm || st.pendingLoadModId != modId))
    {
        st.pendingDiscardConfirm = true;
        st.pendingLoadModId = modId;
        comp.repaint();
        return;
    }

    st.currentManifest = DesignWorkbenchLogic::loadOrSynthesizeManifest(comp, modId);
    st.hasLoadedManifest = true;
    st.selectedWidgetIdx = -1;
    st.inspectorOnModule = true;
    st.isDirty = false;
    st.pendingDiscardConfirm = false;
    st.pendingLoadModId.clear();
    st.pendingResetConfirm = false;
    st.undoStack.clear();
    st.redoStack.clear();
    st.editingFieldId.clear();
    st.editingText.clear();
    comp.repaint();
}
} // namespace

void DesignWorkbenchSidebar::paint(juce::Graphics& g, MainComponent& comp,
                                   const juce::Rectangle<float>& leftCol,
                                   const juce::Rectangle<float>& newModBtn,
                                   const juce::Rectangle<float>& searchBox,
                                   const juce::Rectangle<float>& listArea,
                                   const juce::Rectangle<float>& bricksArea)
{
    const auto& st = DesignWorkbenchView::getState(comp);
    const auto& m = st.currentManifest;
    const juce::Colour famCol = MiMOLookAndFeel::familyColour(m.family);
    const float fillAlpha = DesignWorkbenchView::isDarkMode(comp) ? 0.42f : 0.60f;

    MiMOLookAndFeel::drawSketchBox(g, leftCol, 9101, MiMOLookAndFeel::paperBg, 0.90f, MiMOLookAndFeel::borderSubtle, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawText("MODULI", static_cast<int>(leftCol.getX() + 10), static_cast<int>(leftCol.getY() + 8), 110, 24, juce::Justification::centredLeft);

    MiMOLookAndFeel::drawSketchBox(g, newModBtn, 9102, famCol, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(st.newModPickerOpen ? "Chiudi" : "+ Nuovo", newModBtn.toNearestInt(), juce::Justification::centred);

    // Barra ricerca
    MiMOLookAndFeel::drawSketchBox(g, searchBox, 9103,
                                   st.leftSearchFocused ? MiMOLookAndFeel::focusRing : MiMOLookAndFeel::paperCard,
                                   st.leftSearchFocused ? 0.18f : 0.85f,
                                   st.leftSearchFocused ? MiMOLookAndFeel::focusRing : MiMOLookAndFeel::borderSubtle,
                                   st.leftSearchFocused ? 1.5f : 1.0f, false, MiMOLookAndFeel::paperCard);
    g.setColour(st.leftSearchQuery.isEmpty() ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::plain));
    const juce::String searchTxt = st.leftSearchQuery.isNotEmpty()
        ? (st.leftSearchQuery + (st.leftSearchFocused ? "|" : ""))
        : (st.leftSearchFocused ? "|" : "Cerca modulo in libreria...");
    g.drawText(searchTxt, static_cast<int>(searchBox.getX() + 8), static_cast<int>(searchBox.getY()),
               static_cast<int>(searchBox.getWidth() - 28), static_cast<int>(searchBox.getHeight()),
               juce::Justification::centredLeft, true);
    if (st.leftSearchQuery.isNotEmpty())
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("X", static_cast<int>(searchBox.getRight() - 20), static_cast<int>(searchBox.getY()), 16,
                   static_cast<int>(searchBox.getHeight()), juce::Justification::centred);
    }

    if (st.newModPickerOpen)
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("Scegli Famiglia Template:", static_cast<int>(leftCol.getX() + 10), static_cast<int>(searchBox.getBottom() + 4),
                   static_cast<int>(leftCol.getWidth() - 20), 16, juce::Justification::centredLeft);
        for (int fi = 0; fi < 6; ++fi)
        {
            const auto fam = static_cast<mimo::ModuleFamily>(fi);
            const auto r = getFamilyPickerBounds(leftCol, fi);
            MiMOLookAndFeel::drawSketchBox(g, r, 9110 + fi, MiMOLookAndFeel::familyColour(fam), 0.65f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(ThemeManager::getFamilyBadge(fam), r.toNearestInt(), juce::Justification::centred, true);
        }
    }
    else
    {
        const auto secs = buildSidebarSections(comp);
        g.saveState();
        g.reduceClipRegion(listArea.toNearestInt());
        float cy = listArea.getY() + 2.0f - st.leftScrollY;

        auto drawItemRow = [&](const CatalogItem& it, float yPos, bool indented)
        {
            const float rx = listArea.getX() + (indented ? 8.0f : 2.0f);
            const float rw = listArea.getWidth() - (indented ? 12.0f : 4.0f);
            const juce::Rectangle<float> row(rx, yPos, rw, 32.0f);
            if (row.getBottom() < listArea.getY() || row.getY() > listArea.getBottom())
                return;

            const bool isSelected = (it.id == m.id);
            MiMOLookAndFeel::drawSketchBox(g, row, it.id.hashCode(), it.colour, isSelected ? 0.85f : fillAlpha,
                                           isSelected ? MiMOLookAndFeel::focusRing : juce::Colours::transparentBlack,
                                           isSelected ? 1.8f : 1.1f, false, MiMOLookAndFeel::paperCard);
            g.setColour(it.colour);
            g.fillRoundedRectangle(row.getX() + 2.0f, row.getY() + 3.0f, 3.5f, row.getHeight() - 6.0f, 1.5f);

            const bool hasV4 = mimo::data::MimoModRegistry::instance().contains(it.id);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.4f, juce::Font::bold));
            g.drawText(it.name, static_cast<int>(row.getX() + 9), static_cast<int>(row.getY() + 2),
                       static_cast<int>(row.getWidth() - (hasV4 ? 36 : 14)), 14, juce::Justification::centredLeft, true);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.72f));
            g.setFont(juce::Font(8.5f, juce::Font::plain));
            g.drawText(it.hint.isNotEmpty() ? it.hint : it.category,
                       static_cast<int>(row.getX() + 9), static_cast<int>(row.getY() + 16),
                       static_cast<int>(row.getWidth() - 14), 12, juce::Justification::centredLeft, true);
            if (hasV4)
            {
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(8.2f, juce::Font::bold));
                g.drawText("V4", static_cast<int>(row.getRight() - 24), static_cast<int>(row.getY() + 2), 18, 13, juce::Justification::centredRight);
            }
        };

        if (st.leftSearchQuery.trim().isNotEmpty())
        {
            const juce::String q = st.leftSearchQuery.trim().toLowerCase();
            int shown = 0;
            for (const auto& s : secs)
            {
                for (const auto& it : s.items)
                {
                    if (it.name.toLowerCase().contains(q) || it.id.toLowerCase().contains(q)
                        || it.category.toLowerCase().contains(q) || it.hint.toLowerCase().contains(q))
                    {
                        drawItemRow(it, cy, false);
                        cy += 36.0f;
                        shown++;
                    }
                }
            }
            if (shown == 0)
            {
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(10.5f, juce::Font::plain));
                g.drawFittedText("Nessun modulo trovato.\nClicca X per azzerare il filtro.", listArea.reduced(8.0f).toNearestInt(),
                                 juce::Justification::centred, 3);
            }
        }
        else
        {
            for (size_t si = 0; si < secs.size(); ++si)
            {
                const auto& sec = secs[si];
                const bool secOpen = st.leftSecOpen[si];
                const juce::Rectangle<float> hdr(listArea.getX() + 2.0f, cy, listArea.getWidth() - 4.0f, 28.0f);
                if (hdr.getBottom() >= listArea.getY() && hdr.getY() <= listArea.getBottom())
                {
                    MiMOLookAndFeel::drawSketchBox(g, hdr, 9150 + static_cast<int>(si), sec.colour, secOpen ? 0.55f : 0.25f);
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(10.2f, juce::Font::bold));
                    g.drawText((secOpen ? "v  " : ">  ") + juce::String(sec.title),
                               static_cast<int>(hdr.getX() + 8), static_cast<int>(hdr.getY()),
                               static_cast<int>(hdr.getWidth() - 36), static_cast<int>(hdr.getHeight()),
                               juce::Justification::centredLeft, true);
                    g.drawText(juce::String(static_cast<int>(sec.items.size())),
                               static_cast<int>(hdr.getRight() - 28), static_cast<int>(hdr.getY()),
                               20, static_cast<int>(hdr.getHeight()), juce::Justification::centredRight);
                }
                cy += 32.0f;

                if (secOpen)
                {
                    std::vector<juce::String> subCats;
                    for (const auto& it : sec.items)
                    {
                        const juce::String sc = it.category.isNotEmpty() ? it.category : "Altro";
                        if (std::find(subCats.begin(), subCats.end(), sc) == subCats.end())
                            subCats.push_back(sc);
                    }
                    for (const auto& sc : subCats)
                    {
                        const bool openSub = isSubOpen(st, sec.title, sc);
                        int subCnt = 0;
                        juce::Colour dotCol = sec.colour;
                        for (const auto& it : sec.items)
                        {
                            if ((it.category.isNotEmpty() ? it.category : "Altro") == sc)
                            {
                                if (subCnt == 0 && !it.colour.isTransparent())
                                    dotCol = it.colour;
                                subCnt++;
                            }
                        }

                        const juce::Rectangle<float> subHdr(listArea.getX() + 6.0f, cy, listArea.getWidth() - 10.0f, 22.0f);
                        if (subHdr.getBottom() >= listArea.getY() && subHdr.getY() <= listArea.getBottom())
                        {
                            g.setColour(MiMOLookAndFeel::paperCard.withAlpha(openSub ? 0.96f : 0.72f));
                            g.fillRoundedRectangle(subHdr, 4.0f);
                            g.setColour(openSub ? dotCol.withAlpha(0.65f) : MiMOLookAndFeel::borderSubtle);
                            g.drawRoundedRectangle(subHdr, 4.0f, 1.0f);
                            g.setColour(dotCol);
                            g.fillEllipse(subHdr.getX() + 6.0f, subHdr.getCentreY() - 3.0f, 6.0f, 6.0f);
                            g.setColour(MiMOLookAndFeel::fountainInk);
                            g.setFont(juce::Font(9.8f, juce::Font::bold));
                            g.drawText((openSub ? "v  " : ">  ") + sc,
                                       static_cast<int>(subHdr.getX() + 16), static_cast<int>(subHdr.getY()),
                                       static_cast<int>(subHdr.getWidth() - 40), static_cast<int>(subHdr.getHeight()),
                                       juce::Justification::centredLeft, true);
                            g.setColour(MiMOLookAndFeel::inkMuted);
                            g.setFont(juce::Font(8.8f, juce::Font::bold));
                            g.drawText(juce::String(subCnt), static_cast<int>(subHdr.getRight() - 24),
                                       static_cast<int>(subHdr.getY()), 18, static_cast<int>(subHdr.getHeight()),
                                       juce::Justification::centredRight);
                        }
                        cy += 26.0f;

                        if (openSub)
                        {
                            for (const auto& it : sec.items)
                            {
                                if ((it.category.isNotEmpty() ? it.category : "Altro") != sc)
                                    continue;
                                drawItemRow(it, cy, true);
                                cy += 36.0f;
                            }
                            cy += 4.0f;
                        }
                    }
                    cy += 6.0f;
                }
            }
        }
        g.restoreState();
    }

    // Mattoncini UI in basso
    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.35f));
    g.drawLine(bricksArea.getX(), bricksArea.getY() - 4.0f, bricksArea.getRight(), bricksArea.getY() - 4.0f, 1.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.2f, juce::Font::bold));
    g.drawText("MATTONCINI UI (Click +)", static_cast<int>(bricksArea.getX() + 2), static_cast<int>(bricksArea.getY()),
               static_cast<int>(bricksArea.getWidth()), 20, juce::Justification::centredLeft);

    const auto& bricks = getBricks();
    for (int i = 0; i < static_cast<int>(bricks.size()); ++i)
    {
        const auto cell = getBrickBounds(bricksArea, i);
        MiMOLookAndFeel::drawSketchBox(g, cell, 9350 + i, famCol, 0.25f, juce::Colours::transparentBlack, 1.1f, false, MiMOLookAndFeel::paperCard);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("+ " + juce::String(bricks[static_cast<size_t>(i)].label), cell.toNearestInt(), juce::Justification::centred);
    }
}

bool DesignWorkbenchSidebar::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt,
                                             const juce::Rectangle<float>& leftCol,
                                             const juce::Rectangle<float>& newModBtn,
                                             const juce::Rectangle<float>& searchBox,
                                             const juce::Rectangle<float>& listArea,
                                             const juce::Rectangle<float>& bricksArea)
{
    auto& st = DesignWorkbenchView::getState(comp);

    if (newModBtn.contains(pt))
    {
        st.newModPickerOpen = !st.newModPickerOpen;
        st.leftSearchFocused = false;
        comp.repaint();
        return true;
    }

    if (searchBox.contains(pt))
    {
        const juce::Rectangle<float> clearR(searchBox.getRight() - 22.0f, searchBox.getY(), 22.0f, searchBox.getHeight());
        if (st.leftSearchQuery.isNotEmpty() && clearR.contains(pt))
        {
            st.leftSearchQuery.clear();
            st.leftScrollY = 0.0f;
        }
        st.leftSearchFocused = true;
        st.editingFieldId.clear();
        comp.repaint();
        return true;
    }

    if (st.leftSearchFocused)
        st.leftSearchFocused = false;

    if (st.newModPickerOpen)
    {
        for (int fi = 0; fi < 6; ++fi)
        {
            if (getFamilyPickerBounds(leftCol, fi).contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                st.currentManifest = DesignWorkbenchLogic::createTemplateManifest(static_cast<mimo::ModuleFamily>(fi));
                st.newModPickerOpen = false;
                st.selectedWidgetIdx = -1;
                st.inspectorOnModule = true;
                st.isDirty = true;
                st.pendingDiscardConfirm = false;
                st.feedbackText = "Creato nuovo template '" + st.currentManifest.name + "'.";
                st.feedbackIsError = false;
                st.feedbackExpireSec = juce::Time::getMillisecondCounterHiRes() * 0.001 + 3.5;
                comp.repaint();
                return true;
            }
        }
        if (leftCol.contains(pt))
            return true;
    }

    if (listArea.contains(pt))
    {
        const auto secs = buildSidebarSections(comp);
        float cy = listArea.getY() + 2.0f - st.leftScrollY;

        if (st.leftSearchQuery.trim().isNotEmpty())
        {
            const juce::String q = st.leftSearchQuery.trim().toLowerCase();
            for (const auto& s : secs)
            {
                for (const auto& it : s.items)
                {
                    if (it.name.toLowerCase().contains(q) || it.id.toLowerCase().contains(q)
                        || it.category.toLowerCase().contains(q) || it.hint.toLowerCase().contains(q))
                    {
                        const juce::Rectangle<float> row(listArea.getX() + 2.0f, cy, listArea.getWidth() - 4.0f, 32.0f);
                        if (row.contains(pt))
                        {
                            loadModuleIntoWorkbench(comp, st, it.id);
                            return true;
                        }
                        cy += 36.0f;
                    }
                }
            }
            return true;
        }

        for (size_t si = 0; si < secs.size(); ++si)
        {
            const auto& sec = secs[si];
            const juce::Rectangle<float> hdr(listArea.getX() + 2.0f, cy, listArea.getWidth() - 4.0f, 28.0f);
            if (hdr.contains(pt))
            {
                st.leftSecOpen[si] = !st.leftSecOpen[si];
                const float maxScroll = std::max(0.0f, computeSectionsContentHeight(comp, st) - listArea.getHeight());
                st.leftScrollY = juce::jlimit(0.0f, maxScroll, st.leftScrollY);
                comp.repaint();
                return true;
            }
            cy += 32.0f;

            if (st.leftSecOpen[si])
            {
                std::vector<juce::String> subCats;
                for (const auto& it : sec.items)
                {
                    const juce::String sc = it.category.isNotEmpty() ? it.category : "Altro";
                    if (std::find(subCats.begin(), subCats.end(), sc) == subCats.end())
                        subCats.push_back(sc);
                }
                for (const auto& sc : subCats)
                {
                    const juce::Rectangle<float> subHdr(listArea.getX() + 6.0f, cy, listArea.getWidth() - 10.0f, 22.0f);
                    if (subHdr.contains(pt))
                    {
                        toggleSub(st, sec.title, sc);
                        const float maxScroll = std::max(0.0f, computeSectionsContentHeight(comp, st) - listArea.getHeight());
                        st.leftScrollY = juce::jlimit(0.0f, maxScroll, st.leftScrollY);
                        comp.repaint();
                        return true;
                    }
                    cy += 26.0f;

                    if (isSubOpen(st, sec.title, sc))
                    {
                        for (const auto& it : sec.items)
                        {
                            if ((it.category.isNotEmpty() ? it.category : "Altro") != sc)
                                continue;
                            const juce::Rectangle<float> row(listArea.getX() + 8.0f, cy, listArea.getWidth() - 12.0f, 32.0f);
                            if (row.contains(pt))
                            {
                                loadModuleIntoWorkbench(comp, st, it.id);
                                return true;
                            }
                            cy += 36.0f;
                        }
                        cy += 4.0f;
                    }
                }
                cy += 6.0f;
            }
        }
        return true;
    }

    if (bricksArea.contains(pt))
    {
        const auto& bricks = getBricks();
        for (int i = 0; i < static_cast<int>(bricks.size()); ++i)
        {
            if (getBrickBounds(bricksArea, i).contains(pt))
            {
                DesignWorkbenchLogic::pushUndoSnapshot(st);
                st.selectedWidgetIdx = DesignWorkbenchLogic::addWidgetWithAutomation(st.currentManifest, bricks[static_cast<size_t>(i)].kind, st.gridStepPx);
                st.inspectorOnModule = false;
                st.isDirty = true;
                comp.repaint();
                return true;
            }
        }
    }

    return false;
}

bool DesignWorkbenchSidebar::handleMouseWheel(MainComponent& comp, const juce::Rectangle<float>& listArea, float deltaY)
{
    auto& st = DesignWorkbenchView::getState(comp);
    const float maxScroll = std::max(0.0f, computeSectionsContentHeight(comp, st) - listArea.getHeight());
    st.leftScrollY = juce::jlimit(0.0f, maxScroll, st.leftScrollY - deltaY * 60.0f);
    comp.repaint();
    return true;
}

bool DesignWorkbenchSidebar::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = DesignWorkbenchView::getState(comp);
    if (!st.leftSearchFocused)
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        if (st.leftSearchQuery.isNotEmpty())
            st.leftSearchQuery.clear();
        else
            st.leftSearchFocused = false;
        st.leftScrollY = 0.0f;
        comp.repaint();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        st.leftSearchFocused = false;
        comp.repaint();
        return true;
    }
    if (key == juce::KeyPress::backspaceKey)
    {
        if (st.leftSearchQuery.isNotEmpty())
            st.leftSearchQuery = st.leftSearchQuery.dropLastCharacters(1);
        st.leftScrollY = 0.0f;
        comp.repaint();
        return true;
    }
    const juce::juce_wchar ch = key.getTextCharacter();
    if (ch >= 32 && !key.getModifiers().isCommandDown())
    {
        st.leftSearchQuery += juce::String::charToString(ch);
        st.leftScrollY = 0.0f;
        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
