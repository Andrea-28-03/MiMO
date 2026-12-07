#include "LibrarySettingsModal.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include <algorithm>

namespace mimo
{

juce::Rectangle<float> LibrarySettingsModal::getLibraryModalBounds(int compWidth, int compHeight)
{
    const float w = std::min(760.0f, static_cast<float>(compWidth) - 40.0f);
    const float h = std::min(540.0f, static_cast<float>(compHeight) - 56.0f);
    return { (static_cast<float>(compWidth) - w) * 0.5f, (static_cast<float>(compHeight) - h) * 0.5f, w, h };
}

juce::Rectangle<float> LibrarySettingsModal::getWizardModalBounds(int compWidth, int compHeight)
{
    const float w = std::min(620.0f, static_cast<float>(compWidth) - 40.0f);
    const float h = std::min(430.0f, static_cast<float>(compHeight) - 60.0f);
    return { (static_cast<float>(compWidth) - w) * 0.5f, (static_cast<float>(compHeight) - h) * 0.5f, w, h };
}

void LibrarySettingsModal::paintLibraryManager(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    auto& mgr = mimo::data::LibraryManager::instance();

    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillRect(0, 0, w, h);

    const auto modal = getLibraryModalBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, modal, 970, MiMOLookAndFeel::familyInput, 0.14f,
                                   MiMOLookAndFeel::fountainInk, 2.0f, false, MiMOLookAndFeel::paperBg);

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawText(juce::String(juce::CharPointer_UTF8("LIBRERIE & CARTELLE GLOBALI (MIMO V4)")),
               static_cast<int>(modal.getX() + 22), static_cast<int>(modal.getY() + 14),
               static_cast<int>(modal.getWidth() - 90), 22, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText("Radice: " + mgr.getRootDirectory().getFullPathName(),
               static_cast<int>(modal.getX() + 22), static_cast<int>(modal.getY() + 36),
               static_cast<int>(modal.getWidth() - 90), 16, juce::Justification::centredLeft, true);

    if (comp.returnToSettingsOnClose)
    {
        juce::Rectangle<float> backBtn(modal.getRight() - 158.0f, modal.getY() + 14.0f, 114.0f, 24.0f);
        MiMOLookAndFeel::drawSketchBox(g, backBtn, 972, MiMOLookAndFeel::familyInput, 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("\xe2\x86\x90 Impostazioni"), backBtn.toNearestInt(), juce::Justification::centred);
    }

    juce::Rectangle<float> closeBtn(modal.getRight() - 36.0f, modal.getY() + 14.0f, 24.0f, 24.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, 971, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawLine(modal.getX() + 18.0f, modal.getY() + 58.0f, modal.getRight() - 18.0f, modal.getY() + 58.0f, 1.3f);

    // Tab laterali delle 8 tipologie
    const int totalKinds = static_cast<int>(mimo::data::LibraryAssetKind::Count);
    const int activeIdx = juce::jlimit(0, totalKinds - 1, comp.selectedLibraryKindIdx);
    const float listLeft = modal.getX() + 18.0f;
    const float tabW = 190.0f;
    float ty = modal.getY() + 68.0f;

    for (int i = 0; i < totalKinds; ++i)
    {
        const auto kind = static_cast<mimo::data::LibraryAssetKind>(i);
        const bool isSel = (i == activeIdx);
        const juce::Rectangle<float> tabR(listLeft, ty, tabW, 38.0f);
        MiMOLookAndFeel::drawSketchBox(g, tabR, 980 + i,
                                       isSel ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::paperCard,
                                       isSel ? 0.34f : 0.70f,
                                       isSel ? MiMOLookAndFeel::familyInput : juce::Colours::transparentBlack,
                                       isSel ? 1.8f : 1.1f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, isSel ? juce::Font::bold : juce::Font::plain));
        g.drawText(mimo::data::LibraryManager::getKindLabel(kind),
                   static_cast<int>(tabR.getX() + 10), static_cast<int>(tabR.getY() + 4),
                   120, 18, juce::Justification::centredLeft, true);

        const int cnt = mgr.getIndexedFileCount(kind);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(juce::String(cnt) + " file indicizzati",
                   static_cast<int>(tabR.getX() + 10), static_cast<int>(tabR.getY() + 20),
                   140, 14, juce::Justification::centredLeft, true);

        ty += 44.0f;
    }

    // Pannello destro: cartelle della tipologia selezionata
    const auto activeKind = static_cast<mimo::data::LibraryAssetKind>(activeIdx);
    const float rightX = listLeft + tabW + 14.0f;
    const float rightW = modal.getRight() - 18.0f - rightX;
    const juce::Rectangle<float> rightBox(rightX, modal.getY() + 68.0f, rightW, modal.getHeight() - 134.0f);
    MiMOLookAndFeel::drawSketchBox(g, rightBox, 990, MiMOLookAndFeel::paperCard, 0.85f,
                                   MiMOLookAndFeel::borderSubtle, 1.2f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("Cartelle configurate: " + mimo::data::LibraryManager::getKindLabel(activeKind),
               static_cast<int>(rightBox.getX() + 14), static_cast<int>(rightBox.getY() + 10),
               static_cast<int>(rightBox.getWidth() - 160), 20, juce::Justification::centredLeft);

    const juce::Rectangle<float> addBtn(rightBox.getRight() - 144.0f, rightBox.getY() + 8.0f, 132.0f, 26.0f);
    MiMOLookAndFeel::drawSketchBox(g, addBtn, 991, MiMOLookAndFeel::familyMix, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText("+ Aggiungi Cartella...", addBtn.toNearestInt(), juce::Justification::centred);

    const auto folders = mgr.getFolders(activeKind);
    float fy = rightBox.getY() + 46.0f;
    if (folders.isEmpty())
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(11.5f, juce::Font::plain));
        g.drawText("Nessuna cartella configurata per questa tipologia.",
                   static_cast<int>(rightBox.getX() + 14), static_cast<int>(fy + 16),
                   static_cast<int>(rightBox.getWidth() - 28), 24, juce::Justification::centred);
    }
    else
    {
        const int maxRows = std::min(7, folders.size());
        for (int r = 0; r < maxRows; ++r)
        {
            const juce::Rectangle<float> row(rightBox.getX() + 12.0f, fy, rightBox.getWidth() - 24.0f, 38.0f);
            const juce::File dir(folders[r]);
            const bool exists = dir.isDirectory();

            MiMOLookAndFeel::drawSketchBox(g, row, 1000 + r,
                                           exists ? MiMOLookAndFeel::paperBg : MiMOLookAndFeel::alarmRed,
                                           exists ? 0.80f : 0.20f,
                                           juce::Colours::transparentBlack, 1.0f);

            g.setColour(exists ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::alarmRed);
            g.setFont(juce::Font(10.5f, juce::Font::bold));
            g.drawText(folders[r],
                       static_cast<int>(row.getX() + 10), static_cast<int>(row.getY() + 4),
                       static_cast<int>(row.getWidth() - 134), 16, juce::Justification::centredLeft, true);

            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.0f, juce::Font::plain));
            g.drawText(exists ? "Cartella attiva" : "Percorso mancante (riallocare)",
                       static_cast<int>(row.getX() + 10), static_cast<int>(row.getY() + 20),
                       static_cast<int>(row.getWidth() - 134), 14, juce::Justification::centredLeft);

            const juce::Rectangle<float> openBtn(row.getRight() - 114.0f, row.getY() + 7.0f, 50.0f, 24.0f);
            MiMOLookAndFeel::drawSketchBox(g, openBtn, 1020 + r, MiMOLookAndFeel::familyInput, 0.25f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("Apri", openBtn.toNearestInt(), juce::Justification::centred);

            const juce::Rectangle<float> remBtn(row.getRight() - 58.0f, row.getY() + 7.0f, 50.0f, 24.0f);
            MiMOLookAndFeel::drawSketchBox(g, remBtn, 1040 + r, MiMOLookAndFeel::crayonCherry, 0.30f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.drawText("Rimuovi", remBtn.toNearestInt(), juce::Justification::centred);

            fy += 44.0f;
        }
    }

    // Azioni in basso
    const float botY = modal.getBottom() - 48.0f;
    const juce::Rectangle<float> createTreeBtn(rightX, botY, 210.0f, 32.0f);
    MiMOLookAndFeel::drawSketchBox(g, createTreeBtn, 1080, MiMOLookAndFeel::familyTempo, 0.32f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.8f, juce::Font::bold));
    g.drawText("Crea Struttura Documenti\\MiMO", createTreeBtn.toNearestInt(), juce::Justification::centred);

