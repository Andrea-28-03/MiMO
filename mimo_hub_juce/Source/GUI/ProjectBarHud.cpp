#include "ProjectBarHud.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "BadgeShowcaseOverlay.h"
#include "../Data/SongExporter.h"

namespace
{
juce::Rectangle<float> getBadgePillBounds(const mimo::MainComponent& comp) noexcept
{
    const auto pill = mimo::ProjectBarHud::getPillBounds(comp);
    return { pill.getRight() + 8.0f, pill.getY() + 1.0f, 68.0f, 32.0f };
}
} // namespace

namespace mimo
{

juce::Rectangle<float> ProjectBarHud::getPillBounds(const MainComponent& comp) noexcept
{
    const juce::Font f(12.2f, juce::Font::bold);
    const juce::String lbl = comp.currentProjectName + (comp.projectDirty ? " *" : "");
    const float w = juce::jlimit(185.0f, 320.0f, f.getStringWidthFloat(lbl) + 92.0f);
    return { 16.0f, 14.0f, w, 34.0f };
}

juce::Rectangle<float> ProjectBarHud::getSaveBtnBounds(const MainComponent& comp) noexcept
{
    const auto pill = getPillBounds(comp);
    return { pill.getRight() - 56.0f, pill.getY() + 4.0f, 26.0f, 26.0f };
}

void ProjectBarHud::paint(juce::Graphics& g, MainComponent& comp)
{
    if (comp.activeTab != ActiveTab::Studio)
        return;

    const auto pill = getPillBounds(comp);
    const auto saveBtn = getSaveBtnBounds(comp);
    const bool dark = MiMOLookAndFeel::isDarkMode;

    ui::drawStudioPanel(g, pill, 10.0f,
                        comp.projectDirty ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::familyInput,
                        comp.projectPillHovered ? 0.14f : (comp.projectDirty ? 0.08f : 0.03f),
                        comp.projectPillHovered ? MiMOLookAndFeel::familyInput.withAlpha(0.75f) : juce::Colours::transparentBlack,
                        comp.projectPillHovered ? 1.4f : 1.15f, 0.85f);

    ui::drawFolderIcon(g, { pill.getX() + 10.0f, pill.getCentreY() - 8.0f, 16.0f, 16.0f },
                       comp.projectDirty ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::familyInput);

    // Indicatore Dirty State (pallino arancio/ocra)
    if (comp.projectDirty)
        ui::drawStatusDot(g, { pill.getX() + 31.0f, pill.getCentreY() }, 3.2f, MiMOLookAndFeel::familyTempo, 0.45f);

    const float textX = comp.projectDirty ? (pill.getX() + 39.0f) : (pill.getX() + 31.0f);
    const float textW = saveBtn.getX() - textX - 4.0f;
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.2f, juce::Font::bold));
    g.drawText(comp.currentProjectName, static_cast<int>(textX), static_cast<int>(pill.getY()),
               static_cast<int>(textW), static_cast<int>(pill.getHeight()), juce::Justification::centredLeft, true);

    // Pulsante Salva rapido dentro la capsula
    g.setColour(comp.projectSaveHovered
                    ? MiMOLookAndFeel::familyMix.withAlpha(dark ? 0.30f : 0.34f)
                    : MiMOLookAndFeel::paperBg.withAlpha(0.65f));
    g.fillRoundedRectangle(saveBtn, 6.5f);
    g.setColour(comp.projectDirty ? MiMOLookAndFeel::familyTempo : MiMOLookAndFeel::inkMuted);
    g.drawRoundedRectangle(saveBtn, 6.5f, 1.0f);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("S", saveBtn.toNearestInt(), juce::Justification::centred);

    // Freccetta menu a destra
    const juce::Rectangle<float> arrowR(saveBtn.getRight() + 3.0f, pill.getY(), pill.getRight() - saveBtn.getRight() - 6.0f, pill.getHeight());
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("v", arrowR.toNearestInt(), juce::Justification::centred);

    // Pill percorso & spille 3D accanto al nome progetto
    const auto badgePill = getBadgePillBounds(comp);
    const bool badgeHov = badgePill.contains(comp.currentMousePos);
    const int unlocked = comp.badgeStore.getUnlockedCount();
    const juce::Colour badgeAccent = (unlocked >= 6) ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::familyInstrument;
    ui::drawStudioPanel(g, badgePill, 10.0f, badgeAccent,
                        badgeHov ? 0.22f : 0.10f,
                        badgeHov ? badgeAccent.withAlpha(0.88f) : badgeAccent.withAlpha(0.45f),
                        badgeHov ? 1.4f : 1.05f, 0.55f);
    g.setColour(badgeAccent);
    g.setFont(juce::Font("Segoe UI", 12.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\xe2\x98\x85"), static_cast<int>(badgePill.getX() + 7.0f),
               static_cast<int>(badgePill.getY()), 16, static_cast<int>(badgePill.getHeight()),
               juce::Justification::centred);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.4f, juce::Font::bold));
    g.drawText(juce::String(unlocked) + "/6",
               static_cast<int>(badgePill.getX() + 23.0f), static_cast<int>(badgePill.getY()),
               static_cast<int>(badgePill.getWidth() - 28.0f), static_cast<int>(badgePill.getHeight()),
               juce::Justification::centred);

    // Toast conferma salvataggio / caricamento / Collect All
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (comp.projectToastText.isNotEmpty() && now < comp.projectToastExpireSec)
    {
        const juce::Font tf(11.2f, juce::Font::bold);
        const float tw = juce::jlimit(160.0f, 360.0f, tf.getStringWidthFloat(comp.projectToastText) + 26.0f);
        const juce::Rectangle<float> toastR(badgePill.getRight() + 10.0f, pill.getY() + 3.0f, tw, 28.0f);
        ui::drawStudioPanel(g, toastR, 8.0f, MiMOLookAndFeel::familyMix, 0.22f,
                            MiMOLookAndFeel::familyMix.withAlpha(0.8f), 1.2f, 0.7f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(tf);
        g.drawText(comp.projectToastText, toastR.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    if (comp.projectSaveHovered)
        ui::drawFloatingTooltip(g, saveBtn, "Salva Progetto (Ctrl+S)", comp.getWidth());
    else if (comp.projectPillHovered)
        ui::drawFloatingTooltip(g, pill, "Menu Progetto Canzone (.mimosong)", comp.getWidth());
    else if (badgeHov)
        ui::drawFloatingTooltip(g, badgePill, "Spille & Capitoli Guidati (F1)", comp.getWidth());
}

bool ProjectBarHud::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.activeTab != ActiveTab::Studio)
        return false;

    if (getBadgePillBounds(comp).contains(pt))
    {
        BadgeShowcaseOverlay::open(comp);
        return true;
    }

    const auto pill = getPillBounds(comp);
    if (!pill.contains(pt))
        return false;

    if (getSaveBtnBounds(comp).contains(pt))
    {
        mimo::data::SongProjectManager::saveCurrentOrPrompt(comp, false);
        return true;
    }

    showProjectMenu(comp);
    return true;
}

