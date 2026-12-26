#include "BottomDock.h"
#include "MainComponent.h"
#include "TransportBarComponent.h"
#include "MiMOLookAndFeel.h"
#include "StudioUiPrimitives.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct DockShellLayout
{
    juce::Rectangle<float> dockRect;
    juce::Rectangle<float> navRailRect;
    juce::Rectangle<float> transportZone;
    juce::Rectangle<float> tabRects[5];
    float dividerX = 0.0f;
    int tabCount = 4;
    bool wideTabs = false;

    static DockShellLayout build(int compWidth, int compHeight, ActiveTab activeTab,
                                 bool sidebarOpen, bool creatorModeEnabled) noexcept
    {
        DockShellLayout l;
        l.tabCount = creatorModeEnabled ? 5 : 4;

        const float rightReserved = (activeTab == ActiveTab::Studio && sidebarOpen) ? 316.0f : 16.0f;
        const float leftMargin = 16.0f;
        const float availW = std::max(640.0f, static_cast<float>(compWidth) - leftMargin - rightReserved);

        l.wideTabs = (availW >= 1100.0f);
        const float dockW = std::min(availW, l.wideTabs ? 1180.0f : 980.0f);
        const float dockH = 52.0f;
        const float dockX = leftMargin + std::max(0.0f, (availW - dockW) * 0.5f);
        const float dockY = static_cast<float>(compHeight) - 62.0f;

        l.dockRect = { dockX, dockY, dockW, dockH };

        // Zona 1: Segmented Rail Navigazione Workspace
        const float railPad = 3.0f;
        const float tabGap = 3.0f;
        const float tabH = 34.0f;
        const float railH = tabH + railPad * 2.0f;
        const float railY = dockY + (dockH - railH) * 0.5f;
        const float railX = dockX + 8.0f;

        float tx = railX + railPad;
        const float wideTabW = (l.tabCount >= 5) ? 68.0f : 76.0f;
        const float compactActiveW = 86.0f;
        const float compactIconW = 36.0f;

        for (int i = 0; i < l.tabCount; ++i)
        {
            const bool isAct = (static_cast<int>(activeTab) == i);
            const float tw = l.wideTabs ? wideTabW : (isAct ? compactActiveW : compactIconW);
            l.tabRects[i] = { tx, railY + railPad, tw, tabH };
            tx += tw + tabGap;
        }

        const float railW = (tx - tabGap) - railX + railPad;
        l.navRailRect = { railX, railY, railW, railH };
        l.dividerX = l.navRailRect.getRight() + 8.0f;

        // Zona 2 & 3: Trasporto Globale, LCD OLED, Armonia & PANIC
        const float tzX = l.dividerX + 9.0f;
        const float tzW = std::max(320.0f, l.dockRect.getRight() - 8.0f - tzX);
        l.transportZone = { tzX, dockY + 6.0f, tzW, dockH - 12.0f };
        return l;
    }
};

void drawFloatingTooltip(juce::Graphics& g, const juce::Rectangle<float>& anchor,
                         const juce::String& text, int compWidth)
{
    if (MiMOLookAndFeel::isComicStyle)
    {
        ui::drawFloatingTooltip(g, anchor, text, compWidth);
        return;
    }

    if (text.isEmpty() || anchor.isEmpty())
        return;

    const juce::Font font(11.5f, juce::Font::bold);
    const float textW = font.getStringWidthFloat(text);
    const float tipW = std::min(340.0f, textW + 22.0f);
    const float tipH = 26.0f;
    const float tipX = juce::jlimit(10.0f, static_cast<float>(compWidth) - tipW - 10.0f,
                                    anchor.getCentreX() - tipW * 0.5f);
    const float tipY = std::max(8.0f, anchor.getY() - tipH - 10.0f);
    const juce::Rectangle<float> tipRect(tipX, tipY, tipW, tipH);

    // Ombra discreta del tooltip
    g.setColour(juce::Colours::black.withAlpha(MiMOLookAndFeel::isDarkMode ? 0.36f : 0.14f));
    g.fillRoundedRectangle(tipRect.translated(0.0f, 2.5f), 7.0f);

    const juce::Colour bg = MiMOLookAndFeel::isDarkMode ? juce::Colour(0xFF141821) : juce::Colour(0xFF1F1A17);
    g.setColour(bg.withAlpha(0.96f));
    g.fillRoundedRectangle(tipRect, 7.0f);

    g.setColour(MiMOLookAndFeel::isDarkMode ? MiMOLookAndFeel::borderSubtle.brighter(0.25f)
                                            : juce::Colour(0xFF3E3530));
    g.drawRoundedRectangle(tipRect, 7.0f, 1.0f);

    g.setColour(juce::Colour(0xFFF8FAFC));
    g.setFont(font);
    g.drawText(text, tipRect.toNearestInt(), juce::Justification::centred, true);
}
} // namespace

