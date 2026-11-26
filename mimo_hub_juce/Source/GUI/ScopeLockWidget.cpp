#include "ScopeLockWidget.h"
#include "MiMOLookAndFeel.h"

namespace mimo
{

ScopeLockWidget::BoundsLayout ScopeLockWidget::computeLayout(const juce::Rectangle<float>& barBounds) noexcept
{
    BoundsLayout out;
    const float starW = std::min(24.0f, barBounds.getHeight());
    out.starBtn = { barBounds.getRight() - starW, barBounds.getY(), starW, barBounds.getHeight() };
    out.lockPill = { barBounds.getX(), barBounds.getY(), std::max(40.0f, out.starBtn.getX() - barBounds.getX() - 4.0f), barBounds.getHeight() };
    return out;
}

void ScopeLockWidget::paint(juce::Graphics& g,
                            const juce::Rectangle<float>& barBounds,
                            const mimo::data::ScopeLockState& state,
                            const juce::String& currentItemId,
                            juce::Colour accentColour,
                            int seed)
{
    const auto L = computeLayout(barBounds);
    const bool isLocked = state.locked && state.mode != mimo::data::ScopeLockMode::All;
    const juce::Colour pillCol = isLocked ? accentColour : MiMOLookAndFeel::paperBg;

    MiMOLookAndFeel::drawSketchBox(g, L.lockPill, seed, pillCol, isLocked ? 0.30f : 0.65f,
                                   isLocked ? accentColour : MiMOLookAndFeel::borderSubtle, 1.2f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, isLocked ? juce::Font::bold : juce::Font::plain));
    const juce::String prefix = isLocked ? juce::String::fromUTF8("\xf0\x9f\x94\x92 ") : juce::String::fromUTF8("\xf0\x9f\x94\x93 ");
    g.drawText(prefix + state.getSummaryBadge(), L.lockPill.reduced(5.0f, 1.0f).toNearestInt(),
               juce::Justification::centredLeft, true);

    const bool isFav = state.isItemFavorite(currentItemId);
    const juce::Colour starBg = isFav ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg;
    MiMOLookAndFeel::drawSketchBox(g, L.starBtn, seed + 1, starBg, isFav ? 0.45f : 0.65f,
                                   isFav ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::borderSubtle, 1.2f);
    g.setColour(isFav ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8(isFav ? "\xe2\x98\x85" : "\xe2\x98\x86"),
               L.starBtn.toNearestInt(), juce::Justification::centred, false);
}

bool ScopeLockWidget::handleMouseDown(const juce::Rectangle<float>& barBounds,
                                      const juce::Point<float>& pt,
                                      mimo::data::ScopeLockState& state,
                                      const juce::String& currentItemId,
                                      const juce::StringArray& availableFolders,
                                      const juce::StringArray& availableTags,
                                      std::function<void(const mimo::data::ScopeLockState&)> onChanged)
{
    if (!barBounds.contains(pt))
        return false;

    const auto L = computeLayout(barBounds);
    if (L.starBtn.contains(pt))
    {
        state.toggleFavorite(currentItemId);
        if (onChanged) onChanged(state);
        return true;
    }

    if (L.lockPill.contains(pt))
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Libero (Tutta la Libreria)", true, !state.locked || state.mode == mimo::data::ScopeLockMode::All);
        menu.addItem(2, "Solo Preferiti (" + juce::String(state.favorites.size()) + ")",
                     !state.favorites.isEmpty(),
                     state.locked && state.mode == mimo::data::ScopeLockMode::Favorites);

        if (!availableFolders.isEmpty())
        {
            juce::PopupMenu folderSub;
            for (int i = 0; i < availableFolders.size(); ++i)
            {
                const juce::String f = availableFolders[i];
                const bool active = state.locked && state.mode == mimo::data::ScopeLockMode::Folder && state.filterValue == f;
                folderSub.addItem(100 + i, f, true, active);
            }
            menu.addSubMenu("Blocca su Cartella", folderSub);
        }

        if (!availableTags.isEmpty())
        {
            juce::PopupMenu tagSub;
            for (int i = 0; i < availableTags.size(); ++i)
            {
                const juce::String t = availableTags[i];
                const bool active = state.locked && state.mode == mimo::data::ScopeLockMode::Tag && state.filterValue == t;
                tagSub.addItem(500 + i, "#" + t, true, active);
            }
            menu.addSubMenu("Blocca su Tag", tagSub);
        }

        mimo::data::ScopeLockState nextState = state;
        menu.showMenuAsync(juce::PopupMenu::Options(),
                           [nextState, availableFolders, availableTags, onChanged](int choice) mutable
        {
            if (choice <= 0)
                return;

            if (choice == 1)
            {
                nextState.mode = mimo::data::ScopeLockMode::All;
                nextState.filterValue.clear();
                nextState.locked = false;
            }
            else if (choice == 2)
            {
                nextState.mode = mimo::data::ScopeLockMode::Favorites;
                nextState.filterValue = "favorites";
                nextState.locked = true;
            }
            else if (choice >= 100 && choice < 100 + availableFolders.size())
            {
                nextState.mode = mimo::data::ScopeLockMode::Folder;
                nextState.filterValue = availableFolders[choice - 100];
                nextState.locked = true;
            }
            else if (choice >= 500 && choice < 500 + availableTags.size())
            {
                nextState.mode = mimo::data::ScopeLockMode::Tag;
                nextState.filterValue = availableTags[choice - 500];
                nextState.locked = true;
            }
            if (onChanged) onChanged(nextState);
        });
        return true;
    }

    return false;
}

} // namespace mimo