    const juce::Rectangle<float> rescanBtn(createTreeBtn.getRight() + 10.0f, botY, rightW - 220.0f, 32.0f);
    MiMOLookAndFeel::drawSketchBox(g, rescanBtn, 1081, MiMOLookAndFeel::familyInput, 0.35f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Riscansiona Tutto + VST3", rescanBtn.toNearestInt(), juce::Justification::centred);
}

bool LibrarySettingsModal::handleLibraryManagerMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto modal = getLibraryModalBounds(comp.getWidth(), comp.getHeight());
    auto& mgr = mimo::data::LibraryManager::instance();

    const juce::Rectangle<float> closeBtn(modal.getRight() - 36.0f, modal.getY() + 14.0f, 24.0f, 24.0f);
    const juce::Rectangle<float> backBtn(modal.getRight() - 158.0f, modal.getY() + 14.0f, 114.0f, 24.0f);
    if (closeBtn.contains(pt) || !modal.contains(pt) || (comp.returnToSettingsOnClose && backBtn.contains(pt)))
    {
        comp.libraryModalOpen = false;
        if (comp.returnToSettingsOnClose)
        {
            comp.audioStudioModalOpen = true;
            comp.returnToSettingsOnClose = false;
        }
        comp.repaint();
        return true;
    }