juce::Rectangle<float> BottomDock::getUnifiedDockBounds(const MainComponent& comp) noexcept
{
    return DockShellLayout::build(comp.getWidth(), comp.getHeight(), comp.activeTab,
                                  comp.sidebarOpen, comp.creatorModeEnabled).dockRect;
}

juce::Rectangle<float> BottomDock::getTransportZoneBounds(const MainComponent& comp) noexcept
{
    return DockShellLayout::build(comp.getWidth(), comp.getHeight(), comp.activeTab,
                                  comp.sidebarOpen, comp.creatorModeEnabled).transportZone;
}

juce::Rectangle<float> BottomDock::getDockTabBounds(const MainComponent& comp, int tabIdx) noexcept
{
    const auto lay = DockShellLayout::build(comp.getWidth(), comp.getHeight(), comp.activeTab,
                                            comp.sidebarOpen, comp.creatorModeEnabled);
    if (tabIdx >= 0 && tabIdx < lay.tabCount)
        return lay.tabRects[tabIdx];
    return {};
}

juce::Rectangle<float> BottomDock::getDockTabBounds(int tabIdx, int compWidth, int compHeight, int tabCount)
{
    const auto lay = DockShellLayout::build(compWidth, compHeight, ActiveTab::Studio, false, tabCount >= 5);
    if (tabIdx >= 0 && tabIdx < lay.tabCount)
        return lay.tabRects[tabIdx];
    return {};
}

juce::Rectangle<float> BottomDock::getSlotBounds(int slotIdx, int compWidth, int compHeight, ActiveTab activeTab)
{
    if (activeTab == ActiveTab::Live)
    {
        const float totalW = static_cast<float>(compWidth - 170); // Riserva spazio per il Looper
        const float startX = 24.0f;
        const float gap = 12.0f;
        const float slotW = (totalW - 4.0f * gap) / 5.0f;
        const float y = static_cast<float>(compHeight - 250);
        const float slotH = 186.0f;
        return { startX + static_cast<float>(slotIdx) * (slotW + gap), y, slotW, slotH };
    }

    const float totalW = std::min(880.0f, static_cast<float>(compWidth - 40));
    const float startX = (static_cast<float>(compWidth) - totalW) * 0.5f;
    const float slotW = (totalW - 4.0f * 10.0f) / 5.0f;
    const float y = static_cast<float>(compHeight - 122);
    return { startX + static_cast<float>(slotIdx) * (slotW + 10.0f), y, slotW, 48.0f };
}

juce::Rectangle<float> BottomDock::getLooperBounds(int compWidth, int compHeight, ActiveTab activeTab)
{
    if (activeTab == ActiveTab::Live)
    {
        const float x = static_cast<float>(compWidth - 142);
        const float y = static_cast<float>(compHeight - 250);
        return { x, y, 118.0f, 186.0f };
    }
    return { static_cast<float>(compWidth) * 0.5f - 230.0f, static_cast<float>(compHeight - 180), 460.0f, 46.0f };
}

