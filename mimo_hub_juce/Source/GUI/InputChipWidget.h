#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "../Devices/HardwareWorkers.h"

namespace mimo
{

/**
 * InputChipWidget (Regola 7 - 00_MIMO_MASTER.md)
 * Chip compatto cliccabile (`Mic: <nome>`) che mostra lo stato reale del microfono
 * (attivo/spento/mancante), permette l'override granulare sul singolo nodo
 * e l'accesso in 1 click a Impostazioni -> Ingressi Master.
 */
class InputChipWidget
{
public:
    static void paintMicChip(juce::Graphics& g,
                             MainComponent& comp,
                             const juce::Rectangle<float>& r,
                             int seed)
    {
        const int st = comp.micStateAtomic.load(std::memory_order_relaxed);
        const bool isRunning = (st == static_cast<int>(HwState::Running));
        const bool isStarting = (st == static_cast<int>(HwState::Starting));
        const juce::Colour dotCol = isRunning ? juce::Colour(0xFF34A853)
                                              : (isStarting ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonCherry);

        MiMOLookAndFeel::drawSketchBox(g, r, seed, dotCol, isRunning ? 0.22f : 0.16f);

        // Pallino stato reale
        const float dotSz = 6.5f;
        g.setColour(dotCol);
        g.fillEllipse(r.getX() + 6.0f, r.getCentreY() - dotSz * 0.5f, dotSz, dotSz);

        juce::String devName = comp.getMicDeviceLabel();
        if (devName.length() > 16)
            devName = devName.substring(0, 15) + "..";
        const juce::String txt = "Mic: " + (isRunning ? devName : (isStarting ? "Avvio.." : "Off/Manc."));

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.2f, juce::Font::bold));
        g.drawText(txt,
                   static_cast<int>(r.getX() + 15.0f),
                   static_cast<int>(r.getY()),
                   static_cast<int>(r.getWidth() - 18.0f),
                   static_cast<int>(r.getHeight()),
                   juce::Justification::centredLeft, true);
    }

    static bool handleMicChipClick(MainComponent& comp,
                                   const juce::Rectangle<float>& r,
                                   const juce::Point<float>& worldPt)
    {
        if (!r.contains(worldPt))
            return false;

        juce::PopupMenu menu;
        juce::StringArray list;
        int curIdx = -1;
        {
            const juce::ScopedLock sl(comp.micInfoLock);
            list = comp.micDeviceList;
            curIdx = comp.micDeviceIndex.load();
        }

        menu.addSectionHeader("Sorgente Microfono (Regola 7)");
        if (list.isEmpty())
        {
            menu.addItem(900, "Nessun microfono rilevato (riprova)", true, false);
        }
        else
        {
            for (int i = 0; i < list.size(); ++i)
                menu.addItem(100 + i, list[i], true, i == curIdx);
        }
        menu.addSeparator();
        menu.addItem(1, "Apri Impostazioni Ingressi Master...");

        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, list](int res)
        {
            if (res == 1)
            {
                comp.audioStudioModalOpen = true;
                comp.settingsModalTab = 0;
                comp.repaint();
            }
            else if (res == 900)
            {
                if (comp.micWorker != nullptr)
                {
                    comp.micWorker->setWanted(true);
                    comp.micWorker->requestReopen();
                }
                comp.repaint();
            }
            else if (res >= 100 && (res - 100) < list.size())
            {
                const int idx = res - 100;
                comp.micDeviceIndex.store(idx);
                {
                    const juce::ScopedLock sl(comp.micInfoLock);
                    comp.micDeviceName = list[idx];
                }
                if (comp.micWorker != nullptr)
                {
                    comp.micWorker->setWanted(true);
                    comp.micWorker->requestReopen();
                }
                comp.repaint();
            }
        });
        return true;
    }
};

} // namespace mimo