    const int totalKinds = static_cast<int>(mimo::data::LibraryAssetKind::Count);
    const int activeIdx = juce::jlimit(0, totalKinds - 1, comp.selectedLibraryKindIdx);
    const float listLeft = modal.getX() + 18.0f;
    const float tabW = 190.0f;
    float ty = modal.getY() + 68.0f;

    for (int i = 0; i < totalKinds; ++i)
    {
        const juce::Rectangle<float> tabR(listLeft, ty, tabW, 38.0f);
        if (tabR.contains(pt))
        {
            comp.selectedLibraryKindIdx = i;
            comp.repaint();
            return true;
        }
        ty += 44.0f;
    }

    const auto activeKind = static_cast<mimo::data::LibraryAssetKind>(activeIdx);
    const float rightX = listLeft + tabW + 14.0f;
    const float rightW = modal.getRight() - 18.0f - rightX;
    const juce::Rectangle<float> rightBox(rightX, modal.getY() + 68.0f, rightW, modal.getHeight() - 134.0f);

    const juce::Rectangle<float> addBtn(rightBox.getRight() - 144.0f, rightBox.getY() + 8.0f, 132.0f, 26.0f);
    if (addBtn.contains(pt))
    {
        comp.libraryFolderChooser = std::make_unique<juce::FileChooser>(
            "Seleziona cartella per " + mimo::data::LibraryManager::getKindLabel(activeKind),
            mgr.getRootDirectory());
        comp.libraryFolderChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [safeThis = juce::Component::SafePointer<MainComponent>(&comp), activeKind](const juce::FileChooser& chooser)
            {
                const auto dir = chooser.getResult();
                if (auto* self = safeThis.getComponent())
                    self->libraryFolderChooser.reset();
                if (dir.isDirectory())
                {
                    mimo::data::LibraryManager::instance().addFolder(activeKind, dir);
                    if (auto* self = safeThis.getComponent())
                        self->repaint();
                }
            });
        return true;
    }

    const auto folders = mgr.getFolders(activeKind);
    float fy = rightBox.getY() + 46.0f;
    const int maxRows = std::min(7, folders.size());
    for (int r = 0; r < maxRows; ++r)
    {
        const juce::Rectangle<float> row(rightBox.getX() + 12.0f, fy, rightBox.getWidth() - 24.0f, 38.0f);
        const juce::Rectangle<float> openBtn(row.getRight() - 114.0f, row.getY() + 7.0f, 50.0f, 24.0f);
        const juce::Rectangle<float> remBtn(row.getRight() - 58.0f, row.getY() + 7.0f, 50.0f, 24.0f);

        if (openBtn.contains(pt))
        {
            const juce::File f(folders[r]);
            if (f.exists())
                f.revealToUser();
            return true;
        }
        if (remBtn.contains(pt))
        {
            mgr.removeFolder(activeKind, r);
            comp.repaint();
            return true;
        }
        fy += 44.0f;
    }

    const float botY = modal.getBottom() - 48.0f;
    const juce::Rectangle<float> createTreeBtn(rightX, botY, 210.0f, 32.0f);
    if (createTreeBtn.contains(pt))
    {
        mgr.ensureDefaultHierarchy();
        mgr.rescanAll();
        comp.repaint();
        return true;
    }

    const juce::Rectangle<float> rescanBtn(createTreeBtn.getRight() + 10.0f, botY, rightW - 220.0f, 32.0f);
    if (rescanBtn.contains(pt))
    {
        mgr.rescanAll();
        mimo::dsp::PluginHostManager::instance().startBackgroundScan(false);
        comp.repaint();
        return true;
    }

    return true;
}