void BottomDock::paintBottomDockAndSlots(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();

    const juce::Colour slotColours[5] = {
        MiMOLookAndFeel::familyInstrument,
        MiMOLookAndFeel::familyInput,
        MiMOLookAndFeel::familyTempo,
        MiMOLookAndFeel::familyMix,
        MiMOLookAndFeel::familyEffect
    };

    // 1. I 5 Slot Scena Hardware in basso (mostrati in Studio quando compare la Polaroid)
    if (comp.activeTab != ActiveTab::Live)
    {
        const bool showSlots = comp.hasPendingPolaroid || (comp.dragMode == MainComponent::DragMode::DragPolaroid);
        if (showSlots)
        {
            for (int i = 0; i < 5; ++i)
            {
                const auto r = getSlotBounds(i, w, h, comp.activeTab);
                const bool assigned = comp.sceneSlots[i].isValid;
                const bool isHover = (comp.hoveredSlotIndex == i);
                const auto sCol = slotColours[i];

                ui::drawStudioPanel(g, r, 11.0f, sCol,
                                    isHover ? 0.22f : (assigned ? 0.12f : 0.0f),
                                    isHover ? sCol : ((comp.activeSceneSlot == i && assigned) ? sCol.withAlpha(0.8f) : juce::Colours::transparentBlack),
                                    isHover || (comp.activeSceneSlot == i && assigned) ? 1.8f : 1.15f,
                                    isHover ? 1.25f : 0.75f);

                // Banda laterale sinistra colore famiglia
                g.setColour(sCol);
                g.fillRoundedRectangle(r.getX(), r.getY(), 4.5f, r.getHeight(), 2.2f);

                const juce::Rectangle<float> badge(r.getX() + 11.0f, r.getCentreY() - 10.0f, 20.0f, 20.0f);
                g.setColour(sCol);
                g.fillEllipse(badge);
                g.setColour(ui::contrastTextOn(sCol));
                g.setFont(juce::Font(11.0f, juce::Font::bold));
                g.drawText(juce::String(i + 1), badge.toNearestInt(), juce::Justification::centred);

                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(12.2f, juce::Font::bold));
                g.drawText(assigned ? ("S" + juce::String(i + 1) + ": " + comp.sceneSlots[i].title)
                                    : ("Slot Scena " + juce::String(i + 1)),
                           static_cast<int>(r.getX() + 37), static_cast<int>(r.getY() + 7),
                           static_cast<int>(r.getWidth() - 44), 17, juce::Justification::centredLeft, true);

                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(10.2f, juce::Font::plain));
                g.drawText(assigned ? "Assegna o sostituisci" : "Trascina Polaroid qui",
                           static_cast<int>(r.getX() + 37), static_cast<int>(r.getY() + 24),
                           static_cast<int>(r.getWidth() - 44), 16, juce::Justification::centredLeft, true);
            }
        }
    }

    // 2. Console Dock Inferiore Unificata (Navigazione + Trasporto Globale + Armonia + PANIC)
    const auto lay = DockShellLayout::build(w, h, comp.activeTab, comp.sidebarOpen, comp.creatorModeEnabled);
    const auto& dockR = lay.dockRect;

    // Ombreggiatura + Corpo Console Dock
    const bool dark = MiMOLookAndFeel::isDarkMode;
    if (MiMOLookAndFeel::isComicStyle)
    {
        ui::drawStudioPanel(g, dockR, 15.0f, MiMOLookAndFeel::familyTempo, 0.10f,
                            juce::Colours::transparentBlack, 2.4f, 1.1f);
        ui::drawRecessedRail(g, lay.navRailRect, 10.0f);
    }
    else
    {
        g.setColour(juce::Colours::black.withAlpha(dark ? 0.10f : 0.04f));
        g.fillRoundedRectangle(dockR.expanded(4.0f, 3.0f).translated(0.0f, 5.0f), 17.0f);
        g.setColour(juce::Colours::black.withAlpha(dark ? 0.18f : 0.07f));
        g.fillRoundedRectangle(dockR.expanded(1.5f, 1.5f).translated(0.0f, 2.5f), 15.0f);
        g.setColour(juce::Colours::black.withAlpha(dark ? 0.24f : 0.09f));
        g.fillRoundedRectangle(dockR.translated(0.0f, 1.0f), 14.0f);

        // Corpo principale della Console Dock (superficie elevata coerente Light/Dark)
        {
            const juce::Colour topCol = dark ? MiMOLookAndFeel::paperCard.brighter(0.08f)
                                             : MiMOLookAndFeel::polaroidWhite;
            const juce::Colour botCol = dark ? MiMOLookAndFeel::paperCard.darker(0.10f)
                                             : MiMOLookAndFeel::paperCard;
            juce::ColourGradient shellGrad(topCol, dockR.getX(), dockR.getY(),
                                           botCol, dockR.getX(), dockR.getBottom(), false);
            g.setGradientFill(shellGrad);
            g.fillRoundedRectangle(dockR, 14.0f);

            // Highlight superiore da 1px
            g.setColour((dark ? juce::Colours::white : juce::Colours::white).withAlpha(dark ? 0.09f : 0.65f));
            g.drawLine(dockR.getX() + 14.0f, dockR.getY() + 1.0f, dockR.getRight() - 14.0f, dockR.getY() + 1.0f, 1.0f);

            g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(dark ? 0.95f : 0.90f));
            g.drawRoundedRectangle(dockR, 14.0f, 1.25f);
        }

        // Binario incassato per le Tab Workspace
        g.setColour(MiMOLookAndFeel::paperBg.withAlpha(dark ? 0.62f : 0.55f));
        g.fillRoundedRectangle(lay.navRailRect, 10.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
        g.drawRoundedRectangle(lay.navRailRect, 10.0f, 1.0f);
    }

    const char* tabShortLabels[5] = { "Studio", "Time.", "Live", "Comm.", "Design" };
    const char* tabFullLabels[5]  = { "Studio", "Timeline", "Live", "Community", "Design" };
    const juce::Colour tabCols[5] = {
        MiMOLookAndFeel::crayonOchre,
        MiMOLookAndFeel::crayonSage,
        MiMOLookAndFeel::crayonCherry,
        MiMOLookAndFeel::crayonCyan,
        MiMOLookAndFeel::familyVisual
    };

    const int activeIdx = juce::jlimit(0, lay.tabCount - 1, static_cast<int>(comp.activeTab));
    const auto targetTabRect = lay.tabRects[activeIdx];
    if (!comp.dockAnimInitialized || std::abs(comp.dockAnimTabX - targetTabRect.getX()) > 500.0f)
    {
        comp.dockAnimTabX = targetTabRect.getX();
        comp.dockAnimTabW = targetTabRect.getWidth();
        comp.dockAnimInitialized = true;
    }

    // Pillola attiva scorrevole animata (60 FPS)
    {
        const juce::Rectangle<float> animPill(comp.dockAnimTabX, targetTabRect.getY(),
                                              comp.dockAnimTabW, targetTabRect.getHeight());
        const juce::Colour actCol = tabCols[activeIdx];
        if (MiMOLookAndFeel::isComicStyle)
        {
            ui::drawSlidingPill(g, animPill, actCol, 9.0f);
        }
        else
        {
            g.setColour(actCol.withAlpha(dark ? 0.24f : 0.34f));
            g.fillRoundedRectangle(animPill, 8.0f);
            g.setColour(actCol.withAlpha(dark ? 0.72f : 0.80f));
            g.drawRoundedRectangle(animPill, 8.0f, 1.25f);

            // Barra luminosa inferiore indicatrice
            const float glowW = std::min(34.0f, animPill.getWidth() - 14.0f);
            if (glowW > 8.0f)
            {
                g.setColour(actCol);
                g.fillRoundedRectangle(animPill.getCentreX() - glowW * 0.5f,
                                       animPill.getBottom() - 3.0f, glowW, 2.5f, 1.25f);
            }
        }
    }

    // Icone & Etichette delle Tab
    for (int i = 0; i < lay.tabCount; ++i)
    {
        const auto& tb = lay.tabRects[i];
        const bool isActive = (activeIdx == i);
        const bool isHover = (!isActive && comp.dockHoveredTabIdx == i);

        if (isHover)
        {
            g.setColour(tabCols[i].withAlpha(dark ? 0.14f : 0.18f));
            g.fillRoundedRectangle(tb, 8.0f);
        }

        const bool showText = lay.wideTabs || isActive;
        const float iconSize = 20.0f;
        const float iconX = showText ? (tb.getX() + 7.0f) : (tb.getCentreX() - iconSize * 0.5f);
        const float iconY = tb.getCentreY() - iconSize * 0.5f;
        const juce::Rectangle<float> iconBox(iconX, iconY, iconSize, iconSize);

        if (i == 0)      MiMOLookAndFeel::drawStudioIcon(g, iconBox, tabCols[i]);
        else if (i == 1) MiMOLookAndFeel::drawTimelineIcon(g, iconBox, tabCols[i]);
        else if (i == 2) MiMOLookAndFeel::drawLiveIcon(g, iconBox, tabCols[i]);
        else if (i == 3) MiMOLookAndFeel::drawCommunityIcon(g, iconBox, tabCols[i]);
        else             MiMOLookAndFeel::drawDesignIcon(g, iconBox, tabCols[i]);

        if (showText)
        {
            g.setColour(isActive ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(11.8f, isActive ? juce::Font::bold : juce::Font::plain));
            const char* lbl = (lay.wideTabs && lay.tabCount == 4) ? tabFullLabels[i] : tabShortLabels[i];
            g.drawText(lbl, static_cast<int>(iconBox.getRight() + 4.0f), static_cast<int>(tb.getY()),
                       static_cast<int>(tb.getRight() - iconBox.getRight() - 7.0f), static_cast<int>(tb.getHeight()),
                       juce::Justification::centredLeft, false);
        }
    }

    // Divisore verticale tra Navigazione e Trasporto Globale
    g.setColour(MiMOLookAndFeel::isComicStyle ? MiMOLookAndFeel::comicInkColour()
                                              : MiMOLookAndFeel::borderSubtle.withAlpha(0.85f));
    g.drawLine(lay.dividerX, dockR.getY() + 12.0f, lay.dividerX, dockR.getBottom() - 12.0f,
               MiMOLookAndFeel::isComicStyle ? 2.0f : 1.2f);

    // Zona 2 & 3: Trasporto Globale, LCD OLED, Armonia & PANIC
    TransportBarComponent::paintInRect(g, comp, lay.transportZone);

    // Micro-tooltip flottante sopra il controllo puntato
    if (comp.dockHoveredTip.isNotEmpty() && !comp.dockHoveredRect.isEmpty())
        drawFloatingTooltip(g, comp.dockHoveredRect, comp.dockHoveredTip, w);
}