bool ProjectBarHud::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.activeTab != ActiveTab::Studio)
    {
        comp.projectPillHovered = false;
        comp.projectSaveHovered = false;
        return false;
    }

    const auto pill = getPillBounds(comp);
    const auto badgePill = getBadgePillBounds(comp);
    const bool overPill = pill.contains(pt);
    const bool overBadge = badgePill.contains(pt);
    const bool overSave = overPill && getSaveBtnBounds(comp).contains(pt);

    const bool changed = (overPill != comp.projectPillHovered) || (overSave != comp.projectSaveHovered);
    comp.projectPillHovered = overPill;
    comp.projectSaveHovered = overSave;

    if (overPill || overBadge)
        comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    if (changed || overBadge)
        comp.repaint();
    return overPill || overBadge;
}

void ProjectBarHud::showProjectMenu(MainComponent& comp)
{
    juce::PopupMenu m;
    m.addItem(1, "Nuovo Progetto Canzone (Ctrl+N)");
    m.addItem(2, "Apri Progetto .mimosong... (Ctrl+O)");
    m.addSeparator();
    m.addItem(3, "Salva (Ctrl+S)");
    m.addItem(4, "Salva con Nome... (Ctrl+Shift+S)");
    m.addItem(5, "Salva Nuova Versione (v" + juce::String(comp.projectVersionCounter + 1) + ")",
              comp.currentProjectFile.existsAsFile());
    m.addSeparator();
    m.addItem(6, "Raccogli Tutti i File (Collect All & Save)...");
    m.addSeparator();
    juce::PopupMenu expMenu;
    expMenu.addItem(10, "Esporta Master WAV (24-bit)...");
    expMenu.addItem(11, "Esporta Stems Multitraccia (WAV)...");
    expMenu.addItem(12, "Esporta Canzone MIDI (.mid)...");
    m.addSubMenu("Esporta dalla Timeline", expMenu);

    m.showMenuAsync(juce::PopupMenu::Options(), [&comp](int res)
    {
        if (res == 1)      mimo::data::SongProjectManager::promptNewSong(comp);
        else if (res == 2) mimo::data::SongProjectManager::promptOpenSong(comp);
        else if (res == 3) mimo::data::SongProjectManager::saveCurrentOrPrompt(comp, false);
        else if (res == 4) mimo::data::SongProjectManager::saveCurrentOrPrompt(comp, true);
        else if (res == 5)
        {
            juce::File outF;
            juce::String err;
            if (!mimo::data::SongProjectManager::saveNewVersion(comp, outF, err) && err.isNotEmpty())
                comp.showProjectToast("Errore: " + err);
        }
        else if (res == 6)
        {
            mimo::data::SongProjectManager::promptCollectAllAndSave(comp);
        }
        else if (res == 10) mimo::data::SongExporter::promptExportMasterWav(comp);
        else if (res == 11) mimo::data::SongExporter::promptExportStemsWav(comp);
        else if (res == 12) mimo::data::SongExporter::promptExportMidi(comp);
    });
}

} // namespace mimo