void LibrarySettingsModal::paintOnboardingWizard(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    auto& mgr = mimo::data::LibraryManager::instance();

    g.setColour(juce::Colours::black.withAlpha(0.70f));
    g.fillRect(0, 0, w, h);

    const auto modal = getWizardModalBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, modal, 1100, MiMOLookAndFeel::familyMix, 0.16f,
                                   MiMOLookAndFeel::fountainInk, 2.2f, false, MiMOLookAndFeel::paperBg);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(17.0f, juce::Font::bold));
    g.drawText("BENVENUTO IN MIMO HUB V4",
               static_cast<int>(modal.getX() + 24), static_cast<int>(modal.getY() + 16),
               static_cast<int>(modal.getWidth() - 48), 24, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String(juce::CharPointer_UTF8("Setup rapido 1-Click delle tue librerie locali e cartelle VST3 di sistema.")),
               static_cast<int>(modal.getX() + 24), static_cast<int>(modal.getY() + 42),
               static_cast<int>(modal.getWidth() - 48), 18, juce::Justification::centredLeft);

    const juce::Rectangle<float> infoCard(modal.getX() + 24.0f, modal.getY() + 72.0f, modal.getWidth() - 48.0f, 240.0f);
    MiMOLookAndFeel::drawSketchBox(g, infoCard, 1102, MiMOLookAndFeel::paperCard, 0.85f,
                                   MiMOLookAndFeel::borderSubtle, 1.3f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawText("Cartella Libreria Principale:",
               static_cast<int>(infoCard.getX() + 14), static_cast<int>(infoCard.getY() + 12),
               static_cast<int>(infoCard.getWidth() - 28), 18, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::familyInput);
    g.setFont(juce::Font(11.2f, juce::Font::bold));
    g.drawText(mgr.getRootDirectory().getFullPathName(),
               static_cast<int>(infoCard.getX() + 14), static_cast<int>(infoCard.getY() + 32),
               static_cast<int>(infoCard.getWidth() - 28), 18, juce::Justification::centredLeft, true);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.5f, juce::Font::plain));
    const juce::String subList(juce::CharPointer_UTF8(
        "Sottocartelle create automaticamente:\n"
        "• Samples/   • SoundFonts/   • MIDI/   • ImpulseResponses/\n"
        "• Visuals/   • Community/    • Themes/"));
    g.drawFittedText(subList,
                     static_cast<int>(infoCard.getX() + 14), static_cast<int>(infoCard.getY() + 58),
                     static_cast<int>(infoCard.getWidth() - 28), 64, juce::Justification::topLeft, 3);

    const auto vstDirs = mgr.getDetectedSystemVst3Folders();
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("Percorsi VST3 di sistema rilevati (" + juce::String(vstDirs.size()) + "):",
               static_cast<int>(infoCard.getX() + 14), static_cast<int>(infoCard.getY() + 136),
               static_cast<int>(infoCard.getWidth() - 28), 18, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.2f, juce::Font::plain));
    const juce::String vstTxt = vstDirs.isEmpty()
        ? juce::String("Nessuna cartella VST3 standard rilevata (puoi aggiungerla in seguito).")
        : vstDirs.joinIntoString("\n");
    g.drawFittedText(vstTxt,
                     static_cast<int>(infoCard.getX() + 14), static_cast<int>(infoCard.getY() + 158),
                     static_cast<int>(infoCard.getWidth() - 28), 68, juce::Justification::topLeft, 4);

    // 3 Azioni chiare in basso
    const float btnY = modal.getBottom() - 62.0f;
    const float innerW = modal.getWidth() - 48.0f;
    const juce::Rectangle<float> confirmBtn(modal.getX() + 24.0f, btnY, innerW * 0.46f, 40.0f);
    const juce::Rectangle<float> customBtn(confirmBtn.getRight() + 10.0f, btnY, innerW * 0.30f, 40.0f);
    const juce::Rectangle<float> laterBtn(customBtn.getRight() + 10.0f, btnY, modal.getRight() - 24.0f - (customBtn.getRight() + 10.0f), 40.0f);

    MiMOLookAndFeel::drawSketchBox(g, confirmBtn, 1110, MiMOLookAndFeel::familyMix, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("Conferma & Crea (1-Click)", confirmBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, customBtn, 1111, MiMOLookAndFeel::familyInput, 0.32f);
    g.drawText("Personalizza...", customBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, laterBtn, 1112, MiMOLookAndFeel::paperCard, 0.70f);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.drawText("Dopo", laterBtn.toNearestInt(), juce::Justification::centred);
}