bool BottomDock::handleDockMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const auto lay = DockShellLayout::build(w, h, comp.activeTab, comp.sidebarOpen, comp.creatorModeEnabled);

    // 1. Controllo Click sulle Tab Workspace dentro la Console Dock
    if (lay.dockRect.contains(pt))
    {
        for (int i = 0; i < lay.tabCount; ++i)
        {
            if (lay.tabRects[i].contains(pt))
            {
                if (comp.editingSlotIndex >= 0 && static_cast<ActiveTab>(i) == ActiveTab::Live)
                {
                    comp.sceneSlots[comp.editingSlotIndex].snapshot = { comp.nodes, comp.cables };
                    comp.editingSlotIndex = -1;
                }
                comp.activeTab = static_cast<ActiveTab>(i);
                comp.sidebarSearchFocused = false;
                comp.transportBpmEditing = false;
                comp.dockHoveredTabIdx = -1;
                comp.dockHoveredKey.clear();
                comp.dockHoveredTip.clear();
                comp.dockHoveredRect = {};
                comp.repaint();
                return true;
            }
        }

        if (TransportBarComponent::handleMouseDownInRect(comp, pt, e, lay.transportZone))
            return true;

        return true;
    }

    // 2. Controllo Click sui 5 Slot Scena in basso (Studio con Polaroid)
    const bool showSlots = comp.hasPendingPolaroid || (comp.dragMode == MainComponent::DragMode::DragPolaroid);
    if (showSlots && comp.activeTab != ActiveTab::Live)
    {
        for (int i = 0; i < 5; ++i)
        {
            if (getSlotBounds(i, w, h, comp.activeTab).contains(pt))
            {
                comp.activeSceneSlot = i;
                if (comp.hasPendingPolaroid)
                {
                    comp.assignPolaroidToSlot(i, comp.pendingPolaroid);
                    comp.hasPendingPolaroid = false;
                }
                else if (comp.sceneSlots[i].isValid)
                {
                    comp.nodes = comp.sceneSlots[i].snapshot.nodes;
                    comp.cables = comp.sceneSlots[i].snapshot.cables;
                }
                comp.repaint();
                return true;
            }
        }
    }

    // 3. Eventuale pulsante Quick-Edit "TORNA AL LIVE"
    if (comp.editingSlotIndex >= 0)
    {
        juce::Rectangle<float> saveBtn(static_cast<float>(w) * 0.5f - 195.0f, 16.0f, 390.0f, 44.0f);
        if (saveBtn.contains(pt))
        {
            comp.sceneSlots[comp.editingSlotIndex].snapshot = { comp.nodes, comp.cables };
            comp.editingSlotIndex = -1;
            comp.activeTab = ActiveTab::Live;
            comp.repaint();
            return true;
        }
    }

    return false;
}

