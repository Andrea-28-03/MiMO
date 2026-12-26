#include "DesignWorkbenchHandEditor.h"
#include "DesignWorkbenchView.h"
#include "MimeHandCompanion.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <array>

namespace mimo
{

namespace
{

struct HandSliderSpec
{
    const char* label;
    float minVal;
    float maxVal;
    float MimeHandStyleParams::* member;
};

const std::array<HandSliderSpec, 10>& getSliderSpecs() noexcept
{
    static const std::array<HandSliderSpec, 10> kSpecs {{
        { "Larghezza Palmo",  14.0f, 34.0f, &MimeHandStyleParams::palmWidth },
        { "Altezza Palmo",    14.0f, 32.0f, &MimeHandStyleParams::palmHeight },
        { "Raggio Palmo",      4.0f, 14.0f, &MimeHandStyleParams::palmCorner },
        { "Spessore Dita",     2.0f,  5.5f, &MimeHandStyleParams::fingerThickness },
        { "Lunghezza Dita",   0.65f, 1.45f, &MimeHandStyleParams::fingerLengthScale },
        { "Scala Pollice",    0.65f, 1.45f, &MimeHandStyleParams::thumbScale },
        { "Larghezza Polsino",12.0f, 32.0f, &MimeHandStyleParams::cuffWidth },
        { "Altezza Polsino",   4.0f, 11.0f, &MimeHandStyleParams::cuffHeight },
        { "Spessore Bordo",    0.9f,  3.2f, &MimeHandStyleParams::strokeWidth },
        { "Scala Globale",    0.65f, 1.60f, &MimeHandStyleParams::overallScale }
    }};
    return kSpecs;
}

const char* kPoseLabels[7] = { "Punta", "Aperta", "Afferra", "Tap", "Pollice", "Spallucce", "Saluta" };

juce::Rectangle<float> getBgToggleRect(const juce::Rectangle<float>& stage) noexcept
{
    return { stage.getRight() - 126.0f, stage.getY() + 12.0f, 112.0f, 26.0f };
}

juce::Rectangle<float> getPosePillRect(const juce::Rectangle<float>& stage, int idx) noexcept
{
    const float w = 78.0f;
    const float gap = 6.0f;
    const float totalW = 7.0f * w + 6.0f * gap;
    const float sx = stage.getCentreX() - totalW * 0.5f;
    return { sx + static_cast<float>(idx) * (w + gap), stage.getBottom() - 42.0f, w, 28.0f };
}

juce::Rectangle<float> getSliderRowRect(const juce::Rectangle<float>& body, int idx) noexcept
{
    return { body.getX() + 6.0f, body.getY() + 34.0f + static_cast<float>(idx) * 34.0f,
             body.getWidth() - 12.0f, 30.0f };
}

juce::Rectangle<float> getSliderTrackRect(const juce::Rectangle<float>& row) noexcept
{
    return { row.getX() + 6.0f, row.getBottom() - 10.0f, row.getWidth() - 12.0f, 6.0f };
}

void computeActionBtnRects(const juce::Rectangle<float>& body,
                           juce::Rectangle<float>& outSave,
                           juce::Rectangle<float>& outSlim,
                           juce::Rectangle<float>& outOrig) noexcept
{
    const float y = body.getY() + 34.0f + 10.0f * 34.0f + 10.0f;
    const float avail = body.getWidth() - 12.0f;
    outSave = { body.getX() + 6.0f, y, avail, 30.0f };
    const float halfW = (avail - 6.0f) * 0.5f;
    outSlim = { body.getX() + 6.0f, y + 36.0f, halfW, 28.0f };
    outOrig = { outSlim.getRight() + 6.0f, y + 36.0f, halfW, 28.0f };
}

void updateSliderFromX(const juce::Rectangle<float>& body, int idx, float x)
{
    const auto& specs = getSliderSpecs();
    if (idx < 0 || idx >= static_cast<int>(specs.size()))
        return;
    const auto track = getSliderTrackRect(getSliderRowRect(body, idx));
    const float norm = juce::jlimit(0.0f, 1.0f, (x - track.getX()) / juce::jmax(10.0f, track.getWidth()));
    auto& p = MimeHandCompanion::getStyleParams();
    p.*(specs[static_cast<size_t>(idx)].member) = specs[static_cast<size_t>(idx)].minVal
        + norm * (specs[static_cast<size_t>(idx)].maxVal - specs[static_cast<size_t>(idx)].minVal);
}

} // namespace

void DesignWorkbenchHandEditor::paintStage(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& stageArea)
{
    const auto& st = DesignWorkbenchView::getState(comp);
    const auto bgRect = stageArea.reduced(4.0f);
    g.setColour(st.handPreviewDarkBg ? juce::Colour(0xFF141822) : juce::Colour(0xFFF6F2E9));
    g.fillRoundedRectangle(bgRect, 10.0f);

    const juce::Colour titleCol = st.handPreviewDarkBg ? juce::Colours::white : MiMOLookAndFeel::fountainInk;
    g.setColour(titleCol);
    g.setFont(juce::Font("Segoe UI", 14.0f, juce::Font::bold));
    g.drawText("MANO DEL MIMO - ANTEPRIMA LIVE", static_cast<int>(stageArea.getX() + 16.0f),
               static_cast<int>(stageArea.getY() + 12.0f), 290, 24, juce::Justification::centredLeft);

    const auto tog = getBgToggleRect(stageArea);
    g.setColour(MiMOLookAndFeel::familyInput.withAlpha(0.24f));
    g.fillRoundedRectangle(tog, 7.0f);
    g.setColour(MiMOLookAndFeel::familyInput.withAlpha(0.75f));
    g.drawRoundedRectangle(tog, 7.0f, 1.2f);
    g.setColour(titleCol);
    g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
    g.drawText(st.handPreviewDarkBg ? "Sfondo Scuro" : "Sfondo Chiaro", tog.toNearestInt(), juce::Justification::centred);

    // Anteprima ingrandita 3.6x al centro + anteprima reale 1.0x a destra
    const MimePose pose = static_cast<MimePose>(juce::jlimit(0, 6, st.handPreviewPose));
    MimeHandState previewState;
    const juce::Point<float> bigPos(stageArea.getCentreX() - 48.0f, stageArea.getCentreY() - 38.0f);
    MimeHandCompanion::paintMimeGlove(g, previewState, pose, bigPos, 3.6f, -0.06f, 1.0f);

    const juce::Point<float> realPos(stageArea.getCentreX() + 135.0f, stageArea.getCentreY() - 10.0f);
    MimeHandCompanion::paintMimeGlove(g, previewState, pose, realPos, 1.0f, -0.10f, 1.0f);
    g.setColour(titleCol.withAlpha(0.65f));
    g.setFont(juce::Font("Segoe UI", 10.0f, juce::Font::plain));
    g.drawText("Scala reale (1x)", static_cast<int>(realPos.x - 52.0f), static_cast<int>(realPos.y + 46.0f), 104, 16, juce::Justification::centred);

    for (int i = 0; i < 7; ++i)
    {
        const auto pr = getPosePillRect(stageArea, i);
        const bool active = (i == st.handPreviewPose);
        g.setColour(active ? MiMOLookAndFeel::familyInstrument.withAlpha(0.88f)
                           : (st.handPreviewDarkBg ? juce::Colours::white.withAlpha(0.10f) : MiMOLookAndFeel::paperCard));
        g.fillRoundedRectangle(pr, 7.0f);
        g.setColour(active ? MiMOLookAndFeel::familyInstrument : titleCol.withAlpha(0.32f));
        g.drawRoundedRectangle(pr, 7.0f, 1.2f);
        g.setColour(active ? juce::Colours::white : titleCol);
        g.setFont(juce::Font("Segoe UI", 10.5f, juce::Font::bold));
        g.drawText(kPoseLabels[i], pr.toNearestInt(), juce::Justification::centred);
    }
}

void DesignWorkbenchHandEditor::paintInspector(juce::Graphics& g, MainComponent& /*comp*/, const juce::Rectangle<float>& body)
{
    const auto& p = MimeHandCompanion::getStyleParams();
    const auto& specs = getSliderSpecs();

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
    g.drawText("PROPORZIONI MANO DEL MIMO", static_cast<int>(body.getX() + 6.0f), static_cast<int>(body.getY() + 6.0f),
               static_cast<int>(body.getWidth() - 12.0f), 20, juce::Justification::centredLeft);

    for (int i = 0; i < static_cast<int>(specs.size()); ++i)
    {
        const auto& sp = specs[static_cast<size_t>(i)];
        const float val = p.*(sp.member);
        const float norm = juce::jlimit(0.0f, 1.0f, (val - sp.minVal) / (sp.maxVal - sp.minVal));
        const auto row = getSliderRowRect(body, i);
        const auto track = getSliderTrackRect(row);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font("Segoe UI", 10.2f, juce::Font::bold));
        g.drawText(sp.label, static_cast<int>(row.getX() + 6.0f), static_cast<int>(row.getY() + 2.0f),
                   160, 15, juce::Justification::centredLeft);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.drawText(juce::String(val, 2), static_cast<int>(row.getRight() - 54.0f), static_cast<int>(row.getY() + 2.0f),
                   48, 15, juce::Justification::centredRight);

        g.setColour(MiMOLookAndFeel::borderSubtle);
        g.fillRoundedRectangle(track, 3.0f);
        g.setColour(MiMOLookAndFeel::familyInstrument);
        g.fillRoundedRectangle(track.withWidth(track.getWidth() * norm), 3.0f);
        const float kx = track.getX() + track.getWidth() * norm;
        g.fillEllipse(kx - 5.5f, track.getCentreY() - 5.5f, 11.0f, 11.0f);
    }