bool LibrarySettingsModal::handleOnboardingWizardMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto modal = getWizardModalBounds(comp.getWidth(), comp.getHeight());
    auto& mgr = mimo::data::LibraryManager::instance();

    const float btnY = modal.getBottom() - 62.0f;
    const float innerW = modal.getWidth() - 48.0f;
    const juce::Rectangle<float> confirmBtn(modal.getX() + 24.0f, btnY, innerW * 0.46f, 40.0f);
    const juce::Rectangle<float> customBtn(confirmBtn.getRight() + 10.0f, btnY, innerW * 0.30f, 40.0f);
    const juce::Rectangle<float> laterBtn(customBtn.getRight() + 10.0f, btnY, modal.getRight() - 24.0f - (customBtn.getRight() + 10.0f), 40.0f);

    if (confirmBtn.contains(pt))
    {
        mgr.ensureDefaultHierarchy();
        mgr.rescanAll();
        mgr.markFirstRunCompleted(true);
        comp.libraryWizardOpen = false;
        comp.repaint();
        return true;
    }
    if (customBtn.contains(pt))
    {
        mgr.markFirstRunCompleted(true);
        comp.libraryWizardOpen = false;
        comp.libraryModalOpen = true;
        comp.repaint();
        return true;
    }
    if (laterBtn.contains(pt) || !modal.contains(pt))
    {
        mgr.markFirstRunCompleted(true);
        comp.libraryWizardOpen = false;
        comp.repaint();
        return true;
    }
    return true;
}

} // namespace mimo
