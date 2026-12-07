#include "ColorLegendModal.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>
#include <array>

namespace mimo
{

juce::Rectangle<float> ColorLegendModal::getModalBounds(int compWidth, int compHeight)
{
    const float w = std::min(760.0f, static_cast<float>(compWidth) - 40.0f);
    const float h = std::min(560.0f, static_cast<float>(compHeight) - 56.0f);
    const float x = (static_cast<float>(compWidth) - w) * 0.5f;
    const float y = (static_cast<float>(compHeight) - h) * 0.5f;
    return { x, y, w, h };
}

void ColorLegendModal::paint(juce::Graphics& g, MainComponent& comp)
{
    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const bool dark = comp.isDarkMode;

    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillRect(0, 0, w, h);

    const auto modal = getModalBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, modal, 960, MiMOLookAndFeel::familyInput, 0.14f,
                                   MiMOLookAndFeel::fountainInk, 2.0f, false, MiMOLookAndFeel::paperBg);

    // Header
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawText(juce::String(juce::CharPointer_UTF8("LEGENDA COLORI FUNZIONALI & FORME PIN (V4)")),
               static_cast<int>(modal.getX() + 22), static_cast<int>(modal.getY() + 14),
               static_cast<int>(modal.getWidth() - 90), 22, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String(juce::CharPointer_UTF8("Tema attivo: "))
                   + ThemeManager::instance().getActiveThemeName()
                   + (dark ? " (Dark)" : " (Light)")
                   + juce::String(juce::CharPointer_UTF8("  •  Doppia codifica Colore + Forma (WCAG 2.2 AA)")),
               static_cast<int>(modal.getX() + 22), static_cast<int>(modal.getY() + 36),
               static_cast<int>(modal.getWidth() - 90), 16, juce::Justification::centredLeft);

    // Pulsante Chiudi [X] e eventuale "<- Impostazioni"
    if (comp.returnToSettingsOnClose)
    {
        juce::Rectangle<float> backBtn(modal.getRight() - 158.0f, modal.getY() + 14.0f, 114.0f, 24.0f);
        MiMOLookAndFeel::drawSketchBox(g, backBtn, 962, MiMOLookAndFeel::familyInput, 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("\xe2\x86\x90 Impostazioni"), backBtn.toNearestInt(), juce::Justification::centred);
    }

    juce::Rectangle<float> closeBtn(modal.getRight() - 36.0f, modal.getY() + 14.0f, 24.0f, 24.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, 961, MiMOLookAndFeel::crayonCherry, 0.40f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::borderSubtle);
    g.drawLine(modal.getX() + 18.0f, modal.getY() + 58.0f, modal.getRight() - 18.0f, modal.getY() + 58.0f, 1.4f);

    // Tabella 6 Famiglie Ortogonali
    struct FamilyRowSpec
    {
        ModuleFamily fam;
        PinShapeType pin1;
        PinShapeType pin2;
        bool hasSecondPin;
        const char* pinCaption;
    };

    static constexpr std::array<FamilyRowSpec, 6> kRows {{
        { ModuleFamily::InputSensor, PinShapeType::ModulationTri,  PinShapeType::AudioCircle,   false, "Triangolo (CV / Modulazione)" },
        { ModuleFamily::Instrument,  PinShapeType::MidiPentagon,   PinShapeType::AudioCircle,   true,  "Pentagono (Note) + Cerchio (Audio)" },
        { ModuleFamily::Effect,      PinShapeType::AudioCircle,    PinShapeType::AudioCircle,   false, "Cerchio (Audio In/Out)" },
        { ModuleFamily::TempoBuddy,  PinShapeType::SyncSquare,     PinShapeType::TriggerDiamond,true,  "Quadrato (Sync) + Rombo (Trigger)" },
        { ModuleFamily::MixOutput,   PinShapeType::AudioCircle,    PinShapeType::AudioCircle,   false, "Cerchio (Audio Master)" },
        { ModuleFamily::VisualLight, PinShapeType::VisualHexagon,  PinShapeType::VisualHexagon, false, "Esagono (Video / ISF / DMX)" }
    }};

    const float listX = modal.getX() + 18.0f;
    const float listW = modal.getWidth() - 36.0f;
    const float rowH  = 60.0f;
    float curY = modal.getY() + 68.0f;

