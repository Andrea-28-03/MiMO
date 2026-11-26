#include "DesignWorkbenchView.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

void DesignWorkbenchView::paint(juce::Graphics& g, MainComponent& comp)
{
    const float w = static_cast<float>(comp.getWidth());
    const float h = static_cast<float>(comp.getHeight());
    const juce::Rectangle<float> panel(12.0f, 12.0f, w - 24.0f, h - 72.0f);

    MiMOLookAndFeel::drawSketchBox(g, panel, 9100, MiMOLookAndFeel::paperCard, 0.94f,
                                   MiMOLookAndFeel::familyVisual, 1.8f, false, MiMOLookAndFeel::paperCard);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(20.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("DESIGN WORKBENCH \xe2\x80\x94 Griglia 8px (1U\xe2\x80\x93" "4U)"),
               static_cast<int>(panel.getX() + 20), static_cast<int>(panel.getY() + 18),
               static_cast<int>(panel.getWidth() - 40), 28, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(13.0f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("Modalit\xc3\xa0 Creatore attiva. Banco a 3 colonne in preparazione (V4.3.2)."),
               static_cast<int>(panel.getX() + 20), static_cast<int>(panel.getY() + 50),
               static_cast<int>(panel.getWidth() - 40), 22, juce::Justification::centredLeft);
}

bool DesignWorkbenchView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    juce::ignoreUnused(comp, pt, e);
    return true;
}

bool DesignWorkbenchView::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    juce::ignoreUnused(comp, pt);
    return true;
}

bool DesignWorkbenchView::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt)
{
    juce::ignoreUnused(comp, pt);
    return true;
}

bool DesignWorkbenchView::handleMouseUp(MainComponent& comp, const juce::Point<float>& pt)
{
    juce::ignoreUnused(comp, pt);
    return true;
}

bool DesignWorkbenchView::handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY)
{
    juce::ignoreUnused(comp, pt, deltaY);
    return true;
}

bool DesignWorkbenchView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    juce::ignoreUnused(comp, key);
    return false;
}

} // namespace mimo