bool BottomDock::handleDockMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto lay = DockShellLayout::build(comp.getWidth(), comp.getHeight(), comp.activeTab,
                                            comp.sidebarOpen, comp.creatorModeEnabled);
    if (!lay.dockRect.contains(pt))
        return false;

    static constexpr const char* kTabTips[5] = {
        "Home / Studio: Canvas a nodi",
        "Timeline: Arrangiamento, Take & Automazioni",
        "Live: Album Polaroid & 5 Scene",
        "Community: Plugin, Sample & Patch",
        "Design: Workbench Moduli (Creatore)"
    };

    for (int i = 0; i < lay.tabCount; ++i)
    {
        if (lay.tabRects[i].contains(pt))
        {
            comp.dockHoveredTabIdx = i;
            comp.dockHoveredKey = "tab_" + juce::String(i);
            comp.dockHoveredTip = kTabTips[i];
            comp.dockHoveredRect = lay.tabRects[i];
            return true;
        }
    }

    comp.dockHoveredTabIdx = -1;
    if (TransportBarComponent::handleMouseMoveInRect(comp, pt, lay.transportZone))
        return true;

    comp.dockHoveredKey.clear();
    comp.dockHoveredTip.clear();
    comp.dockHoveredRect = {};
    return true;
}

} // namespace mimo