    for (size_t i = 0; i < kRows.size(); ++i)
    {
        const auto& spec = kRows[i];
        const juce::Colour famCol = MiMOLookAndFeel::familyColour(spec.fam);
        const juce::Rectangle<float> row(listX, curY, listW, rowH - 6.0f);

        // Card neutra + barra sinistra/superiore di famiglia
        g.setColour(MiMOLookAndFeel::paperCard);
        g.fillRoundedRectangle(row, 6.0f);
        g.setColour(famCol.withAlpha(0.14f));
        g.fillRoundedRectangle(row.withWidth(178.0f), 6.0f);
        g.setColour(famCol);
        g.fillRoundedRectangle(row.withWidth(6.0f), 3.0f);
        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(row, 6.0f, 1.1f);

        // Swatch + Nome Famiglia + Hex
        const juce::Rectangle<float> swatch(row.getX() + 16.0f, row.getY() + 12.0f, 22.0f, 22.0f);
        g.setColour(famCol);
        g.fillRoundedRectangle(swatch, 5.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawRoundedRectangle(swatch, 5.0f, 1.2f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(12.5f, juce::Font::bold));
        g.drawText(ThemeManager::getFamilyLabel(spec.fam),
                   static_cast<int>(swatch.getRight() + 8.0f), static_cast<int>(row.getY() + 8.0f),
                   132, 18, juce::Justification::centredLeft, true);

        const juce::String hexStr = "#" + famCol.toDisplayString(false).toUpperCase();
        const float ratio = ThemeManager::computeContrastRatio(MiMOLookAndFeel::fountainInk, MiMOLookAndFeel::paperCard);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(hexStr + "  (AA " + juce::String(ratio, 1) + ":1)",
                   static_cast<int>(swatch.getRight() + 8.0f), static_cast<int>(row.getY() + 26.0f),
                   132, 16, juce::Justification::centredLeft, true);

        // Pin geometrici reali
        const float pinAreaX = row.getX() + 190.0f;
        const float pinY = row.getCentreY() - 6.0f;
        MiMOLookAndFeel::drawPinJack(g, { pinAreaX + 12.0f, pinY }, 7.0f, spec.pin1, famCol);
        if (spec.hasSecondPin)
            MiMOLookAndFeel::drawPinJack(g, { pinAreaX + 34.0f, pinY }, 7.0f, spec.pin2, famCol);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText(juce::String(juce::CharPointer_UTF8(spec.pinCaption)),
                   static_cast<int>(pinAreaX), static_cast<int>(row.getBottom() - 20.0f),
                   215, 14, juce::Justification::centredLeft, true);

        // Ruolo + Esempi
        const float descX = row.getX() + 412.0f;
        const int descW = static_cast<int>(row.getRight() - descX - 10.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(ThemeManager::getFamilyRole(spec.fam),
                   static_cast<int>(descX), static_cast<int>(row.getY() + 8.0f),
                   descW, 18, juce::Justification::centredLeft, true);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.8f, juce::Font::plain));
        g.drawText(ThemeManager::getFamilyExamples(spec.fam),
                   static_cast<int>(descX), static_cast<int>(row.getY() + 27.0f),
                   descW, 16, juce::Justification::centredLeft, true);

        curY += rowH;
    }

    // Box delle 4 Regole Ferree in basso
    const juce::Rectangle<float> rulesBox(listX, curY + 4.0f, listW, modal.getBottom() - curY - 18.0f);
    MiMOLookAndFeel::drawSketchBox(g, rulesBox, 965, MiMOLookAndFeel::paperCard, 0.70f,
                                   MiMOLookAndFeel::borderSubtle, 1.2f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(juce::String(juce::CharPointer_UTF8("LE 4 REGOLE FERREE DEL COLORE MIMO V4")),
               static_cast<int>(rulesBox.getX() + 12), static_cast<int>(rulesBox.getY() + 6),
               static_cast<int>(rulesBox.getWidth() - 24), 16, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.8f, juce::Font::plain));
    const juce::String rulesText(juce::CharPointer_UTF8(
        "1. Card Neutra, Colore come Segnale (header, pin, cavi e archi manopola).   "
        "2. Stato: saturo = attivo, 16% = gruppi/cartelle, desaturato = Mute/Bypass [M].\n"
        "3. Rosso Allarme (#DC2626) riservato solo a clipping ed errori.   "
        "4. Doppia codifica inviolabile: ogni famiglia abbina tinta + forma geometrica del pin."));
    g.drawFittedText(rulesText,
                     static_cast<int>(rulesBox.getX() + 12), static_cast<int>(rulesBox.getY() + 24),
                     static_cast<int>(rulesBox.getWidth() - 24), static_cast<int>(rulesBox.getHeight() - 30),
                     juce::Justification::topLeft, 3);
}

bool ColorLegendModal::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    const auto modal = getModalBounds(comp.getWidth(), comp.getHeight());
    juce::Rectangle<float> closeBtn(modal.getRight() - 36.0f, modal.getY() + 14.0f, 24.0f, 24.0f);
    juce::Rectangle<float> backBtn(modal.getRight() - 158.0f, modal.getY() + 14.0f, 114.0f, 24.0f);

    if (closeBtn.contains(pt) || !modal.contains(pt) || (comp.returnToSettingsOnClose && backBtn.contains(pt)))
    {
        comp.colorLegendModalOpen = false;
        if (comp.returnToSettingsOnClose)
        {
            comp.audioStudioModalOpen = true;
            comp.returnToSettingsOnClose = false;
        }
        comp.repaint();
        return true;
    }
    return true;
}

} // namespace mimo