    juce::Rectangle<float> saveBtn, slimBtn, origBtn;
    computeActionBtnRects(body, saveBtn, slimBtn, origBtn);

    MiMOLookAndFeel::drawSketchBox(g, saveBtn, 9910, MiMOLookAndFeel::familyMix, 0.72f);
    MiMOLookAndFeel::drawSketchBox(g, slimBtn, 9911, MiMOLookAndFeel::familyInput, 0.35f);
    MiMOLookAndFeel::drawSketchBox(g, origBtn, 9912, MiMOLookAndFeel::paperCard, 0.75f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font("Segoe UI", 11.0f, juce::Font::bold));
    g.drawText("Salva Mano", saveBtn.toNearestInt(), juce::Justification::centred);
    g.drawText("Preset Snella", slimBtn.toNearestInt(), juce::Justification::centred);
    g.drawText("Originale", origBtn.toNearestInt(), juce::Justification::centred);
}

bool DesignWorkbenchHandEditor::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt,
                                                const juce::Rectangle<float>& stageArea, const juce::Rectangle<float>& body)
{
    auto& st = DesignWorkbenchView::getState(comp);

    if (stageArea.contains(pt))
    {
        if (getBgToggleRect(stageArea).contains(pt))
        {
            st.handPreviewDarkBg = !st.handPreviewDarkBg;
            comp.repaint();
            return true;
        }
        for (int i = 0; i < 7; ++i)
        {
            if (getPosePillRect(stageArea, i).contains(pt))
            {
                st.handPreviewPose = i;
                comp.repaint();
                return true;
            }
        }
    }

    if (!body.contains(pt))
        return false;

    for (int i = 0; i < 10; ++i)
    {
        if (getSliderRowRect(body, i).contains(pt))
        {
            st.activeHandSlider = i;
            updateSliderFromX(body, i, pt.x);
            comp.repaint();
            return true;
        }
    }

    juce::Rectangle<float> saveBtn, slimBtn, origBtn;
    computeActionBtnRects(body, saveBtn, slimBtn, origBtn);
    if (saveBtn.contains(pt))
    {
        const bool ok = MimeHandCompanion::saveStyleParams(MimeHandCompanion::getStyleParams());
        DesignWorkbenchView::setBanner(comp, ok ? "Stile Mano Mimo salvato!" : "Errore salvataggio Mano Mimo.", !ok);
        comp.repaint();
        return true;
    }
    if (slimBtn.contains(pt))
    {
        MimeHandCompanion::resetStyleToSlim();
        DesignWorkbenchView::setBanner(comp, "Preset 'Mano Snella' applicato e salvato.", false);
        comp.repaint();
        return true;
    }
    if (origBtn.contains(pt))
    {
        MimeHandCompanion::resetStyleToClassic();
        DesignWorkbenchView::setBanner(comp, "Preset 'Originale' ripristinato e salvato.", false);
        comp.repaint();
        return true;
    }
    return false;
}

bool DesignWorkbenchHandEditor::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::Rectangle<float>& body)
{
    auto& st = DesignWorkbenchView::getState(comp);
    if (st.activeHandSlider < 0)
        return false;
    updateSliderFromX(body, st.activeHandSlider, pt.x);
    comp.repaint();
    return true;
}

bool DesignWorkbenchHandEditor::handleMouseUp(MainComponent& comp)
{
    auto& st = DesignWorkbenchView::getState(comp);
    if (st.activeHandSlider < 0)
        return false;
    st.activeHandSlider = -1;
    comp.repaint();
    return true;
}

} // namespace mimo
