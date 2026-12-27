#include "MiMOEyeDrawer.h"
#include "../Devices/MimoLightProcessor.h"
#include "CanvasGraphEditor.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

struct MiMOEyeDrawerAccess
{
    struct GestureChipSlot
    {
        juce::String nodeId;
        size_t groupIdx = 0;
        size_t itemIdx = 0;
        juce::Rectangle<float> bounds;
    };

    struct GestureCatActionSlot
    {
        juce::String nodeId;
        size_t groupIdx = 0;
        bool turnOn = true;
        juce::Rectangle<float> bounds;
    };

    struct GestureQuickAddSlot
    {
        juce::String nodeId;
        juce::String label;
        juce::Colour colour;
        juce::Rectangle<float> bounds;
    };

    static juce::String& activeGestTabModuleId()
    {
        static juce::String id = "hw-gest-hands";
        return id;
    }

    static void drawActiveGestureBadges(juce::Graphics& g, juce::Rectangle<float> bounds, const mimo::GestureTrackingState& gs)
    {
        const juce::int64 nowMs = juce::Time::currentTimeMillis();
        const auto& specs = mimo::MiMOEyeServer::getGestureTriggerSpecs();

        std::vector<juce::String> labels;
        for (size_t i = 0; i < specs.size(); ++i)
        {
            if (gs.activeTriggers[i] || (gs.lastTriggerMs[i] > 0 && (nowMs - gs.lastTriggerMs[i]) < 520))
            {
                labels.push_back(specs[i].label);
                if (labels.size() >= 3)
                    break;
            }
        }
        if (labels.empty())
            return;

        float bx = bounds.getX() + 6.0f;
        const float by = bounds.getY() + 6.0f;
        for (const auto& lbl : labels)
        {
            const float tw = std::min(130.0f, 18.0f + static_cast<float>(lbl.length()) * 5.6f);
            if (bx + tw > bounds.getRight() - 4.0f)
                break;
            juce::Rectangle<float> pill(bx, by, tw, 17.0f);
            g.setColour(juce::Colour(0xE8FF7A18));
            g.fillRoundedRectangle(pill, 4.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(8.8f, juce::Font::bold));
            g.drawText(lbl, pill.toNearestInt(), juce::Justification::centred);
            bx += tw + 5.0f;
        }
    }

    static void drawCompositeVisionOverlays(juce::Graphics& g, juce::Rectangle<float> drawTarget, MainComponent& comp, bool drawOverVideo)
    {
        const bool anyHand = comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand
                           || !comp.latestEyeState.extraHands.empty();
        if (comp.isAnyBodyModuleInCanvas() || comp.latestBodyState.detected || !comp.latestBodyState.extraPoses.empty())
            MiMOEyeDrawer::drawBodySkeletonOverlay(g, drawTarget, comp.latestBodyState, drawOverVideo);

        if (comp.isAnyFaceModuleInCanvas() || comp.latestFaceState.detected)
        {
            MiMOEyeDrawer::drawFaceModuleOverlay(g, drawTarget, "hw-brows", comp.latestFaceState, drawOverVideo);
            MiMOEyeDrawer::drawFaceModuleOverlay(g, drawTarget, "hw-eyes", comp.latestFaceState, drawOverVideo);
            MiMOEyeDrawer::drawFaceModuleOverlay(g, drawTarget, "hw-smile", comp.latestFaceState, drawOverVideo);
            MiMOEyeDrawer::drawFaceModuleOverlay(g, drawTarget, "hw-mustache", comp.latestFaceState, drawOverVideo);
        }

        if (comp.isAnyHandModuleInCanvas() || anyHand)
        {
            MiMOEyeDrawer::drawHandSkeleton(g, drawTarget, comp.latestEyeState, drawOverVideo,
                                            comp.isHandEnabled(false), comp.isHandEnabled(true),
                                            comp.isHandTriggersEnabled(false), comp.isHandTriggersEnabled(true));
        }

        MiMOEyeDrawer::drawSocialTouchOverlay(g, drawTarget, comp.latestGestureState, drawOverVideo);
        drawActiveGestureBadges(g, drawTarget, comp.latestGestureState);
    }

    static void resolveActiveTab1Module(const MainComponent& comp)
    {
        auto isInCanvas = [&](const juce::String& id)
        {
            return std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const MainComponent::CanvasNode& n) { return n.id == id; });
        };
        if (!isInCanvas(activeGestTabModuleId()))
        {
            for (const auto& n : comp.nodes)
            {
                if (n.isGestureVisionNode() || n.isBodyVisionNode())
                {
                    activeGestTabModuleId() = n.id;
                    return;
                }
            }
        }
    }

    static void buildGestureManagerLayout(MainComponent& comp, juce::Rectangle<float> rp,
                                          std::vector<GestureQuickAddSlot>& quickAdds,
                                          std::vector<GestureCatActionSlot>& catActions,
                                          std::vector<GestureChipSlot>& itemChips)
    {
        quickAdds.clear();
        catActions.clear();
        itemChips.clear();

        resolveActiveTab1Module(comp);

        static const char* modIds[6] = { "hw-gest-hands", "hw-gest-face", "hw-gest-body", "hw-gest-social", "hw-crowd-space", "hw-body" };
        static const char* modNames[6] = { "Gest. Mani", "Gest. Volto", "Gest. Corpo", "Social Touch", "Crowd Spazio", "Corpo Intero" };
        const juce::Colour modCols[6] = {
            MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonSage,
            MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonMint
        };

        const float qbw = (rp.getWidth() - 24.0f - 25.0f) / 6.0f;
        for (int i = 0; i < 6; ++i)
        {
            quickAdds.push_back({
                modIds[i], modNames[i], modCols[i],
                { rp.getX() + 12.0f + static_cast<float>(i) * (qbw + 5.0f), rp.getY() + 36.0f, qbw, 26.0f }
            });
        }

        float cy = rp.getY() + 72.0f;
        const float maxBottom = rp.getBottom() - 12.0f;

        for (const auto& node : comp.nodes)
        {
            if (node.id != activeGestTabModuleId())
                continue;

            cy += 24.0f;
            for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
            {
                const auto& grp = node.outputGroups[gIdx];
                if (!grp.parentGroup.isEmpty() || grp.items.empty())
                    continue;
                if (cy + 24.0f > maxBottom)
                    break;

                catActions.push_back({ node.id, gIdx, false, { rp.getRight() - 144.0f, cy, 62.0f, 19.0f } });
                catActions.push_back({ node.id, gIdx, true,  { rp.getRight() - 78.0f,  cy, 64.0f, 19.0f } });
                cy += 22.0f;

                const int cols = 4;
                const float cw = (rp.getWidth() - 28.0f - static_cast<float>(cols - 1) * 5.0f) / static_cast<float>(cols);
                const int rowsNeeded = (static_cast<int>(grp.items.size()) + cols - 1) / cols;
                for (size_t iIdx = 0; iIdx < grp.items.size(); ++iIdx)
                {
                    const int col = static_cast<int>(iIdx) % cols;
                    const int row = static_cast<int>(iIdx) / cols;
                    const float iy = cy + static_cast<float>(row) * 23.0f;
                    if (iy + 20.0f > maxBottom)
                        break;
                    itemChips.push_back({
                        node.id, gIdx, iIdx,
                        { rp.getX() + 14.0f + static_cast<float>(col) * (cw + 5.0f), iy, cw, 20.0f }
                    });
                }
                cy += static_cast<float>(rowsNeeded) * 23.0f + 6.0f;
            }
        }
    }
};

namespace MiMOEyeDrawer
{

namespace
{
juce::Point<float> mapNormPt(juce::Rectangle<float> bounds, float pad, float x, float y)
{
    const float w = bounds.getWidth() - pad * 2.0f;
    const float h = bounds.getHeight() - pad * 2.0f;
    return { bounds.getX() + pad + juce::jlimit(0.0f, 1.0f, x) * w,
             bounds.getY() + pad + juce::jlimit(0.0f, 1.0f, y) * h };
}

void drawPointChain(juce::Graphics& g, const std::vector<juce::Point<float>>& pts,
                    juce::Colour col, float strokeW, bool closed = false)
{
    if (pts.size() < 2)
        return;

    juce::Path p;
    p.startNewSubPath(pts[0]);
    for (size_t i = 1; i < pts.size(); ++i)
        p.lineTo(pts[i]);
    if (closed)
        p.closeSubPath();

    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// =============================================================================
// Geometria Modale Vision Studio
// =============================================================================
juce::Rectangle<float> getModalBounds(int compWidth, int compHeight)
{
    const float mw = std::min(1040.0f, static_cast<float>(compWidth) - 24.0f);
    const float mh = std::min(660.0f, static_cast<float>(compHeight) - 24.0f);
    return { (static_cast<float>(compWidth) - mw) * 0.5f,
             (static_cast<float>(compHeight) - mh) * 0.5f,
             mw, mh };
}

juce::Rectangle<float> getModalCloseBounds(int w, int h)
{
    const auto mb = getModalBounds(w, h);
    return { mb.getRight() - 36.0f, mb.getY() + 14.0f, 24.0f, 24.0f };
}

juce::Rectangle<float> getModalTabBounds(int w, int h, int tabIdx)
{
    const auto mb = getModalBounds(w, h);
    const float tw = 126.0f;
    return { mb.getRight() - 46.0f - (3 - tabIdx) * (tw + 5.0f), mb.getY() + 14.0f, tw, 24.0f };
}

struct LightCrowdUiLayout
{
    juce::Rectangle<float> lightPreviewBox;
    juce::Rectangle<float> compareRawBtn;
    juce::Rectangle<float> autoModeBtn;
    juce::Rectangle<float> manualModeBtn;
    juce::Rectangle<float> resetLightBtn;
    juce::Rectangle<float> presetBtns[4];
    juce::Rectangle<float> lightSliders[3];
    juce::Rectangle<float> crowdAddBtn;
    juce::Rectangle<float> crowdConcertBtn;
    juce::Rectangle<float> crowdExhibitBtn;
    juce::Rectangle<float> crowdCaptureBgBtn;
    juce::Rectangle<float> crowdExclTopBtn;
    juce::Rectangle<float> crowdFreezeBtn;
    juce::Rectangle<float> crowdSensSlider;
    juce::Rectangle<float> crowdHeatmapBox;
};

static bool& lightPreviewCompareRaw()
{
    static bool showRaw = false;
    return showRaw;
}

static LightCrowdUiLayout buildLightCrowdLayout(juce::Rectangle<float> rp)
{
    LightCrowdUiLayout L;
    const float x0 = rp.getX() + 14.0f;
    const float bw = std::max(300.0f, rp.getWidth() - 28.0f);
    const float topY = rp.getY() + 60.0f;

    // Colonna sinistra: Anteprima Video Live + bottone Confronta Originale / Feed AI
    const float prevW = std::min(252.0f, bw * 0.37f);
    const float prevH = 142.0f;
    L.lightPreviewBox = { x0, topY, prevW, prevH };
    L.compareRawBtn   = { x0, topY + prevH + 6.0f, prevW, 24.0f };

    // Colonna destra: Comandi reali (Auto | Manuale | Reset, 4 preset, 3 slider)
    const float rx = x0 + prevW + 14.0f;
    const float rw = std::max(180.0f, bw - prevW - 14.0f);

    const float modeGap = 6.0f;
    const float modeW = (rw - 2.0f * modeGap) / 3.0f;
    L.autoModeBtn   = { rx, topY, modeW, 26.0f };
    L.manualModeBtn = { rx + modeW + modeGap, topY, modeW, 26.0f };
    L.resetLightBtn = { rx + 2.0f * (modeW + modeGap), topY, modeW, 26.0f };

    const float pGap = 5.0f;
    const float pw = (rw - 3.0f * pGap) * 0.25f;
    for (int i = 0; i < 4; ++i)
        L.presetBtns[i] = { rx + static_cast<float>(i) * (pw + pGap), topY + 34.0f, pw, 24.0f };

    const float sLblW = 128.0f;
    const float sValW = 46.0f;
    const float sBarW = std::max(70.0f, rw - sLblW - sValW);
    for (int si = 0; si < 3; ++si)
        L.lightSliders[si] = { rx + sLblW, topY + 72.0f + static_cast<float>(si) * 34.0f, sBarW, 22.0f };

    // Sezione Crowd / Spazio & Pubblico
    const float cy = topY + 188.0f;
    const float addW = std::min(190.0f, bw * 0.38f);
    L.crowdAddBtn = { x0 + bw - addW, cy, addW, 24.0f };

    const float gap = 6.0f;
    const float cBtnW = (bw - 4.0f * gap) * 0.20f;
    const float r2y = cy + 32.0f;
    L.crowdConcertBtn   = { x0 + 0.0f * (cBtnW + gap), r2y, cBtnW, 26.0f };
    L.crowdExhibitBtn   = { x0 + 1.0f * (cBtnW + gap), r2y, cBtnW, 26.0f };
    L.crowdCaptureBgBtn = { x0 + 2.0f * (cBtnW + gap), r2y, cBtnW, 26.0f };
    L.crowdExclTopBtn   = { x0 + 3.0f * (cBtnW + gap), r2y, cBtnW, 26.0f };
    L.crowdFreezeBtn    = { x0 + 4.0f * (cBtnW + gap), r2y, cBtnW, 26.0f };

    const float labelW = 136.0f;
    const float valW = 46.0f;
    L.crowdSensSlider = { x0 + labelW, r2y + 34.0f, std::max(80.0f, bw - labelW - valW), 22.0f };
    L.crowdHeatmapBox = { x0, r2y + 64.0f, bw, std::max(100.0f, rp.getBottom() - (r2y + 64.0f) - 12.0f) };
    return L;
}

juce::Rectangle<float> getLeftPanel(int w, int h)
{
    const auto mb = getModalBounds(w, h);
    const float contentY = mb.getY() + 56.0f;
    return { mb.getX() + 16.0f, contentY, 286.0f, mb.getBottom() - contentY - 14.0f };
}

juce::Rectangle<float> getRightPanel(int w, int h)
{
    const auto mb = getModalBounds(w, h);
    const auto lp = getLeftPanel(w, h);
    return { lp.getRight() + 12.0f, lp.getY(), mb.getRight() - lp.getRight() - 28.0f, lp.getHeight() };
}

juce::Rectangle<float> getRefreshCamBounds(int w, int h)
{
    const auto lp = getLeftPanel(w, h);
    return { lp.getRight() - 78.0f, lp.getY() + 8.0f, 68.0f, 21.0f };
}

juce::Rectangle<float> getCameraOptionBounds(int w, int h, int idx)
{
    const auto lp = getLeftPanel(w, h);
    return { lp.getX() + 10.0f, lp.getY() + 34.0f + static_cast<float>(idx) * 24.0f, lp.getWidth() - 20.0f, 22.0f };
}

juce::Rectangle<float> getFovModeBounds(int w, int h, int idx)
{
    const auto lp = getLeftPanel(w, h);
    const float bw = (lp.getWidth() - 20.0f - 12.0f) * 0.25f;
    return { lp.getX() + 10.0f + static_cast<float>(idx) * (bw + 4.0f), lp.getY() + 200.0f, bw, 22.0f };
}

juce::Rectangle<float> getFastResBounds(int w, int h, int idx)
{
    const auto lp = getLeftPanel(w, h);
    const float bw = (lp.getWidth() - 26.0f) * 0.5f;
    return { lp.getX() + 10.0f + static_cast<float>(idx) * (bw + 6.0f), lp.getY() + 244.0f, bw, 22.0f };
}

juce::Rectangle<float> getBackendModeBounds(int w, int h, int idx)
{
    const auto lp = getLeftPanel(w, h);
    const float bw = (lp.getWidth() - 26.0f) * 0.5f;
    return { lp.getX() + 10.0f + static_cast<float>(idx) * (bw + 6.0f), lp.getY() + 289.0f, bw, 24.0f };
}

juce::Rectangle<float> getFastShutterToggleBounds(int w, int h)
{
    const auto lp = getLeftPanel(w, h);
    return { lp.getX() + 10.0f, lp.getY() + 322.0f, lp.getWidth() - 20.0f, 24.0f };
}

juce::Rectangle<float> getRestartWorkerBounds(int w, int h)
{
    const auto lp = getLeftPanel(w, h);
    // Allineato dentro diagBox (lp.getBottom()-130 .. lp.getBottom()-42), zero overlap con Mani/Volto/Corpo
    return { lp.getRight() - 90.0f, lp.getBottom() - 69.0f, 74.0f, 21.0f };
}

juce::Rectangle<float> getViewToggleBounds(int w, int h)
{
    const auto lp = getLeftPanel(w, h);
    const float bw = (lp.getWidth() - 26.0f) * 0.5f;
    return { lp.getX() + 10.0f, lp.getBottom() - 34.0f, bw, 24.0f };
}

juce::Rectangle<float> getMirrorToggleBounds(int w, int h)
{
    const auto lp = getLeftPanel(w, h);
    const float bw = (lp.getWidth() - 26.0f) * 0.5f;
    return { lp.getX() + 16.0f + bw, lp.getBottom() - 34.0f, bw, 24.0f };
}

juce::Rectangle<float> getExpandFullBtnBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    return { rp.getRight() - 144.0f, rp.getY() + 8.0f, 132.0f, 22.0f };
}

juce::Rectangle<float> getPreviewBoxBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    const float previewH = std::max(210.0f, rp.getHeight() - 246.0f);
    return { rp.getX() + 12.0f, rp.getY() + 36.0f, rp.getWidth() - 24.0f, previewH };
}

float getControlsStartY(int w, int h)
{
    return getPreviewBoxBounds(w, h).getBottom() + 8.0f;
}

juce::Rectangle<float> getHandFilterBounds(int w, int h, int idx)
{
    const auto rp = getRightPanel(w, h);
    const float rowY = getControlsStartY(w, h);
    const float startX = rp.getX() + 140.0f;
    const float bw = (rp.getRight() - 12.0f - startX - 12.0f) / 3.0f;
    return { startX + static_cast<float>(idx) * (bw + 6.0f), rowY, bw, 22.0f };
}

juce::Rectangle<float> getInvertSidesBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    const float rowY = getControlsStartY(w, h) + 27.0f;
    const float startX = rp.getX() + 140.0f;
    const float bw = (rp.getRight() - 12.0f - startX - 12.0f) / 3.0f;
    return { startX + 2.0f * (bw + 6.0f), rowY, bw, 22.0f };
}

juce::Rectangle<float> getZoneModeToggleBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    const float rowY = getControlsStartY(w, h) + 27.0f;
    const float startX = rp.getX() + 140.0f;
    const float bw = (rp.getRight() - 12.0f - startX - 12.0f) / 3.0f;
    return { startX, rowY, bw, 22.0f };
}

juce::Rectangle<float> getManualSwapBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    const float rowY = getControlsStartY(w, h) + 27.0f;
    const float startX = rp.getX() + 140.0f;
    const float bw = (rp.getRight() - 12.0f - startX - 12.0f) / 3.0f;
    return { startX + (bw + 6.0f), rowY, bw, 22.0f };
}

juce::Rectangle<float> getPinchSensBounds(int w, int h, int idx)
{
    const auto rp = getRightPanel(w, h);
    const float rowY = getControlsStartY(w, h) + 54.0f;
    const float startX = rp.getX() + 140.0f;
    const float bw = (rp.getRight() - 12.0f - startX - 12.0f) / 3.0f;
    return { startX + static_cast<float>(idx) * (bw + 6.0f), rowY, bw, 22.0f };
}

juce::Rectangle<float> getGestureBounds(int w, int h, int idx)
{
    const auto rp = getRightPanel(w, h);
    const float startY = getControlsStartY(w, h) + 100.0f;
    const float cw = (rp.getWidth() - 28.0f - 8.0f) * 0.5f;
    return { rp.getX() + 12.0f + static_cast<float>(idx % 2) * (cw + 8.0f),
             startY + static_cast<float>(idx / 2) * 25.0f, cw, 22.0f };
}

juce::Rectangle<float> getPinchTestBounds(int w, int h, int idx)
{
    const auto rp = getRightPanel(w, h);
    const float y = rp.getBottom() - 58.0f;
    const float bw = (rp.getWidth() - 24.0f - 18.0f) / 4.0f;
    return { rp.getX() + 12.0f + static_cast<float>(idx) * (bw + 6.0f), y, bw, 23.0f };
}

juce::Rectangle<float> getFaceTestBounds(int w, int h, int idx)
{
    const auto rp = getRightPanel(w, h);
    const float y = rp.getBottom() - 30.0f;
    const float bw = (rp.getWidth() - 24.0f - 24.0f) / 5.0f;
    return { rp.getX() + 12.0f + static_cast<float>(idx) * (bw + 6.0f), y, bw, 23.0f };
}

// =============================================================================
// Geometria Monitor Camera Full-View (Non Croppato!)
// =============================================================================
juce::Rectangle<float> getFullMonFrameBounds(int w, int h)
{
    const float marginX = 24.0f;
    const float topY = 52.0f;
    const float bottomBarH = 66.0f;
    return { marginX, topY, static_cast<float>(w) - marginX * 2.0f, std::max(240.0f, static_cast<float>(h) - topY - bottomBarH - 12.0f) };
}

juce::Rectangle<float> getFullMonLowLightBannerBounds(int w, int h)
{
    const auto fb = getFullMonFrameBounds(w, h);
    const float bw = std::min(560.0f, fb.getWidth() - 28.0f);
    return { fb.getCentreX() - bw * 0.5f, fb.getY() + 12.0f, bw, 36.0f };
}

juce::Rectangle<float> getLearnCustomGestureBounds(int w, int h)
{
    const auto rp = getRightPanel(w, h);
    const float ctrlY = getControlsStartY(w, h);
    return { rp.getRight() - 166.0f, ctrlY + 78.0f, 154.0f, 20.0f };
}

juce::Rectangle<float> getFullMonButtonBounds(int w, int h, int btnIdx)
{
    const float y = static_cast<float>(h) - 54.0f;
    const float totalW = std::min(1180.0f, static_cast<float>(w) - 32.0f);
    const float x0 = (static_cast<float>(w) - totalW) * 0.5f;
    const float gap = 10.0f;
    const float bw = (totalW - 7.0f * gap) / 8.0f;
    return { x0 + static_cast<float>(btnIdx) * (bw + gap), y, bw, 44.0f };
}
} // namespace

juce::Rectangle<float> getEyeCardConfigButtonBounds(const juce::Rectangle<float>& nodeBox)
{
    return { nodeBox.getRight() - 50.0f, nodeBox.getY() + 7.0f, 22.0f, 18.0f };
}

juce::Rectangle<float> getEyeCardViewToggleButtonBounds(const juce::Rectangle<float>& nodeBox)
{
    return { nodeBox.getRight() - 84.0f, nodeBox.getY() + 7.0f, 30.0f, 18.0f };
}

juce::Rectangle<float> getEyeCardFullMonitorButtonBounds(const juce::Rectangle<float>& nodeBox)
{
    return { nodeBox.getRight() - 94.0f, nodeBox.getY() + 153.0f, 82.0f, 19.0f };
}

void drawHandSkeleton(juce::Graphics& g, juce::Rectangle<float> bounds,
                      const mimo::HandTrackingState& state, bool overVideo,
                      bool handEnabledPrim, bool handEnabledSec,
                      bool trigsEnabledPrim, bool trigsEnabledSec)
{
    if (!overVideo)
    {
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.75f));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.30f));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    if (!state.hasHand && !state.hasSecondaryHand && state.extraHands.empty())
    {
        if (!overVideo)
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("Mostra mano DX o SX (Lock attivo)", bounds.reduced(6.0f).toNearestInt(), juce::Justification::centred);
        }
        return;
    }

    const float pad = overVideo ? 0.0f : std::min(12.0f, bounds.getHeight() * 0.10f);

    auto drawSingleHand = [&](const std::array<mimo::HandLandmark, 21>& lms,
                              float confidence,
                              const std::array<bool, 4>& pinchesAct,
                              bool isSecondary)
    {
        const bool handEnabled = isSecondary ? handEnabledSec : handEnabledPrim;
        const bool trigsEnabled = isSecondary ? trigsEnabledSec : trigsEnabledPrim;
        const float alphaMult = handEnabled ? 1.0f : 0.22f;

        std::array<juce::Point<float>, 21> pts;
        for (size_t i = 0; i < 21; ++i)
            pts[i] = mapNormPt(bounds, pad, lms[i].x, lms[i].y);

        const juce::Point<float> palmPt = (pts[0] + pts[9]) * 0.5f;
        const auto baseBoneColour = isSecondary ? MiMOLookAndFeel::crayonPeach : MiMOLookAndFeel::crayonCyan;
        const auto boneColour = baseBoneColour.withMultipliedAlpha(alphaMult);

        g.setColour(boneColour.withAlpha((overVideo ? 0.22f : 0.14f) * alphaMult));
        g.drawLine(bounds.getX() + 2.0f, palmPt.y, bounds.getRight() - 2.0f, palmPt.y, 1.0f);
        g.drawLine(palmPt.x, bounds.getY() + 2.0f, palmPt.x, bounds.getBottom() - 2.0f, 1.0f);

        static const int bones[21][2] = {
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 },
            { 0, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 },
            { 5, 9 }, { 9, 10 }, { 10, 11 }, { 11, 12 },
            { 9, 13 }, { 13, 14 }, { 14, 15 }, { 15, 16 },
            { 13, 17 }, { 17, 18 }, { 18, 19 }, { 19, 20 },
            { 0, 17 }
        };

        for (int b = 0; b < 21; ++b)
        {
            g.setColour(boneColour.withAlpha(overVideo ? 0.88f : 0.75f));
            g.drawLine(pts[static_cast<size_t>(bones[b][0])].x, pts[static_cast<size_t>(bones[b][0])].y,
                       pts[static_cast<size_t>(bones[b][1])].x, pts[static_cast<size_t>(bones[b][1])].y,
                       overVideo ? 2.1f : 1.7f);
        }

        for (size_t i = 0; i < 21; ++i)
        {
            const bool isTip = (i == 4 || i == 8 || i == 12 || i == 16 || i == 20);
            const float r = isTip ? 3.8f : 2.3f;
            g.setColour((isTip ? MiMOLookAndFeel::crayonOchre : boneColour).withMultipliedAlpha(alphaMult));
            g.fillEllipse(pts[i].x - r, pts[i].y - r, r * 2.0f, r * 2.0f);
        }

        static const int tipIdxs[4] = { 8, 12, 16, 20 };
        for (int p = 0; p < 4; ++p)
        {
            if (pinchesAct[static_cast<size_t>(p)] && trigsEnabled)
            {
                const auto tPt = pts[static_cast<size_t>(tipIdxs[p])];
                g.setColour(juce::Colour(0xFFFF7A18));
                g.drawLine(pts[4].x, pts[4].y, tPt.x, tPt.y, 2.2f);
                g.fillEllipse(tPt.x - 5.0f, tPt.y - 5.0f, 10.0f, 10.0f);
                g.setColour(juce::Colours::white);
                g.drawEllipse(tPt.x - 7.0f, tPt.y - 7.0f, 14.0f, 14.0f, 1.8f);
            }
        }

        const juce::String tag = (isSecondary ? "SX " : "DX ") + juce::String(juce::roundToInt(confidence * 100.0f)) + "%";
        const juce::Rectangle<float> chip(juce::jlimit(bounds.getX() + 2.0f, bounds.getRight() - 44.0f, pts[0].x - 20.0f),
                                          juce::jlimit(bounds.getY() + 2.0f, bounds.getBottom() - 15.0f, pts[0].y + 4.0f),
                                          42.0f, 13.0f);
        g.setColour(juce::Colour(0xCC16181D));
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(baseBoneColour);
        g.setFont(juce::Font(8.5f, juce::Font::bold));
        g.drawText(tag, chip.toNearestInt(), juce::Justification::centred);
    };

    if (state.hasHand)
        drawSingleHand(state.landmarks, state.dxConfidence, state.pinchActive, false);
    if (state.hasSecondaryHand)
        drawSingleHand(state.secondaryLandmarks, state.sxConfidence, state.secondaryPinchActive, true);

    for (size_t ei = 0; ei < state.extraHands.size(); ++ei)
    {
        const auto& eh = state.extraHands[ei];
        std::array<juce::Point<float>, 21> pts;
        for (size_t i = 0; i < 21; ++i)
            pts[i] = mapNormPt(bounds, pad, eh.landmarks[i].x, eh.landmarks[i].y);

        const auto exCol = (ei % 2 == 0) ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::crayonLilac;
        static const int bones[21][2] = {
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 },
            { 0, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 },
            { 5, 9 }, { 9, 10 }, { 10, 11 }, { 11, 12 },
            { 9, 13 }, { 13, 14 }, { 14, 15 }, { 15, 16 },
            { 13, 17 }, { 17, 18 }, { 18, 19 }, { 19, 20 },
            { 0, 17 }
        };
        g.setColour(exCol.withAlpha(overVideo ? 0.85f : 0.72f));
        for (int b = 0; b < 21; ++b)
        {
            g.drawLine(pts[static_cast<size_t>(bones[b][0])].x, pts[static_cast<size_t>(bones[b][0])].y,
                       pts[static_cast<size_t>(bones[b][1])].x, pts[static_cast<size_t>(bones[b][1])].y,
                       overVideo ? 1.9f : 1.5f);
        }
        for (size_t i = 0; i < 21; ++i)
        {
            const bool isTip = (i == 4 || i == 8 || i == 12 || i == 16 || i == 20);
            const float r = isTip ? 3.2f : 2.0f;
            g.fillEllipse(pts[i].x - r, pts[i].y - r, r * 2.0f, r * 2.0f);
        }

        const juce::String exSide = eh.handedness.equalsIgnoreCase("Left") ? "SX" : "DX";
        const juce::String tag = "P2+ " + exSide;
        const juce::Rectangle<float> chip(juce::jlimit(bounds.getX() + 2.0f, bounds.getRight() - 48.0f, pts[0].x - 22.0f),
                                          juce::jlimit(bounds.getY() + 2.0f, bounds.getBottom() - 15.0f, pts[0].y + 4.0f),
                                          46.0f, 13.0f);
        g.setColour(juce::Colour(0xCC16181D));
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(exCol);
        g.setFont(juce::Font(8.2f, juce::Font::bold));
        g.drawText(tag, chip.toNearestInt(), juce::Justification::centred);
    }
}

void drawFaceModuleOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                           const juce::String& moduleId,
                           const mimo::FaceTrackingState& face,
                           bool overVideo)
{
    if (!overVideo)
    {
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.75f));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.30f));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    if (!face.detected)
    {
        if (!overVideo)
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("Volto non rilevato - guarda la camera", bounds.reduced(6.0f).toNearestInt(), juce::Justification::centred);
        }
        return;
    }

    const float pad = overVideo ? 0.0f : std::min(10.0f, bounds.getHeight() * 0.08f);
    auto mapPts = [&](const auto& arr)
    {
        std::vector<juce::Point<float>> out;
        out.reserve(arr.size());
        for (const auto& pt : arr)
            out.push_back(mapNormPt(bounds, pad, pt.x, pt.y));
        return out;
    };

    if (moduleId == "hw-brows")
    {
        if (face.hasOverlay)
        {
            const auto dxPts = mapPts(face.browDxPts);
            const auto sxPts = mapPts(face.browSxPts);
            drawPointChain(g, dxPts, face.trigBrowDxRaise ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonCyan, 2.8f, false);
            drawPointChain(g, sxPts, face.trigBrowSxRaise ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonPeach, 2.8f, false);
            for (const auto& p : dxPts) { g.setColour(MiMOLookAndFeel::crayonCyan); g.fillEllipse(p.x - 2.3f, p.y - 2.3f, 4.6f, 4.6f); }
            for (const auto& p : sxPts) { g.setColour(MiMOLookAndFeel::crayonPeach); g.fillEllipse(p.x - 2.3f, p.y - 2.3f, 4.6f, 4.6f); }
        }
        const float barW = 52.0f;
        const float barY = bounds.getBottom() - 13.0f;
        g.setColour(juce::Colour(0xBB16181D));
        g.fillRoundedRectangle(bounds.getX() + 4.0f, barY - 2.0f, barW + 24.0f, 11.0f, 3.0f);
        g.fillRoundedRectangle(bounds.getRight() - barW - 28.0f, barY - 2.0f, barW + 24.0f, 11.0f, 3.0f);
        g.setColour(MiMOLookAndFeel::crayonCyan);
        g.fillRect(bounds.getX() + 26.0f, barY + 1.0f, barW * juce::jlimit(0.0f, 1.0f, face.browDxLift), 5.0f);
        g.setColour(MiMOLookAndFeel::crayonPeach);
        g.fillRect(bounds.getRight() - barW - 6.0f, barY + 1.0f, barW * juce::jlimit(0.0f, 1.0f, face.browSxLift), 5.0f);
        g.setFont(juce::Font(8.0f, juce::Font::bold));
        g.setColour(juce::Colours::white);
        g.drawText("DX", static_cast<int>(bounds.getX() + 6), static_cast<int>(barY - 2), 18, 11, juce::Justification::centredLeft);
        g.drawText("SX", static_cast<int>(bounds.getRight() - barW - 26), static_cast<int>(barY - 2), 18, 11, juce::Justification::centredLeft);
    }
    else if (moduleId == "hw-eyes")
    {
        if (face.hasOverlay)
        {
            const auto dxEye = mapPts(face.eyeDxPts);
            const auto sxEye = mapPts(face.eyeSxPts);
            const auto dxCol = face.trigEyeDxBlink ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonCyan;
            const auto sxCol = face.trigEyeSxBlink ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonPeach;
            drawPointChain(g, dxEye, dxCol, 2.0f, true);
            drawPointChain(g, sxEye, sxCol, 2.0f, true);

            const auto irisD = mapNormPt(bounds, pad, face.irisDx.x, face.irisDx.y);
            const auto irisS = mapNormPt(bounds, pad, face.irisSx.x, face.irisSx.y);
            g.setColour(dxCol);
            g.fillEllipse(irisD.x - 3.6f, irisD.y - 3.6f, 7.2f, 7.2f);
            g.setColour(sxCol);
            g.fillEllipse(irisS.x - 3.6f, irisS.y - 3.6f, 7.2f, 7.2f);
        }
        if (!overVideo)
        {
            g.setColour(juce::Colour(0xBB16181D));
            g.fillRoundedRectangle(bounds.getX() + 4.0f, bounds.getBottom() - 15.0f, bounds.getWidth() - 8.0f, 13.0f, 3.0f);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.setColour(juce::Colours::white);
            g.drawText("DX " + juce::String(juce::roundToInt(face.eyeDxOpen * 100.0f)) + "%  |  SX " +
                       juce::String(juce::roundToInt(face.eyeSxOpen * 100.0f)) + "%  |  Gaze " +
                       juce::String(face.gazeX, 2),
                       bounds.reduced(6.0f, 2.0f).removeFromBottom(13).toNearestInt(), juce::Justification::centred);
        }
    }
    else if (moduleId == "hw-smile")
    {
        if (face.hasOverlay)
        {
            const auto mouth = mapPts(face.mouthPts);
            const auto smileCol = face.trigSmileSnap ? juce::Colour(0xFFFF7A18) : MiMOLookAndFeel::crayonPeach;
            drawPointChain(g, mouth, smileCol, 2.3f, true);
            for (size_t i = 0; i < mouth.size(); ++i)
            {
                const bool corner = (i == 0 || i == 4);
                g.setColour(corner ? MiMOLookAndFeel::crayonCherry : smileCol);
                g.fillEllipse(mouth[i].x - (corner ? 3.5f : 2.0f), mouth[i].y - (corner ? 3.5f : 2.0f),
                              corner ? 7.0f : 4.0f, corner ? 7.0f : 4.0f);
            }
        }
        if (!overVideo)
        {
            const float pct = juce::jlimit(0.0f, 1.0f, face.smileAmount);
            g.setColour(juce::Colour(0xBB16181D));
            g.fillRoundedRectangle(bounds.getX() + 4.0f, bounds.getBottom() - 15.0f, bounds.getWidth() - 8.0f, 13.0f, 3.0f);
            g.setColour(MiMOLookAndFeel::crayonPeach);
            g.fillRoundedRectangle(bounds.getX() + 8.0f, bounds.getBottom() - 12.0f, (bounds.getWidth() - 16.0f) * pct, 7.0f, 3.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText("Sorriso " + juce::String(juce::roundToInt(pct * 100.0f)) + "%",
                       bounds.reduced(6.0f, 2.0f).removeFromBottom(13).toNearestInt(), juce::Justification::centred);
        }
    }
    else if (moduleId == "hw-mustache")
    {
        if (face.hasOverlay)
        {
            const auto must = mapPts(face.mustachePts);
            const auto subPt = mapNormPt(bounds, pad, face.subnasale.x, face.subnasale.y);
            const auto bCol = (face.trigBaffiTwitch || face.trigBaffiDxSnap || face.trigBaffiSxSnap)
                                  ? juce::Colour(0xFFFF7A18)
                                  : MiMOLookAndFeel::crayonOchre;

            if (must.size() >= 9)
            {
                const float curlBoost = face.baffiCurl * 6.0f;
                const juce::Point<float> centerPt = (must[4] + subPt) * 0.5f;
                const juce::Point<float> leftTip  { must[0].x - 6.0f, must[0].y - face.baffiDx * 8.0f - curlBoost };
                const juce::Point<float> rightTip { must[8].x + 6.0f, must[8].y - face.baffiSx * 8.0f - curlBoost };

                juce::Path mustachePath;
                mustachePath.startNewSubPath(leftTip);
                mustachePath.quadraticTo(must[2].x, must[2].y + 4.0f, centerPt.x, centerPt.y + 1.5f);
                mustachePath.quadraticTo(must[6].x, must[6].y + 4.0f, rightTip.x, rightTip.y);
                mustachePath.quadraticTo(must[6].x, must[6].y - 5.0f - face.baffiSx * 5.0f, centerPt.x, centerPt.y - 4.0f);
                mustachePath.quadraticTo(must[2].x, must[2].y - 5.0f - face.baffiDx * 5.0f, leftTip.x, leftTip.y);
                mustachePath.closeSubPath();

                g.setColour(bCol.withAlpha(0.85f));
                g.fillPath(mustachePath);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.strokePath(mustachePath, juce::PathStrokeType(1.6f));
            }
            else
            {
                drawPointChain(g, must, bCol, 3.0f, false);
            }
        }
    }
}

void drawBodySkeletonOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                             const mimo::BodyTrackingState& body,
                             bool overVideo)
{
    if (!overVideo)
    {
        g.setColour(MiMOLookAndFeel::paperCard.withAlpha(0.75f));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.30f));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    if (!body.detected && body.extraPoses.empty())
    {
        if (!overVideo)
        {
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            g.drawText("Corpo non rilevato - allontanati o usa ESPANDI FULL",
                       bounds.reduced(6.0f).toNearestInt(), juce::Justification::centred, true);
        }
        return;
    }

    const float pad = overVideo ? 0.0f : std::min(12.0f, bounds.getHeight() * 0.08f);
    if (body.detected)
    {
        std::array<juce::Point<float>, 17> pts;
        for (size_t i = 0; i < 17; ++i)
            pts[i] = mapNormPt(bounds, pad, body.joints[i].x, body.joints[i].y);

        // Torso centrale (spalle 1,2 <-> fianchi 7,8)
        if (body.jointVis[1] > 0.25f && body.jointVis[2] > 0.25f && body.jointVis[7] > 0.25f && body.jointVis[8] > 0.25f)
        {
            juce::Path torso;
            torso.startNewSubPath(pts[1]);
            torso.lineTo(pts[2]);
            torso.lineTo(pts[8]);
            torso.lineTo(pts[7]);
            torso.closeSubPath();
            g.setColour(MiMOLookAndFeel::crayonMint.withAlpha(overVideo ? 0.20f : 0.28f));
            g.fillPath(torso);
            g.setColour(MiMOLookAndFeel::crayonMint.withAlpha(0.85f));
            g.strokePath(torso, juce::PathStrokeType(1.8f));
        }

        auto drawLimbSeg = [&](size_t a, size_t b, juce::Colour col)
        {
            const float minV = std::min(body.jointVis[a], body.jointVis[b]);
            if (minV < 0.25f)
                return;
            const float alpha = juce::jlimit(0.30f, 0.95f, minV);
            g.setColour(col.withAlpha(alpha));
            g.drawLine(pts[a].x, pts[a].y, pts[b].x, pts[b].y, overVideo ? 2.6f : 2.1f);
        };

        // Arti DX (Ciano)
        drawLimbSeg(1, 3, MiMOLookAndFeel::crayonCyan);
        drawLimbSeg(3, 5, MiMOLookAndFeel::crayonCyan);
        drawLimbSeg(7, 9, MiMOLookAndFeel::crayonCyan);
        drawLimbSeg(9, 11, MiMOLookAndFeel::crayonCyan);
        drawLimbSeg(11, 13, MiMOLookAndFeel::crayonCyan);

        // Arti SX (Pesca)
        drawLimbSeg(2, 4, MiMOLookAndFeel::crayonPeach);
        drawLimbSeg(4, 6, MiMOLookAndFeel::crayonPeach);
        drawLimbSeg(8, 10, MiMOLookAndFeel::crayonPeach);
        drawLimbSeg(10, 12, MiMOLookAndFeel::crayonPeach);
        drawLimbSeg(12, 14, MiMOLookAndFeel::crayonPeach);

        // Testa / Naso
        if (body.jointVis[0] > 0.30f)
        {
            const float shSpan = std::max(14.0f, pts[1].getDistanceFrom(pts[2]));
            const float hr = juce::jlimit(6.0f, 26.0f, shSpan * 0.26f);
            g.setColour(MiMOLookAndFeel::crayonOchre.withAlpha(0.85f));
            g.drawEllipse(pts[0].x - hr, pts[0].y - hr, hr * 2.0f, hr * 2.0f, 1.8f);
        }

        for (size_t i = 1; i < 15; ++i)
        {
            if (body.jointVis[i] < 0.25f)
                continue;
            const bool isDx = (i % 2 == 1);
            const bool isExtremity = (i == 5 || i == 6 || i == 11 || i == 12);
            const float r = isExtremity ? 4.4f : 3.0f;
            g.setColour(isDx ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::crayonPeach);
            g.fillEllipse(pts[i].x - r, pts[i].y - r, r * 2.0f, r * 2.0f);
        }
    }

    // Persone extra (P2, P3) in viola/ocra per tracking multi-persona
    for (size_t pi = 0; pi < body.extraPoses.size(); ++pi)
    {
        const auto& ep = body.extraPoses[pi];
        std::array<juce::Point<float>, 17> epts;
        for (size_t i = 0; i < 17; ++i)
            epts[i] = mapNormPt(bounds, pad, ep.joints[i].x, ep.joints[i].y);

        const auto pCol = (pi == 0) ? MiMOLookAndFeel::crayonLilac : MiMOLookAndFeel::crayonOchre;
        if (ep.jointVis[1] > 0.22f && ep.jointVis[2] > 0.22f && ep.jointVis[7] > 0.22f && ep.jointVis[8] > 0.22f)
        {
            juce::Path t2;
            t2.startNewSubPath(epts[1]); t2.lineTo(epts[2]); t2.lineTo(epts[8]); t2.lineTo(epts[7]); t2.closeSubPath();
            g.setColour(pCol.withAlpha(0.22f));
            g.fillPath(t2);
            g.setColour(pCol.withAlpha(0.82f));
            g.strokePath(t2, juce::PathStrokeType(1.6f));
        }

        static const int eLimbs[10][2] = {
            { 1, 3 }, { 3, 5 }, { 7, 9 }, { 9, 11 }, { 11, 13 },
            { 2, 4 }, { 4, 6 }, { 8, 10 }, { 10, 12 }, { 12, 14 }
        };
        for (const auto& seg : eLimbs)
        {
            const float v = std::min(ep.jointVis[static_cast<size_t>(seg[0])], ep.jointVis[static_cast<size_t>(seg[1])]);
            if (v < 0.22f)
                continue;
            g.setColour(pCol.withAlpha(juce::jlimit(0.32f, 0.90f, v)));
            g.drawLine(epts[static_cast<size_t>(seg[0])].x, epts[static_cast<size_t>(seg[0])].y,
                       epts[static_cast<size_t>(seg[1])].x, epts[static_cast<size_t>(seg[1])].y,
                       overVideo ? 2.2f : 1.8f);
        }

        if (ep.jointVis[0] > 0.25f)
        {
            const float shSpan = std::max(12.0f, epts[1].getDistanceFrom(epts[2]));
            const float hr = juce::jlimit(5.5f, 22.0f, shSpan * 0.24f);
            g.setColour(pCol.withAlpha(0.90f));
            g.drawEllipse(epts[0].x - hr, epts[0].y - hr, hr * 2.0f, hr * 2.0f, 1.6f);

            const juce::Rectangle<float> pChip(juce::jlimit(bounds.getX() + 2.0f, bounds.getRight() - 28.0f, epts[0].x - 13.0f),
                                               juce::jlimit(bounds.getY() + 2.0f, bounds.getBottom() - 15.0f, epts[0].y - hr - 15.0f),
                                               26.0f, 12.0f);
            g.setColour(juce::Colour(0xCC16181D));
            g.fillRoundedRectangle(pChip, 3.0f);
            g.setColour(pCol);
            g.setFont(juce::Font(8.2f, juce::Font::bold));
            g.drawText("P" + juce::String(pi + 2), pChip.toNearestInt(), juce::Justification::centred);
        }
    }

    if (!overVideo)
    {
        g.setColour(juce::Colour(0xBB16181D));
        g.fillRoundedRectangle(bounds.getX() + 4.0f, bounds.getBottom() - 15.0f, bounds.getWidth() - 8.0f, 13.0f, 3.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(8.2f, juce::Font::bold));
        const int peopleN = (body.detected ? 1 : 0) + static_cast<int>(body.extraPoses.size());
        g.drawText("Persone: " + juce::String(peopleN)
                   + "  |  Br.DX " + juce::String(juce::roundToInt(body.armDxRaise * 100.0f)) + "%"
                   + "  |  Br.SX " + juce::String(juce::roundToInt(body.armSxRaise * 100.0f)) + "%",
                   bounds.reduced(6.0f, 2.0f).removeFromBottom(13).toNearestInt(), juce::Justification::centred);
    }
}

void drawSocialTouchOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                            const mimo::GestureTrackingState& gs,
                            bool overVideo)
{
    if (gs.touchLinks.empty())
        return;

    const float pad = overVideo ? 0.0f : std::min(12.0f, bounds.getHeight() * 0.08f);
    for (const auto& tl : gs.touchLinks)
    {
        const auto p1 = mapNormPt(bounds, pad, tl.x1, tl.y1);
        const auto p2 = mapNormPt(bounds, pad, tl.x2, tl.y2);
        const auto mid = (p1 + p2) * 0.5f;

        juce::Colour linkCol = juce::Colour(0xFFFF7A18);
        juce::String tag = "TOCCO";
        if (tl.kind == "high5")      { linkCol = juce::Colour(0xFFFFB703); tag = "5!"; }
        else if (tl.kind == "fist")  { linkCol = juce::Colour(0xFFFF4D6D); tag = "BUMP"; }
        else if (tl.kind == "hug")   { linkCol = MiMOLookAndFeel::crayonLilac; tag = "HUG"; }
        else if (tl.kind == "tap")   { linkCol = MiMOLookAndFeel::crayonCyan;  tag = "SPALLA"; }
        else if (tl.kind == "head")  { linkCol = MiMOLookAndFeel::crayonMint;  tag = "TESTA"; }

        g.setColour(linkCol.withAlpha(0.36f));
        g.drawLine(p1.x, p1.y, p2.x, p2.y, 7.0f);
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.drawLine(p1.x, p1.y, p2.x, p2.y, 2.2f);

        g.setColour(linkCol.withAlpha(0.42f));
        g.fillEllipse(mid.x - 11.0f, mid.y - 11.0f, 22.0f, 22.0f);
        g.setColour(juce::Colours::white);
        g.drawEllipse(mid.x - 9.0f, mid.y - 9.0f, 18.0f, 18.0f, 1.8f);

        const juce::Rectangle<float> chip(juce::jlimit(bounds.getX() + 2.0f, bounds.getRight() - 44.0f, mid.x - 21.0f),
                                          juce::jlimit(bounds.getY() + 2.0f, bounds.getBottom() - 16.0f, mid.y - 24.0f),
                                          42.0f, 13.0f);
        g.setColour(juce::Colour(0xE016181D));
        g.fillRoundedRectangle(chip, 3.5f);
        g.setColour(linkCol);
        g.setFont(juce::Font(8.2f, juce::Font::bold));
        g.drawText(tag, chip.toNearestInt(), juce::Justification::centred);
    }
}

void paintCanvasDropdowns(juce::Graphics& g, MainComponent& comp)
{
    if (comp.micDropdownOpen)
    {
        const auto mOpts = comp.getMicDropdownOptions();
        for (const auto& n : comp.nodes)
        {
            if (n.isIntegratedMic || n.id == "hw-mic")
            {
                const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);
                const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
                const auto scrTopLeft = comp.worldToScreen(devRow.getBottomLeft());
                const float itemH = 22.0f;
                const float popW = devRow.getWidth() * comp.canvasZoom;
                const float popH = static_cast<float>(std::min(5, mOpts.size())) * itemH * comp.canvasZoom + 4.0f;
                const juce::Rectangle<float> popRect(scrTopLeft.x, scrTopLeft.y + 2.0f, popW, popH);
                MiMOLookAndFeel::drawSketchBox(g, popRect, 901, MiMOLookAndFeel::paperCard, 0.98f, MiMOLookAndFeel::fountainInk, 1.5f);
                for (int i = 0; i < std::min(5, mOpts.size()); ++i)
                {
                    const juce::Rectangle<float> ir(popRect.getX() + 2.0f, popRect.getY() + 2.0f + static_cast<float>(i) * itemH * comp.canvasZoom,
                                                    popW - 4.0f, itemH * comp.canvasZoom - 1.0f);
                    const bool isCur = (i == comp.micDeviceIndex.load());
                    if (isCur)
                    {
                        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.35f));
                        g.fillRoundedRectangle(ir, 3.0f);
                    }
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(10.0f * comp.canvasZoom, isCur ? juce::Font::bold : juce::Font::plain));
                    g.drawText(mOpts[i], ir.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
                }
                break;
            }
        }
    }

    if (comp.camDropdownOpen)
    {
        const auto items = comp.getVideoSourceItems();
        for (const auto& n : comp.nodes)
        {
            if (n.isAnyVisionNode())
            {
                const juce::Rectangle<float> box(n.pos.x, n.pos.y, n.size.x, n.size.y);
                const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
                const auto scrTopLeft = comp.worldToScreen(devRow.getBottomLeft());
                const float itemH = 22.0f;
                const int rows = std::min(6, static_cast<int>(items.size()));
                const float popW = devRow.getWidth() * comp.canvasZoom;
                const float popH = static_cast<float>(rows) * itemH * comp.canvasZoom + 4.0f;
                const juce::Rectangle<float> popRect(scrTopLeft.x, scrTopLeft.y + 2.0f, popW, popH);
                MiMOLookAndFeel::drawSketchBox(g, popRect, 902, MiMOLookAndFeel::paperCard, 0.98f, MiMOLookAndFeel::fountainInk, 1.5f);
                for (int i = 0; i < rows; ++i)
                {
                    const auto& it = items[static_cast<size_t>(i)];
                    const juce::Rectangle<float> ir(popRect.getX() + 2.0f, popRect.getY() + 2.0f + static_cast<float>(i) * itemH * comp.canvasZoom,
                                                    popW - 4.0f, itemH * comp.canvasZoom - 1.0f);
                    const bool isCur = (i == 0 && comp.preferredCameraName.isEmpty()) ||
                                       (i > 0 && comp.preferredCameraName.equalsIgnoreCase(it.deviceName));
                    if (isCur)
                    {
                        g.setColour((it.isVirtualOrPhone ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonCyan).withAlpha(0.38f));
                        g.fillRoundedRectangle(ir, 3.0f);
                    }
                    g.setColour(MiMOLookAndFeel::fountainInk);
                    g.setFont(juce::Font(10.0f * comp.canvasZoom, isCur ? juce::Font::bold : juce::Font::plain));
                    g.drawText(it.label, ir.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
                }
                break;
            }
        }
    }
}

void syncEyeNodeOutputsWithDetailSettings(CanvasNode& eyeNode,
                                          int detail, int filter,
                                          bool pos3D, bool fistTilt,
                                          bool fingerFlex, bool pinchTrig)
{
    if (!eyeNode.isHandVisionNode())
        return;

    if (eyeNode.outputGroups.size() != 8)
        eyeNode.outputGroups = CanvasGraphEditor::buildVisionOutputGroups("hw-eye");

    for (auto& grp : eyeNode.outputGroups)
    {
        if (grp.id == "eye_dx")
            grp.isEnabled = (filter != 2);
        else if (grp.id == "eye_sx")
            grp.isEnabled = (filter != 1);
        else if (grp.id == "eye_dx_palm" || grp.id == "eye_sx_palm")
            grp.isExpanded = (pos3D || fistTilt);
        else if (grp.id == "eye_dx_fingers" || grp.id == "eye_sx_fingers")
            grp.isExpanded = fingerFlex && (detail >= 1);
        else if (grp.id == "eye_dx_pinches" || grp.id == "eye_sx_pinches")
            grp.isExpanded = pinchTrig && (detail >= 1);
    }

    eyeNode.size.y = CanvasGeometry::getNodeCalculatedHeight(eyeNode);
}

void drawModernFlatEyeModal(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.eyeDrawerOpen)
        return;

    const int w = comp.getWidth();
    const int h = comp.getHeight();

    g.setColour(juce::Colours::black.withAlpha(0.54f));
    g.fillRect(0, 0, w, h);

    const auto mb = getModalBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, mb, 680, MiMOLookAndFeel::paperBg, 0.98f, MiMOLookAndFeel::fountainInk, 2.2f);

    // Header + Tab Switch
    g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.18f));
    g.fillRoundedRectangle(mb.getX() + 4.0f, mb.getY() + 4.0f, mb.getWidth() - 8.0f, 44.0f, 8.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(16.5f, juce::Font::bold));
    g.drawText("MiMO Vision Studio - Mani, Volto, Corpo & Spazio",
               static_cast<int>(mb.getX() + 18), static_cast<int>(mb.getY() + 6),
               static_cast<int>(mb.getWidth() - 468), 22, juce::Justification::centredLeft, true);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText("Webcam PC, Reincubate Camo, Windows Phone Link -> MediaPipe AI + Optical Flow a bassissima latenza",
               static_cast<int>(mb.getX() + 18), static_cast<int>(mb.getY() + 27),
               static_cast<int>(mb.getWidth() - 468), 16, juce::Justification::centredLeft, true);

    static const char* tabLabels[3] = { "Setup & Camera", "Gesture & Categorie", "Luce & Crowd" };
    for (int t = 0; t < 3; ++t)
    {
        const auto tb = getModalTabBounds(w, h, t);
        const bool sel = (comp.eyeModalTab == t);
        MiMOLookAndFeel::drawSketchBox(g, tb, 675 + t, sel ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       sel ? 0.72f : 0.40f, juce::Colours::transparentBlack, sel ? 1.5f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(tabLabels[t], tb.toNearestInt(), juce::Justification::centred);
    }

    const auto closeBox = getModalCloseBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, closeBox, 681, MiMOLookAndFeel::crayonCherry, 0.25f, MiMOLookAndFeel::crayonCherry, 1.4f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("X", closeBox.toNearestInt(), juce::Justification::centred);

    // Left panel: camera source, FOV, latency & diagnostics
    const auto lp = getLeftPanel(w, h);
    MiMOLookAndFeel::drawSketchBox(g, lp, 682, MiMOLookAndFeel::paperCard, 0.92f, juce::Colours::transparentBlack, 1.3f);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("SORGENTE VIDEO", static_cast<int>(lp.getX() + 10), static_cast<int>(lp.getY() + 8),
               185, 20, juce::Justification::centredLeft);

    const auto refreshBox = getRefreshCamBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, refreshBox, 683, MiMOLookAndFeel::crayonCyan, 0.28f, juce::Colours::transparentBlack, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("Aggiorna", refreshBox.toNearestInt(), juce::Justification::centred);

    const auto items = comp.getVideoSourceItems();
    const int curIdx = comp.cameraDeviceIndex.load();
    const int maxRows = std::min(6, static_cast<int>(items.size()));
    for (int i = 0; i < maxRows; ++i)
    {
        const auto& it = items[static_cast<size_t>(i)];
        const auto optBox = getCameraOptionBounds(w, h, i);
        const bool isSel = (i == 0)
            ? comp.preferredCameraName.isEmpty()
            : (comp.preferredCameraName.equalsIgnoreCase(it.deviceName) ||
               (comp.preferredCameraName.isEmpty() && curIdx == it.pcDeviceIdx));

        const auto selCol = it.isVirtualOrPhone ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonCyan;
        MiMOLookAndFeel::drawSketchBox(g, optBox, 684 + i,
                                       isSel ? selCol : MiMOLookAndFeel::paperBg,
                                       isSel ? 0.72f : 0.45f,
                                       juce::Colours::transparentBlack,
                                       isSel ? 1.8f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.6f, isSel ? juce::Font::bold : juce::Font::plain));
        g.drawText(it.label, optBox.reduced(7.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("INQUADRATURA (ZERO CROP):", static_cast<int>(lp.getX() + 10), static_cast<int>(lp.getY() + 183),
               static_cast<int>(lp.getWidth() - 20), 16, juce::Justification::centredLeft);
    static const char* fovLbls[4] = { "Auto", "4:3 Alta", "16:9", "Vert." };
    for (int fi = 0; fi < 4; ++fi)
    {
        const auto fb = getFovModeBounds(w, h, fi);
        const bool sel = (comp.cameraFovMode == fi);
        MiMOLookAndFeel::drawSketchBox(g, fb, 690 + fi, sel ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       sel ? 0.72f : 0.42f, juce::Colours::transparentBlack, sel ? 1.4f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(fovLbls[fi], fb.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("REATTIVITA' MOTORE AI:", static_cast<int>(lp.getX() + 10), static_cast<int>(lp.getY() + 227),
               static_cast<int>(lp.getWidth() - 20), 16, juce::Justification::centredLeft);
    static const char* speedLbls[2] = { "Ultra-Rapida 480p", "Dettaglio 640p" };
    for (int si = 0; si < 2; ++si)
    {
        const auto sb = getFastResBounds(w, h, si);
        const bool sel = (si == 0) ? comp.visionFastRes : !comp.visionFastRes;
        MiMOLookAndFeel::drawSketchBox(g, sb, 694 + si, sel ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       sel ? 0.68f : 0.42f, juce::Colours::transparentBlack, sel ? 1.4f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(speedLbls[si], sb.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("MOTORE AI:", static_cast<int>(lp.getX() + 10), static_cast<int>(lp.getY() + 271),
               static_cast<int>(lp.getWidth() - 20), 15, juce::Justification::centredLeft);
    const juce::Rectangle<float> engineBadge(lp.getX() + 10.0f, lp.getY() + 289.0f, lp.getWidth() - 20.0f, 36.0f);
    MiMOLookAndFeel::drawSketchBox(g, engineBadge, 696, MiMOLookAndFeel::crayonMint, 0.52f,
                                   MiMOLookAndFeel::crayonMint, 1.3f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.8f, juce::Font::bold));
    g.drawText("MediaPipe High-Speed 3D",
               juce::Rectangle<int>(static_cast<int>(engineBadge.getX() + 6), static_cast<int>(engineBadge.getY() + 3),
                                    static_cast<int>(engineBadge.getWidth() - 12), 16),
               juce::Justification::centred, true);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(7.8f, juce::Font::plain));
    g.drawText("Zero-GPU Lag | Crop Mani 224px | Auto-Exposure Safe",
               juce::Rectangle<int>(static_cast<int>(engineBadge.getX() + 6), static_cast<int>(engineBadge.getY() + 18),
                                    static_cast<int>(engineBadge.getWidth() - 12), 14),
               juce::Justification::centred, true);

    // Hardware + AI Worker diagnostics box
    const juce::Rectangle<float> diagBox(lp.getX() + 10.0f, lp.getBottom() - 130.0f, lp.getWidth() - 20.0f, 88.0f);
    const auto camHw = static_cast<HwState>(comp.cameraState.load());
    const auto wrkSt = (comp.eyeServer != nullptr) ? comp.eyeServer->getWorkerState() : mimo::MiMOEyeServer::WorkerState::Idle;
    const bool hasErr = (camHw == HwState::Error || wrkSt == mimo::MiMOEyeServer::WorkerState::Error);
    MiMOLookAndFeel::drawSketchBox(g, diagBox, 692,
                                   hasErr ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage,
                                   hasErr ? 0.16f : 0.14f,
                                   hasErr ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.4f, juce::Font::bold));
    g.drawText("Cam: " + comp.getCameraStatusText(),
               static_cast<int>(diagBox.getX() + 7), static_cast<int>(diagBox.getY() + 5),
               static_cast<int>(diagBox.getWidth() - 14), 16, juce::Justification::centredLeft, true);

    const float infMs = (comp.eyeServer != nullptr) ? comp.eyeServer->getInferenceMs() : 0.0f;
    juce::String wrkText = (comp.eyeServer != nullptr) ? comp.eyeServer->getWorkerStatusText() : "Server AI non avviato";
    if (infMs > 0.1f)
        wrkText << " (" << juce::String(infMs, 1) << " ms)";
    g.setColour(wrkSt == mimo::MiMOEyeServer::WorkerState::Error ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.8f, juce::Font::plain));
    g.drawFittedText("AI: " + wrkText,
                     juce::Rectangle<int>(static_cast<int>(diagBox.getX() + 7), static_cast<int>(diagBox.getY() + 23),
                                          static_cast<int>(diagBox.getWidth() - 14), 32),
                     juce::Justification::topLeft, 2);

    const bool handsRdy = (comp.eyeServer != nullptr && comp.eyeServer->isHandsModelReady());
    const bool faceRdy  = (comp.eyeServer != nullptr && comp.eyeServer->isFaceModelReady());
    const bool poseRdy  = (comp.eyeServer != nullptr && comp.eyeServer->isPoseModelReady());
    const bool bgLoadingRest = (wrkSt == mimo::MiMOEyeServer::WorkerState::Ready && handsRdy);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(8.2f, juce::Font::bold));
    g.drawText("M:" + juce::String(handsRdy ? "OK" : (wrkSt == mimo::MiMOEyeServer::WorkerState::Starting ? "..." : "OFF"))
               + " V:" + juce::String(faceRdy ? "OK" : (bgLoadingRest ? "..." : "OFF"))
               + " C:" + juce::String(poseRdy ? "OK" : (bgLoadingRest ? "..." : "OFF")),
               static_cast<int>(diagBox.getX() + 7), static_cast<int>(diagBox.getBottom() - 22),
               static_cast<int>(diagBox.getWidth() - 94), 16, juce::Justification::centredLeft, true);

    const auto restartBtn = getRestartWorkerBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, restartBtn, 693, MiMOLookAndFeel::crayonOchre, 0.40f, juce::Colours::transparentBlack, 1.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.8f, juce::Font::bold));
    g.drawText("Riavvia AI", restartBtn.toNearestInt(), juce::Justification::centred);

    const auto viewBtn = getViewToggleBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, viewBtn, 694,
                                   comp.eyeShowVideo ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                   comp.eyeShowVideo ? 0.55f : 0.45f, juce::Colours::transparentBlack, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.2f, juce::Font::bold));
    g.drawText(comp.eyeShowVideo ? "Video + AI" : "Solo Vett.", viewBtn.toNearestInt(), juce::Justification::centred);

    const auto mirrorBtn = getMirrorToggleBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, mirrorBtn, 695,
                                   comp.cameraMirror ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                   comp.cameraMirror ? 0.55f : 0.45f, juce::Colours::transparentBlack, 1.1f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.2f, juce::Font::bold));
    g.drawText(comp.cameraMirror ? "Specchio ON" : "Specchio OFF", mirrorBtn.toNearestInt(), juce::Justification::centred);

    // Right panel
    const auto rp = getRightPanel(w, h);
    MiMOLookAndFeel::drawSketchBox(g, rp, 696, MiMOLookAndFeel::paperCard, 0.92f, juce::Colours::transparentBlack, 1.3f);

    const juce::Rectangle<float> statusRow(rp.getX() + 12.0f, rp.getY() + 8.0f, rp.getWidth() - 164.0f, 22.0f);
    const bool anyHand = comp.latestEyeState.hasHand || comp.latestEyeState.hasSecondaryHand;
    const bool hasFace = comp.latestFaceState.detected;
    const bool hasBody = comp.latestBodyState.detected;
    const float fps = (comp.eyeServer != nullptr) ? static_cast<float>(comp.eyeServer->getClientFps()) : 0.0f;
    const float capFps = comp.cameraCaptureFps.load(std::memory_order_relaxed);
    juce::String fmtTag;
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        fmtTag = comp.cameraCaptureFormatDesc;
    }
    MiMOLookAndFeel::drawSketchBox(g, statusRow, 697,
                                   (anyHand || hasFace || hasBody) ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonOchre,
                                   0.24f, juce::Colours::transparentBlack, 1.1f);
    juce::String stLine;
    stLine << "DX:" << (comp.latestEyeState.hasHand ? juce::String(juce::roundToInt(comp.latestEyeState.dxConfidence * 100.0f)) + "%" : "--")
           << " SX:" << (comp.latestEyeState.hasSecondaryHand ? juce::String(juce::roundToInt(comp.latestEyeState.sxConfidence * 100.0f)) + "%" : "--")
           << " | AI:" << juce::String(juce::roundToInt(fps)) << "fps"
           << (capFps > 0.5f ? (" Cam:" + juce::String(juce::roundToInt(capFps)) + "fps") : juce::String())
           << (fmtTag.isNotEmpty() ? (" [" + fmtTag.upToFirstOccurrenceOf(" ", false, false) + "]") : juce::String())
           << (comp.eyeSpatialZoneMode ? " | ZONE" : " | LOCK");
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(stLine, statusRow.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);

    const auto fullBtn = getExpandFullBtnBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, fullBtn, 699, MiMOLookAndFeel::crayonCyan, 0.52f, MiMOLookAndFeel::crayonCyan, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.4f, juce::Font::bold));
    g.drawText("ESPANDI FULL", fullBtn.toNearestInt(), juce::Justification::centred);

    if (comp.eyeModalTab == 1)
    {
        std::vector<MiMOEyeDrawerAccess::GestureQuickAddSlot> quickAdds;
        std::vector<MiMOEyeDrawerAccess::GestureCatActionSlot> catActions;
        std::vector<MiMOEyeDrawerAccess::GestureChipSlot> itemChips;
        MiMOEyeDrawerAccess::buildGestureManagerLayout(comp, rp, quickAdds, catActions, itemChips);

        for (size_t qi = 0; qi < quickAdds.size(); ++qi)
        {
            const auto& qa = quickAdds[qi];
            const bool exists = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                            [&](const CanvasNode& n) { return n.id == qa.nodeId; });
            const bool isCur = (qa.nodeId == MiMOEyeDrawerAccess::activeGestTabModuleId());
            MiMOLookAndFeel::drawSketchBox(g, qa.bounds, 750 + static_cast<int>(qi), qa.colour,
                                           isCur ? 0.78f : (exists ? 0.45f : 0.22f),
                                           isCur ? MiMOLookAndFeel::fountainInk : juce::Colours::transparentBlack,
                                           isCur ? 1.8f : 1.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.4f, (isCur || exists) ? juce::Font::bold : juce::Font::plain));
            g.drawText(juce::String(exists ? "[OK] " : "+ ") + qa.label,
                       qa.bounds.toNearestInt(), juce::Justification::centred, true);
        }

        float cy = rp.getY() + 72.0f;
        const float maxBottom = rp.getBottom() - 12.0f;
        bool anyDrawn = false;
        const juce::int64 nowMs = juce::Time::currentTimeMillis();
        const auto& specs = mimo::MiMOEyeServer::getGestureTriggerSpecs();

        for (const auto& node : comp.nodes)
        {
            if (node.id != MiMOEyeDrawerAccess::activeGestTabModuleId())
                continue;
            anyDrawn = true;

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(11.5f, juce::Font::bold));
            g.drawText(node.label + " - Categorie & Gesture ON/OFF",
                       static_cast<int>(rp.getX() + 14), static_cast<int>(cy),
                       static_cast<int>(rp.getWidth() - 28), 22, juce::Justification::centredLeft);
            cy += 24.0f;

            for (size_t gIdx = 0; gIdx < node.outputGroups.size(); ++gIdx)
            {
                const auto& grp = node.outputGroups[gIdx];
                if (!grp.parentGroup.isEmpty() || grp.items.empty())
                    continue;
                if (cy + 24.0f > maxBottom)
                    break;

                juce::Rectangle<float> catRow(rp.getX() + 12.0f, cy, rp.getWidth() - 24.0f, 19.0f);
                g.setColour(MiMOLookAndFeel::paperBg.withAlpha(0.75f));
                g.fillRoundedRectangle(catRow, 4.0f);
                g.setColour(grp.isEnabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(9.4f, juce::Font::bold));
                g.drawText(grp.name + (grp.isEnabled ? "" : " (CATEGORIA SPENTA)"),
                           static_cast<int>(catRow.getX() + 8), static_cast<int>(catRow.getY()),
                           static_cast<int>(catRow.getWidth() - 150), 19, juce::Justification::centredLeft);

                const juce::Rectangle<float> togBtn(rp.getRight() - 144.0f, cy, 62.0f, 19.0f);
                MiMOLookAndFeel::drawSketchBox(g, togBtn, 760 + static_cast<int>(gIdx),
                                               grp.isEnabled ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonCherry,
                                               0.45f, juce::Colours::transparentBlack, 1.0f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(8.2f, juce::Font::bold));
                g.drawText(grp.isEnabled ? "Cat ON" : "Cat OFF", togBtn.toNearestInt(), juce::Justification::centred);

                const juce::Rectangle<float> allBtn(rp.getRight() - 78.0f, cy, 64.0f, 19.0f);
                MiMOLookAndFeel::drawSketchBox(g, allBtn, 770 + static_cast<int>(gIdx),
                                               MiMOLookAndFeel::crayonCyan, 0.32f, juce::Colours::transparentBlack, 1.0f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.drawText("Tutte ON", allBtn.toNearestInt(), juce::Justification::centred);
                cy += 22.0f;

                const int cols = 4;
                const float cw = (rp.getWidth() - 28.0f - static_cast<float>(cols - 1) * 5.0f) / static_cast<float>(cols);
                const int rowsNeeded = (static_cast<int>(grp.items.size()) + cols - 1) / cols;
                for (size_t iIdx = 0; iIdx < grp.items.size(); ++iIdx)
                {
                    const int col = static_cast<int>(iIdx) % cols;
                    const int row = static_cast<int>(iIdx) / cols;
                    const float iy = cy + static_cast<float>(row) * 23.0f;
                    if (iy + 20.0f > maxBottom)
                        break;

                    const auto& item = grp.items[iIdx];
                    const bool active = grp.isEnabled && item.isEnabled;
                    bool triggeredNow = false;
                    if (active && item.isTrigger)
                    {
                        for (size_t si = 0; si < specs.size(); ++si)
                        {
                            if (item.pinId == specs[si].pinId &&
                                (comp.latestGestureState.activeTriggers[si] ||
                                 (comp.latestGestureState.lastTriggerMs[si] > 0 && (nowMs - comp.latestGestureState.lastTriggerMs[si]) < 450)))
                            {
                                triggeredNow = true;
                                break;
                            }
                        }
                    }

                    const juce::Rectangle<float> chip(rp.getX() + 14.0f + static_cast<float>(col) * (cw + 5.0f), iy, cw, 20.0f);
                    g.setColour(triggeredNow ? juce::Colour(0xFFFF7A18).withAlpha(0.75f)
                                             : (active ? item.colour.withAlpha(0.32f) : MiMOLookAndFeel::paperBg.withAlpha(0.4f)));
                    g.fillRoundedRectangle(chip, 4.0f);
                    g.setColour(triggeredNow ? juce::Colour(0xFFFF7A18)
                                             : (active ? MiMOLookAndFeel::fountainInk.withAlpha(0.45f) : MiMOLookAndFeel::inkMuted.withAlpha(0.3f)));
                    g.drawRoundedRectangle(chip, 4.0f, 1.0f);
                    g.setColour(triggeredNow ? juce::Colours::white
                                             : (active ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted));
                    g.setFont(juce::Font(8.4f, active ? juce::Font::bold : juce::Font::plain));
                    g.drawText(juce::String(item.isEnabled ? "[ON] " : "[OFF] ") + item.label,
                               chip.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
                }
                cy += static_cast<float>(rowsNeeded) * 23.0f + 5.0f;
            }
        }

        if (!anyDrawn)
        {
            const juce::Rectangle<float> emptyBox(rp.getX() + 24.0f, rp.getY() + 110.0f, rp.getWidth() - 48.0f, 120.0f);
            MiMOLookAndFeel::drawSketchBox(g, emptyBox, 780, MiMOLookAndFeel::paperBg, 0.7f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(13.0f, juce::Font::bold));
            g.drawText("Nessun modulo Gesture o Corpo Intero nel Canvas",
                       emptyBox.reduced(16.0f, 18.0f).removeFromTop(24).toNearestInt(), juce::Justification::centred);
            g.setColour(MiMOLookAndFeel::inkMuted);
            g.setFont(juce::Font(10.5f, juce::Font::plain));
            g.drawFittedText("Clicca uno dei 4 pulsanti in alto (+ Aggiungi Gesture Mani / Volto / Corpo / Corpo Intero) per inserirlo nel Canvas e attivare/disattivare ogni categoria o gesture.",
                             emptyBox.reduced(22.0f, 46.0f).toNearestInt(), juce::Justification::centred, 3);
        }
        return;
    }

    if (comp.eyeModalTab == 2)
    {
        const auto L = buildLightCrowdLayout(rp);
        const float x0 = rp.getX() + 14.0f;
        const float bw = std::max(300.0f, rp.getWidth() - 28.0f);
        const auto& gs = comp.latestGestureState;

        const bool autoOn = (comp.eyeServer == nullptr) || comp.eyeServer->isLightAutoMode();
        const float gammaV = (comp.eyeServer != nullptr) ? comp.eyeServer->getLightGamma() : 1.0f;
        const float contrastV = (comp.eyeServer != nullptr) ? comp.eyeServer->getLightClahe() : 0.0f;
        const float wbV = (comp.eyeServer != nullptr) ? comp.eyeServer->getLightWbNeutralize() : 0.0f;
        const bool showRaw = lightPreviewCompareRaw();

        // Copia live della camera scalata a thumb (16x piu' veloce sul thread GUI!)
        juce::Image liveImg;
        {
            const juce::ScopedLock sl(comp.cameraLock);
            if (comp.latestWebcamImage.isValid())
                liveImg = comp.latestWebcamImage;
        }
        juce::Image thumb;
        LightStats curStats;
        if (liveImg.isValid())
        {
            const int pw = std::max(64, static_cast<int>(L.lightPreviewBox.getWidth() - 4.0f));
            const int ph = std::max(48, static_cast<int>(L.lightPreviewBox.getHeight() - 4.0f));
            thumb = liveImg.rescaled(pw, ph, juce::Graphics::lowResamplingQuality);
            curStats = measureLightStats(thumb);
        }
        const LightLutResult lut = buildLightLut(curStats, autoOn, gammaV, contrastV, wbV);

        // Titolo + telemetria live
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("LUCE & OTTICA AI (Live su GPU Nativo + MediaPipe)",
                   static_cast<int>(x0), static_cast<int>(rp.getY() + 36.0f),
                   static_cast<int>(bw * 0.60f), 20, juce::Justification::centredLeft, true);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.3f, juce::Font::bold));
        g.drawText("Luma: " + juce::String(juce::roundToInt(curStats.initialized ? curStats.meanY : gs.lightMeanY))
                   + " | " + lut.status,
                   static_cast<int>(x0 + bw * 0.60f), static_cast<int>(rp.getY() + 36.0f),
                   static_cast<int>(bw * 0.40f), 20, juce::Justification::centredRight, true);

        // Colonna sinistra: Anteprima video live del feed AI corretto (o originale RAW)
        MiMOLookAndFeel::drawSketchBox(g, L.lightPreviewBox, 789, juce::Colour(0xFF141821), 0.95f,
                                       MiMOLookAndFeel::fountainInk.withAlpha(0.45f), 1.2f);
        if (thumb.isValid())
        {
            if (!showRaw && lut.active)
                applyLightLutInPlace(thumb, lut);

            const auto inner = L.lightPreviewBox.reduced(2.0f);
            g.saveState();
            g.reduceClipRegion(inner.toNearestInt());
            g.drawImageWithin(thumb,
                              static_cast<int>(inner.getX()), static_cast<int>(inner.getY()),
                              static_cast<int>(inner.getWidth()), static_cast<int>(inner.getHeight()),
                              juce::RectanglePlacement::centred);
            g.restoreState();

            // Badge in sovrimpressione
            const juce::Rectangle<float> badge(inner.getX() + 5.0f, inner.getY() + 5.0f, 134.0f, 17.0f);
            g.setColour((showRaw ? juce::Colour(0xCC333945) : juce::Colour(0xCC1E6F5C)));
            g.fillRoundedRectangle(badge, 4.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText(showRaw ? "ORIGINALE (RAW)" : "FEED AI (CORRETTO)",
                       badge.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            g.setColour(juce::Colours::white.withAlpha(0.75f));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("In attesa video...", L.lightPreviewBox.toNearestInt(), juce::Justification::centred);
        }

        MiMOLookAndFeel::drawSketchBox(g, L.compareRawBtn, 790,
                                       showRaw ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::crayonMint,
                                       0.65f, juce::Colours::transparentBlack, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(showRaw ? "Mostra: Feed AI Corretto" : "Mostra: Originale (RAW)",
                   L.compareRawBtn.toNearestInt(), juce::Justification::centred, true);

        // Colonna destra: Bottoni Modalita' + 4 Preset + 3 Slider reali
        MiMOLookAndFeel::drawSketchBox(g, L.autoModeBtn, 791, autoOn ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       autoOn ? 0.75f : 0.45f, juce::Colours::transparentBlack, autoOn ? 1.5f : 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.manualModeBtn, 792, !autoOn ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       !autoOn ? 0.75f : 0.45f, juce::Colours::transparentBlack, !autoOn ? 1.5f : 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.resetLightBtn, 793, MiMOLookAndFeel::crayonOchre, 0.42f, juce::Colours::transparentBlack, 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText("Auto Adattivo", L.autoModeBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText("Manuale", L.manualModeBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText("Reset", L.resetLightBtn.toNearestInt(), juce::Justification::centred, true);

        static const char* presetNames[4] = { "Studio", "Palco Buio", "Controluce", "Luci RGB" };
        for (int pi = 0; pi < 4; ++pi)
        {
            MiMOLookAndFeel::drawSketchBox(g, L.presetBtns[pi], 794 + pi, MiMOLookAndFeel::paperBg, 0.55f,
                                           MiMOLookAndFeel::inkMuted.withAlpha(0.35f), 1.0f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.6f, juce::Font::bold));
            g.drawText(presetNames[pi], L.presetBtns[pi].toNearestInt(), juce::Justification::centred, true);
        }

        const float rxLbl = L.autoModeBtn.getX();
        static const char* sLabels[3] = { "Esposizione / Gamma", "Apertura Ombre", "Neutralizza RGB" };
        const float dispG = autoOn ? lut.effGamma : gammaV;
        const float dispC = autoOn ? lut.effContrast : contrastV;
        const float dispW = autoOn ? lut.effWb : wbV;
        const float sNorms[3] = {
            juce::jlimit(0.0f, 1.0f, (dispG - 0.40f) / 2.00f),
            juce::jlimit(0.0f, 1.0f, dispC),
            juce::jlimit(0.0f, 1.0f, dispW)
        };
        const juce::String sVals[3] = {
            juce::String(dispG, 2) + "x",
            juce::String(juce::roundToInt(dispC * 100.0f)) + "%",
            juce::String(juce::roundToInt(dispW * 100.0f)) + "%"
        };
        const juce::Colour sCols[3] = {
            MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonPeach
        };

        for (int si = 0; si < 3; ++si)
        {
            const auto& sb = L.lightSliders[si];
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.8f, juce::Font::bold));
            g.drawText(sLabels[si], static_cast<int>(rxLbl), static_cast<int>(sb.getY()), 124, 22, juce::Justification::centredLeft, true);

            g.setColour(MiMOLookAndFeel::paperBg);
            g.fillRoundedRectangle(sb, 5.0f);
            g.setColour(sCols[si].withAlpha(autoOn ? 0.42f : 0.82f));
            g.fillRoundedRectangle(sb.withWidth(std::max(6.0f, sb.getWidth() * sNorms[si])), 5.0f);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.45f));
            g.drawRoundedRectangle(sb, 5.0f, 1.1f);

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(8.8f, juce::Font::bold));
            g.drawText(sVals[si], static_cast<int>(sb.getRight() + 6), static_cast<int>(sb.getY()), 42, 22, juce::Justification::centredLeft);
        }

        // Linea separatrice leggera tra Luce e Crowd
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.25f));
        g.drawHorizontalLine(static_cast<int>(L.crowdAddBtn.getY() - 8.0f), x0, x0 + bw);

        // Sezione Crowd / Spazio & Pubblico
        const bool crowdIn = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                         [](const CanvasNode& n) { return n.id == "hw-crowd-space"; });
        const bool exhibitOn = (comp.eyeServer != nullptr) && comp.eyeServer->isCrowdExhibitionMode();
        const bool exclTop   = (comp.eyeServer != nullptr) && comp.eyeServer->isCrowdExcludeTopStrip();
        const bool freezeOn  = (comp.eyeServer != nullptr) && comp.eyeServer->isCrowdFreezeHold();
        const float crSens   = (comp.eyeServer != nullptr) ? comp.eyeServer->getCrowdSensitivity() : 0.5f;

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("CROWD / SPAZIO & PUBBLICO",
                   static_cast<int>(x0), static_cast<int>(L.crowdAddBtn.getY() + 1),
                   static_cast<int>(std::max(120.0f, bw - L.crowdAddBtn.getWidth() - 10.0f)), 22,
                   juce::Justification::centredLeft, true);

        MiMOLookAndFeel::drawSketchBox(g, L.crowdAddBtn, 800, crowdIn ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::crayonCyan,
                                       crowdIn ? 0.52f : 0.72f, juce::Colours::transparentBlack, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(crowdIn ? "[OK] Crowd nel Canvas" : "+ Aggiungi Crowd al Canvas",
                   L.crowdAddBtn.toNearestInt(), juce::Justification::centred, true);

        MiMOLookAndFeel::drawSketchBox(g, L.crowdConcertBtn, 801, !exhibitOn ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       !exhibitOn ? 0.70f : 0.45f, juce::Colours::transparentBlack, !exhibitOn ? 1.4f : 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.crowdExhibitBtn, 802, exhibitOn ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       exhibitOn ? 0.70f : 0.45f, juce::Colours::transparentBlack, exhibitOn ? 1.4f : 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.crowdCaptureBgBtn, 803, MiMOLookAndFeel::crayonOchre, 0.45f, juce::Colours::transparentBlack, 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.crowdExclTopBtn, 804, exclTop ? MiMOLookAndFeel::crayonPeach : MiMOLookAndFeel::paperBg,
                                       exclTop ? 0.70f : 0.45f, juce::Colours::transparentBlack, exclTop ? 1.4f : 1.0f);
        MiMOLookAndFeel::drawSketchBox(g, L.crowdFreezeBtn, 805, freezeOn ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg,
                                       freezeOn ? 0.55f : 0.45f, juce::Colours::transparentBlack, freezeOn ? 1.4f : 1.0f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.6f, juce::Font::bold));
        g.drawText("Concerto / Live",   L.crowdConcertBtn.toNearestInt(),   juce::Justification::centred, true);
        g.drawText("Mostra / Spazio",   L.crowdExhibitBtn.toNearestInt(),   juce::Justification::centred, true);
        g.drawText("Cattura Sfondo",    L.crowdCaptureBgBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText(exclTop ? "Escl.Alto ON" : "Escl.Alto OFF", L.crowdExclTopBtn.toNearestInt(), juce::Justification::centred, true);
        g.drawText(freezeOn ? "Freeze ON" : "Freeze OFF",      L.crowdFreezeBtn.toNearestInt(),  juce::Justification::centred, true);

        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText("Sensibilita' Spazio", static_cast<int>(x0), static_cast<int>(L.crowdSensSlider.getY()), 130, 22, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(L.crowdSensSlider, 5.0f);
        g.setColour(MiMOLookAndFeel::crayonMint.withAlpha(0.78f));
        g.fillRoundedRectangle(L.crowdSensSlider.withWidth(std::max(6.0f, L.crowdSensSlider.getWidth() * crSens)), 5.0f);
        g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.45f));
        g.drawRoundedRectangle(L.crowdSensSlider, 5.0f, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.drawText(juce::String(juce::roundToInt(crSens * 100.0f)) + "%",
                   static_cast<int>(L.crowdSensSlider.getRight() + 6), static_cast<int>(L.crowdSensSlider.getY()), 42, 22, juce::Justification::centredLeft);

        const auto hm = L.crowdHeatmapBox;
        MiMOLookAndFeel::drawSketchBox(g, hm, 806, MiMOLookAndFeel::paperBg, 0.80f, MiMOLookAndFeel::inkMuted.withAlpha(0.35f), 1.0f);
        const float zGridW = hm.getWidth() * 0.62f;
        const float zw = (zGridW - 18.0f) * 0.5f;
        const float zh = (hm.getHeight() - 18.0f) * 0.5f;
        const juce::Colour zCols[4] = {
            MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonMint,
            MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonLilac
        };
        for (int zi = 0; zi < 4; ++zi)
        {
            const float zx = hm.getX() + 8.0f + static_cast<float>(zi % 2) * (zw + 6.0f);
            const float zy = hm.getY() + 6.0f + static_cast<float>(zi / 2) * (zh + 6.0f);
            const float zv = juce::jlimit(0.0f, 1.0f, gs.crZones[static_cast<size_t>(zi)]);
            const juce::Rectangle<float> zr(zx, zy, zw, zh);
            g.setColour(zCols[zi].withAlpha(0.16f + zv * 0.65f));
            g.fillRoundedRectangle(zr, 5.0f);
            g.setColour(zCols[zi]);
            g.drawRoundedRectangle(zr, 5.0f, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.6f, juce::Font::bold));
            g.drawText("ZONA " + juce::String(zi + 1) + ": " + juce::String(juce::roundToInt(zv * 100.0f)) + "%",
                       zr.toNearestInt(), juce::Justification::centred);
        }

        const float tx = hm.getX() + zGridW + 12.0f;
        const float tw = std::max(60.0f, hm.getRight() - tx - 10.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.6f, juce::Font::bold));
        g.drawText("Energia Folla: " + juce::String(juce::roundToInt(gs.crEnergy * 100.0f)) + "%",
                   static_cast<int>(tx), static_cast<int>(hm.getY() + 14), static_cast<int>(tw), 18, juce::Justification::centredLeft, true);
        g.drawText("Densita': " + juce::String(juce::roundToInt(gs.crDensity * 100.0f)) + "%",
                   static_cast<int>(tx), static_cast<int>(hm.getY() + 38), static_cast<int>(tw), 18, juce::Justification::centredLeft, true);
        g.drawText("Sincronia: " + juce::String(juce::roundToInt(gs.crSync * 100.0f)) + "%",
                   static_cast<int>(tx), static_cast<int>(hm.getY() + 62), static_cast<int>(tw), 18, juce::Justification::centredLeft, true);
        g.drawText("Flusso X/Y: " + juce::String(gs.crFlowX, 2) + " / " + juce::String(gs.crFlowY, 2),
                   static_cast<int>(tx), static_cast<int>(hm.getY() + 86), static_cast<int>(tw), 18, juce::Justification::centredLeft, true);
        return;
    }

    // Tab 0: Uncropped Preview + Controls
    const auto skelBox = getPreviewBoxBounds(w, h);
    MiMOLookAndFeel::drawSketchBox(g, skelBox, 698, MiMOLookAndFeel::paperBg, 0.95f, juce::Colours::transparentBlack, 1.2f);
    const auto innerSkelBox = skelBox.reduced(2.0f);

    juce::Image liveImg;
    {
        juce::ScopedLock sl(comp.cameraLock);
        if (comp.latestWebcamImage.isValid())
            liveImg = comp.latestWebcamImage;
    }

    juce::Rectangle<float> drawTarget = innerSkelBox;
    const bool drawOverVideo = (comp.eyeShowVideo && liveImg.isValid());
    g.saveState();
    g.reduceClipRegion(innerSkelBox.toNearestInt());
    if (drawOverVideo)
    {
        drawTarget = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(liveImg.getWidth()), static_cast<float>(liveImg.getHeight())),
                       innerSkelBox);
        g.setColour(juce::Colour(0xff14161c));
        g.fillRect(innerSkelBox);
        g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        g.drawImageWithin(liveImg,
                          static_cast<int>(innerSkelBox.getX()), static_cast<int>(innerSkelBox.getY()),
                          static_cast<int>(innerSkelBox.getWidth()), static_cast<int>(innerSkelBox.getHeight()),
                          juce::RectanglePlacement::centred);
        g.setColour(juce::Colours::white.withAlpha(0.24f));
        g.drawRect(drawTarget, 1.0f);
    }

    MiMOEyeDrawerAccess::drawCompositeVisionOverlays(g, drawTarget, comp, drawOverVideo);
    g.restoreState();

    // Controls below preview
    const float ctrlY = getControlsStartY(w, h);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.6f, juce::Font::bold));
    g.drawText("1. MANI:", static_cast<int>(rp.getX() + 12), static_cast<int>(ctrlY), 124, 22, juce::Justification::centredLeft);
    static const char* hfLabels[3] = { "Entrambe", "Solo DX", "Solo SX" };
    for (int i = 0; i < 3; ++i)
    {
        const auto b = getHandFilterBounds(w, h, i);
        const bool sel = (comp.eyeHandFilter == i);
        MiMOLookAndFeel::drawSketchBox(g, b, 700 + i, sel ? MiMOLookAndFeel::crayonCyan : MiMOLookAndFeel::paperBg,
                                       sel ? 0.72f : 0.45f, juce::Colours::transparentBlack, sel ? 1.5f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(hfLabels[i], b.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.6f, juce::Font::bold));
    g.drawText("2. LATI DX / SX:", static_cast<int>(rp.getX() + 12), static_cast<int>(ctrlY + 27.0f), 124, 22, juce::Justification::centredLeft);
    {
        const auto zoneBox = getZoneModeToggleBounds(w, h);
        MiMOLookAndFeel::drawSketchBox(g, zoneBox, 704,
                                       comp.eyeSpatialZoneMode ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::crayonCyan,
                                       0.65f, juce::Colours::transparentBlack, 1.2f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(comp.eyeSpatialZoneMode ? "Zone SX|DX" : "Lock Anatomico", zoneBox.toNearestInt(), juce::Justification::centred);

        const auto swapBox = getManualSwapBounds(w, h);
        MiMOLookAndFeel::drawSketchBox(g, swapBox, 706, MiMOLookAndFeel::crayonLilac, 0.55f, juce::Colours::transparentBlack, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText("Scambia Ora", swapBox.toNearestInt(), juce::Justification::centred);

        const auto invBox = getInvertSidesBounds(w, h);
        MiMOLookAndFeel::drawSketchBox(g, invBox, 705,
                                       comp.eyeInvertSides ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg,
                                       comp.eyeInvertSides ? 0.68f : 0.45f, juce::Colours::transparentBlack, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(comp.eyeInvertSides ? "Inverti: ON" : "Inverti: OFF", invBox.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.6f, juce::Font::bold));
    g.drawText("3. SENS. PINCH:", static_cast<int>(rp.getX() + 12), static_cast<int>(ctrlY + 54.0f), 124, 22, juce::Justification::centredLeft);
    static const float sensVals[3] = { 0.78f, 1.0f, 1.32f };
    static const char* sensLabels[3] = { "Precisa (Stretta)", "Bilanciata", "Alta (Sensibile)" };
    for (int i = 0; i < 3; ++i)
    {
        const auto b = getPinchSensBounds(w, h, i);
        const bool sel = (std::abs(comp.eyePinchSensitivity - sensVals[i]) < 0.12f);
        MiMOLookAndFeel::drawSketchBox(g, b, 710 + i, sel ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                       sel ? 0.72f : 0.45f, juce::Colours::transparentBlack, sel ? 1.5f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(sensLabels[i], b.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.4f, juce::Font::bold));
    g.drawText("4. USCITE ATTIVE MODULO MANI:", static_cast<int>(rp.getX() + 12), static_cast<int>(ctrlY + 82.0f),
               static_cast<int>(rp.getWidth() - 190), 16, juce::Justification::centredLeft);

    {
        const auto lgb = getLearnCustomGestureBounds(w, h);
        const bool learning = (comp.eyeServer != nullptr && comp.eyeServer->isLearningCustomGesture());
        const bool hasCust  = (comp.eyeServer != nullptr && comp.eyeServer->hasCustomGesture());
        const float prog    = (comp.eyeServer != nullptr) ? comp.eyeServer->getLearnCustomGestureProgress() : 0.0f;
        const float sim     = (comp.eyeServer != nullptr) ? comp.eyeServer->getCustomGestureSimilarity() : 0.0f;
        const juce::Colour bg = learning ? MiMOLookAndFeel::crayonOchre
                              : (hasCust ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg);
        MiMOLookAndFeel::drawSketchBox(g, lgb, 718, bg, (learning || hasCust) ? 0.78f : 0.48f,
                                       juce::Colours::transparentBlack, (learning || hasCust) ? 1.4f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.4f, juce::Font::bold));
        const juce::String txt = learning
            ? ("Imparo... " + juce::String((1.0f - prog) * 2.0f, 1) + "s")
            : (hasCust ? ("Custom " + juce::String(juce::roundToInt(sim * 100.0f)) + "% (x)")
                       : "Impara Gesto (2s)");
        g.drawText(txt, lgb.toNearestInt(), juce::Justification::centred);
    }
    const bool gestOn[4] = { comp.eyeGesturePos3D, comp.eyeGestureFistTilt, comp.eyeGestureFingerFlex, comp.eyeGesturePinchTrig };
    static const char* gestLbls[4] = {
        "Palmo 3D (X/Y/Z)", "Pugno & Inclinazione", "Flessione 5 Dita", "Trigger Pinch (Note)"
    };
    const juce::Colour gestCols[4] = {
        MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonSage, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonPeach
    };
    for (int gi = 0; gi < 4; ++gi)
    {
        const auto b = getGestureBounds(w, h, gi);
        MiMOLookAndFeel::drawSketchBox(g, b, 720 + gi,
                                       gestOn[gi] ? gestCols[gi] : MiMOLookAndFeel::paperBg,
                                       gestOn[gi] ? 0.65f : 0.40f, juce::Colours::transparentBlack, gestOn[gi] ? 1.4f : 1.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.0f, gestOn[gi] ? juce::Font::bold : juce::Font::plain));
        g.drawText(juce::String(gestOn[gi] ? "[ON] " : "[  ] ") + gestLbls[gi], b.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
    }

    static const char* pinchTestLbls[4] = { "Pinch Indice", "Pinch Medio", "Pinch Anulare", "Pinch Mignolo" };
    for (int i = 0; i < 4; ++i)
    {
        const auto b = getPinchTestBounds(w, h, i);
        const bool act = comp.latestEyeState.pinchActive[static_cast<size_t>(i)];
        MiMOLookAndFeel::drawSketchBox(g, b, 730 + i, act ? gestCols[i] : MiMOLookAndFeel::paperBg,
                                       act ? 0.78f : 0.50f, juce::Colours::transparentBlack, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.8f, juce::Font::bold));
        g.drawText(pinchTestLbls[i], b.toNearestInt(), juce::Justification::centred);
    }

    static const char* faceTestLbls[5] = { "Test Sopracc.", "Test Blink", "Test Sorriso", "Test Baffi", "Test Gesture" };
    const juce::Colour faceTestCols[5] = {
        MiMOLookAndFeel::crayonLilac, MiMOLookAndFeel::crayonCyan, MiMOLookAndFeel::crayonPeach, MiMOLookAndFeel::crayonOchre, MiMOLookAndFeel::crayonMint
    };
    for (int i = 0; i < 5; ++i)
    {
        const auto b = getFaceTestBounds(w, h, i);
        MiMOLookAndFeel::drawSketchBox(g, b, 740 + i, faceTestCols[i], 0.36f, juce::Colours::transparentBlack, 1.1f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(8.6f, juce::Font::bold));
        g.drawText(faceTestLbls[i], b.toNearestInt(), juce::Justification::centred);
    }
}

bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (!comp.eyeDrawerOpen)
        return false;

    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const auto mb = getModalBounds(w, h);

    if (!mb.contains(pt) || getModalCloseBounds(w, h).contains(pt))
    {
        comp.eyeDrawerOpen = false;
        comp.repaint();
        return true;
    }

    for (int t = 0; t < 3; ++t)
    {
        if (getModalTabBounds(w, h, t).contains(pt))
        {
            comp.eyeModalTab = t;
            comp.repaint();
            return true;
        }
    }

    if (getExpandFullBtnBounds(w, h).contains(pt))
    {
        comp.eyeDrawerOpen = false;
        comp.visionFullMonitorOpen = true;
        comp.repaint();
        return true;
    }

    if (getRefreshCamBounds(w, h).contains(pt))
    {
        comp.refreshCameraDevices();
        comp.repaint();
        return true;
    }

    for (int fi = 0; fi < 4; ++fi)
    {
        if (getFovModeBounds(w, h, fi).contains(pt))
        {
            comp.cameraFovMode = fi;
            if (comp.cameraWorker != nullptr && comp.isCameraInCanvas())
                comp.cameraWorker->requestReopen();
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    for (int si = 0; si < 2; ++si)
    {
        if (getFastResBounds(w, h, si).contains(pt))
        {
            comp.visionFastRes = (si == 0);
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    if (getRestartWorkerBounds(w, h).contains(pt))
    {
        if (comp.eyeServer != nullptr)
        {
            comp.eyeServer->restartWorker();
            comp.syncVisionConfig();
        }
        comp.repaint();
        return true;
    }

    if (getViewToggleBounds(w, h).contains(pt))
    {
        comp.eyeShowVideo = !comp.eyeShowVideo;
        comp.repaint();
        return true;
    }

    if (getMirrorToggleBounds(w, h).contains(pt))
    {
        comp.cameraMirror = !comp.cameraMirror;
        comp.syncVisionConfig();
        comp.saveSettings();
        comp.repaint();
        return true;
    }

    const auto items = comp.getVideoSourceItems();
    const int maxRows = std::min(6, static_cast<int>(items.size()));
    for (int i = 0; i < maxRows; ++i)
    {
        if (getCameraOptionBounds(w, h, i).contains(pt))
        {
            const auto& it = items[static_cast<size_t>(i)];
            comp.selectVideoSource(it.pcDeviceIdx, it.deviceName);
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    if (comp.eyeModalTab == 1)
    {
        std::vector<MiMOEyeDrawerAccess::GestureQuickAddSlot> quickAdds;
        std::vector<MiMOEyeDrawerAccess::GestureCatActionSlot> catActions;
        std::vector<MiMOEyeDrawerAccess::GestureChipSlot> itemChips;
        MiMOEyeDrawerAccess::buildGestureManagerLayout(comp, getRightPanel(w, h), quickAdds, catActions, itemChips);

        for (const auto& qa : quickAdds)
        {
            if (qa.bounds.contains(pt))
            {
                MiMOEyeDrawerAccess::activeGestTabModuleId() = qa.nodeId;
                const bool exists = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                                [&](const CanvasNode& n) { return n.id == qa.nodeId; });
                if (!exists)
                    comp.toggleVisionModuleInCanvas(qa.nodeId);
                comp.repaint();
                return true;
            }
        }

        for (const auto& ca : catActions)
        {
            if (ca.bounds.contains(pt))
            {
                for (auto& node : comp.nodes)
                {
                    if (node.id == ca.nodeId && ca.groupIdx < node.outputGroups.size())
                    {
                        auto& grp = node.outputGroups[ca.groupIdx];
                        if (ca.turnOn)
                        {
                            grp.isEnabled = true;
                            for (auto& it : grp.items)
                                it.isEnabled = true;
                        }
                        else
                        {
                            grp.isEnabled = !grp.isEnabled;
                        }
                        comp.syncVisionConfig();
                        comp.saveSettings();
                        comp.repaint();
                        return true;
                    }
                }
            }
        }

        for (const auto& ch : itemChips)
        {
            if (ch.bounds.contains(pt))
            {
                for (auto& node : comp.nodes)
                {
                    if (node.id == ch.nodeId && ch.groupIdx < node.outputGroups.size())
                    {
                        auto& grp = node.outputGroups[ch.groupIdx];
                        if (ch.itemIdx < grp.items.size())
                        {
                            grp.items[ch.itemIdx].isEnabled = !grp.items[ch.itemIdx].isEnabled;
                            if (grp.items[ch.itemIdx].isEnabled && !grp.isEnabled)
                                grp.isEnabled = true;
                            comp.syncVisionConfig();
                            comp.saveSettings();
                            comp.repaint();
                            return true;
                        }
                    }
                }
            }
        }
        return true;
    }

    if (comp.eyeModalTab == 2)
    {
        const auto L = buildLightCrowdLayout(getRightPanel(w, h));
        if (L.compareRawBtn.contains(pt) || L.lightPreviewBox.contains(pt))
        {
            lightPreviewCompareRaw() = !lightPreviewCompareRaw();
            comp.repaint();
            return true;
        }
        if (comp.eyeServer != nullptr)
        {
            float gammaV = comp.eyeServer->getLightGamma();
            float contrastV = comp.eyeServer->getLightClahe();
            float wbV = comp.eyeServer->getLightWbNeutralize();

            if (L.autoModeBtn.contains(pt))
            {
                comp.eyeServer->setLightConfig(true, gammaV, contrastV, 0.0f, 0.0f, wbV);
                comp.repaint();
                return true;
            }
            if (L.manualModeBtn.contains(pt))
            {
                comp.eyeServer->setLightConfig(false, gammaV, contrastV, 0.0f, 0.0f, wbV);
                comp.repaint();
                return true;
            }
            if (L.resetLightBtn.contains(pt))
            {
                comp.eyeServer->setLightConfig(true, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f);
                lightPreviewCompareRaw() = false;
                comp.repaint();
                return true;
            }
            for (int pi = 0; pi < 4; ++pi)
            {
                if (L.presetBtns[pi].contains(pt))
                {
                    if (pi == 0)      comp.eyeServer->setLightConfig(true,  1.00f, 0.00f, 0.0f, 0.0f, 0.00f);
                    else if (pi == 1) comp.eyeServer->setLightConfig(false, 1.85f, 0.55f, 0.0f, 0.0f, 0.00f);
                    else if (pi == 2) comp.eyeServer->setLightConfig(false, 1.45f, 0.80f, 0.0f, 0.0f, 0.00f);
                    else if (pi == 3) comp.eyeServer->setLightConfig(false, 1.35f, 0.45f, 0.0f, 0.0f, 0.85f);
                    lightPreviewCompareRaw() = false;
                    comp.repaint();
                    return true;
                }
            }
            for (int si = 0; si < 3; ++si)
            {
                if (L.lightSliders[si].contains(pt))
                {
                    const float norm = juce::jlimit(0.0f, 1.0f, (pt.x - L.lightSliders[si].getX()) / std::max(1.0f, L.lightSliders[si].getWidth()));
                    if (si == 0) gammaV = 0.40f + norm * 2.00f;
                    else if (si == 1) contrastV = norm;
                    else if (si == 2) wbV = norm;
                    comp.eyeServer->setLightConfig(false, gammaV, contrastV, 0.0f, 0.0f, wbV);
                    lightPreviewCompareRaw() = false;
                    comp.repaint();
                    return true;
                }
            }

            if (L.crowdAddBtn.contains(pt))
            {
                comp.toggleVisionModuleInCanvas("hw-crowd-space");
                comp.repaint();
                return true;
            }
            const bool exhibitOn = comp.eyeServer->isCrowdExhibitionMode();
            const bool freezeOn  = comp.eyeServer->isCrowdFreezeHold();
            const float crSens   = comp.eyeServer->getCrowdSensitivity();
            const bool exclTop   = comp.eyeServer->isCrowdExcludeTopStrip();

            if (L.crowdConcertBtn.contains(pt))
            {
                comp.eyeServer->setCrowdConfig(false, freezeOn, crSens, exclTop);
                comp.repaint();
                return true;
            }
            if (L.crowdExhibitBtn.contains(pt))
            {
                comp.eyeServer->setCrowdConfig(true, freezeOn, crSens, exclTop);
                comp.repaint();
                return true;
            }
            if (L.crowdCaptureBgBtn.contains(pt))
            {
                comp.eyeServer->triggerCrowdCaptureBg();
                comp.repaint();
                return true;
            }
            if (L.crowdExclTopBtn.contains(pt))
            {
                comp.eyeServer->setCrowdConfig(exhibitOn, freezeOn, crSens, !exclTop);
                comp.repaint();
                return true;
            }
            if (L.crowdFreezeBtn.contains(pt))
            {
                comp.eyeServer->setCrowdConfig(exhibitOn, !freezeOn, crSens, exclTop);
                comp.repaint();
                return true;
            }
            if (L.crowdSensSlider.contains(pt))
            {
                const float norm = juce::jlimit(0.05f, 1.0f, (pt.x - L.crowdSensSlider.getX()) / std::max(1.0f, L.crowdSensSlider.getWidth()));
                comp.eyeServer->setCrowdConfig(exhibitOn, freezeOn, norm, exclTop);
                comp.repaint();
                return true;
            }
        }
        return true;
    }

    for (int hf = 0; hf < 3; ++hf)
    {
        if (getHandFilterBounds(w, h, hf).contains(pt))
        {
            comp.eyeHandFilter = hf;
            comp.syncEyeNodeOutputsWithDetailSettings();
            comp.syncVisionConfig();
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    if (getZoneModeToggleBounds(w, h).contains(pt))
    {
        comp.eyeSpatialZoneMode = !comp.eyeSpatialZoneMode;
        comp.syncVisionConfig();
        comp.saveSettings();
        comp.repaint();
        return true;
    }

    if (getManualSwapBounds(w, h).contains(pt))
    {
        if (comp.eyeServer != nullptr)
            comp.eyeServer->triggerManualHandSwap();
        comp.repaint();
        return true;
    }

    if (getInvertSidesBounds(w, h).contains(pt))
    {
        comp.eyeInvertSides = !comp.eyeInvertSides;
        comp.syncVisionConfig();
        comp.saveSettings();
        comp.repaint();
        return true;
    }

    if (getLearnCustomGestureBounds(w, h).contains(pt))
    {
        if (comp.eyeServer != nullptr)
        {
            if (comp.eyeServer->hasCustomGesture() && !comp.eyeServer->isLearningCustomGesture())
                comp.eyeServer->clearCustomGesture();
            else
                comp.eyeServer->startLearnCustomGesture();
        }
        comp.repaint();
        return true;
    }

    static const float sensVals[3] = { 0.78f, 1.0f, 1.32f };
    for (int si = 0; si < 3; ++si)
    {
        if (getPinchSensBounds(w, h, si).contains(pt))
        {
            comp.eyePinchSensitivity = sensVals[si];
            comp.syncVisionConfig();
            comp.saveSettings();
            comp.repaint();
            return true;
        }
    }

    for (int gi = 0; gi < 4; ++gi)
    {
        if (getGestureBounds(w, h, gi).contains(pt))
        {
            if (gi == 0) comp.eyeGesturePos3D = !comp.eyeGesturePos3D;
            else if (gi == 1) comp.eyeGestureFistTilt = !comp.eyeGestureFistTilt;
            else if (gi == 2) comp.eyeGestureFingerFlex = !comp.eyeGestureFingerFlex;
            else if (gi == 3) comp.eyeGesturePinchTrig = !comp.eyeGesturePinchTrig;
            comp.eyePhalanxDetail = 2;
            comp.syncEyeNodeOutputsWithDetailSettings();
            comp.syncVisionConfig();
            comp.repaint();
            return true;
        }
    }

    for (int p = 0; p < 4; ++p)
    {
        if (getPinchTestBounds(w, h, p).contains(pt))
        {
            if (comp.eyeServer != nullptr)
                comp.eyeServer->injectTestPinch(p, 0.9f);
            comp.repaint();
            return true;
        }
    }

    for (int f = 0; f < 5; ++f)
    {
        if (getFaceTestBounds(w, h, f).contains(pt))
        {
            if (comp.eyeServer != nullptr)
            {
                if (f == 0) comp.eyeServer->injectTestFaceTrigger("hw-brows", "trigger:brow_dx_raise", 0, 0.9f);
                else if (f == 1) comp.eyeServer->injectTestFaceTrigger("hw-eyes", "trigger:eye_dx_blink", 0, 0.9f);
                else if (f == 2) comp.eyeServer->injectTestFaceTrigger("hw-smile", "trigger:smile_snap", 0, 0.9f);
                else if (f == 3) comp.eyeServer->injectTestFaceTrigger("hw-mustache", "trigger:baffi_twitch", 0, 0.9f);
                else comp.eyeServer->injectTestFaceTrigger("hw-gest-hands", "trigger:g_dx_victory", 4, 0.9f);
            }
            comp.repaint();
            return true;
        }
    }

    return true;
}

void drawFullCameraMonitor(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.visionFullMonitorOpen)
        return;

    const int w = comp.getWidth();
    const int h = comp.getHeight();

    g.setColour(juce::Colour(0xEC0B0D12));
    g.fillRect(0, 0, w, h);

    const auto frameBox = getFullMonFrameBounds(w, h);
    juce::Image liveImg;
    {
        juce::ScopedLock sl(comp.cameraLock);
        if (comp.latestWebcamImage.isValid())
            liveImg = comp.latestWebcamImage;
    }

    // Header studio ad alto contrasto
    const int fpsVal = (comp.eyeServer != nullptr) ? comp.eyeServer->getClientFps() : 0;
    const float infMs = (comp.eyeServer != nullptr) ? comp.eyeServer->getInferenceMs() : 0.0f;
    const bool shmOn = (comp.eyeServer != nullptr && comp.eyeServer->isShmActive());

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(15.0f, juce::Font::bold));
    juce::String title = "MONITOR CAMERA INTERO (ZERO CROP) - " + comp.getCameraDeviceLabel();
    g.drawText(title, 26, 12, std::max(240, w - 360), 28, juce::Justification::centredLeft, true);

    const float capFps = comp.cameraCaptureFps.load(std::memory_order_relaxed);
    juce::String capFmt;
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        capFmt = comp.cameraCaptureFormatDesc;
    }
    juce::String badge = liveImg.isValid()
        ? ((capFmt.isNotEmpty() ? (capFmt + " | ") : (juce::String(liveImg.getWidth()) + "x" + juce::String(liveImg.getHeight()) + " | "))
           + (shmOn ? "SHM " : "HTTP ")
           + juce::String(infMs, 1) + " ms | AI " + juce::String(fpsVal) + " FPS"
           + (capFps > 0.5f ? (" | Cam " + juce::String(juce::roundToInt(capFps)) + " FPS") : juce::String())
           + (comp.eyeSpatialZoneMode ? " | ZONE SX|DX" : " | LOCK DX/SX"))
        : comp.getCameraStatusText();
    g.setColour(MiMOLookAndFeel::crayonCyan);
    g.setFont(juce::Font(11.2f, juce::Font::bold));
    g.drawText(badge, std::max(24, w - 540), 12, 514, 28, juce::Justification::centredRight, true);

    g.setColour(juce::Colour(0xFF141821));
    g.fillRoundedRectangle(frameBox, 10.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(frameBox, 10.0f, 1.4f);

    const auto innerFrame = frameBox.reduced(4.0f);
    juce::Rectangle<float> drawTarget = innerFrame;
    const bool drawOverVideo = (comp.eyeShowVideo && liveImg.isValid());

    g.saveState();
    g.reduceClipRegion(innerFrame.toNearestInt());
    if (drawOverVideo)
    {
        drawTarget = juce::RectanglePlacement(juce::RectanglePlacement::centred)
            .appliedTo(juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(liveImg.getWidth()), static_cast<float>(liveImg.getHeight())),
                       innerFrame);
        g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        g.drawImageWithin(liveImg,
                          static_cast<int>(innerFrame.getX()), static_cast<int>(innerFrame.getY()),
                          static_cast<int>(innerFrame.getWidth()), static_cast<int>(innerFrame.getHeight()),
                          juce::RectanglePlacement::centred);
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.55f));
        g.drawRect(drawTarget, 1.5f);
    }
    else if (!liveImg.isValid())
    {
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText("In attesa della videocamera... (" + comp.getCameraStatusText() + ")",
                   innerFrame.toNearestInt(), juce::Justification::centred);
    }

    MiMOEyeDrawerAccess::drawCompositeVisionOverlays(g, drawTarget, comp, drawOverVideo);

    // Semaforo Diagnostico Onesto: mostra il banner Fast-Shutter solo se la camera usa MediaFoundation
    const bool mfSupportedMon = capFmt.isNotEmpty() && !capFmt.containsIgnoreCase("DirectShow");
    if (mfSupportedMon && capFps > 0.5f && capFps < 24.0f && comp.latestGestureState.lightMeanY < 75.0f && !comp.cameraFastShutter)
    {
        const auto banner = getFullMonLowLightBannerBounds(w, h);
        g.setColour(juce::Colour(0xE6F29E2E));
        g.fillRoundedRectangle(banner, 8.0f);
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.drawRoundedRectangle(banner, 8.0f, 1.4f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText("Webcam a " + juce::String(juce::roundToInt(capFps)) + " FPS per poca luce - clicca qui per attivare Fast-Shutter 60 FPS",
                   banner.reduced(10.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
    }
    g.restoreState();

    // Bottom floating control strip: solo i controlli CFG piu' usati dal vivo (44px, gap 10px)
    const bool freezeOn = (comp.eyeServer != nullptr && comp.eyeServer->isHandsFreezeHold());
    const juce::String pinchLbl = (comp.eyePinchSensitivity < 0.90f) ? "Pinch: Precisa"
                                : (comp.eyePinchSensitivity > 1.15f) ? "Pinch: Alta"
                                                                     : "Pinch: Bilanciata";
    for (int i = 0; i < 8; ++i)
    {
        const auto bb = getFullMonButtonBounds(w, h, i);
        juce::Colour bgCol = juce::Colour(0xFF1E2430);
        juce::String lbl;
        bool darkText = false;
        if (i == 0)
        {
            bgCol = comp.eyeShowVideo ? MiMOLookAndFeel::crayonCyan.withAlpha(0.88f) : juce::Colour(0xFF283040);
            lbl = comp.eyeShowVideo ? "Video + AI" : "Solo Scheletro";
            darkText = comp.eyeShowVideo;
        }
        else if (i == 1)
        {
            bgCol = comp.cameraMirror ? MiMOLookAndFeel::crayonMint.withAlpha(0.88f) : juce::Colour(0xFF283040);
            lbl = comp.cameraMirror ? "Specchio: ON" : "Specchio: OFF";
            darkText = comp.cameraMirror;
        }
        else if (i == 2)
        {
            bgCol = comp.eyeSpatialZoneMode ? MiMOLookAndFeel::crayonMint.withAlpha(0.90f) : MiMOLookAndFeel::crayonCyan.withAlpha(0.85f);
            lbl = comp.eyeSpatialZoneMode ? "Zone SX|DX" : "Lock Anatomico";
            darkText = true;
        }
        else if (i == 3)
        {
            bgCol = MiMOLookAndFeel::crayonLilac.withAlpha(0.88f);
            lbl = "Scambia DX/SX";
            darkText = true;
        }
        else if (i == 4)
        {
            bgCol = MiMOLookAndFeel::crayonSage.withAlpha(0.88f);
            lbl = pinchLbl;
            darkText = true;
        }
        else if (i == 5)
        {
            bgCol = freezeOn ? MiMOLookAndFeel::crayonCherry.withAlpha(0.90f) : juce::Colour(0xFF283040);
            lbl = freezeOn ? "Freeze: ON" : "Freeze / Hold";
            darkText = false;
        }
        else if (i == 6)
        {
            bgCol = MiMOLookAndFeel::crayonOchre.withAlpha(0.88f);
            lbl = "Apri CFG";
            darkText = true;
        }
        else
        {
            bgCol = MiMOLookAndFeel::crayonCherry.withAlpha(0.88f);
            lbl = "Chiudi [ESC]";
        }

        g.setColour(bgCol);
        g.fillRoundedRectangle(bb, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.28f));
        g.drawRoundedRectangle(bb, 6.0f, 1.1f);
        g.setColour(darkText ? MiMOLookAndFeel::fountainInk : juce::Colours::white);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText(lbl, bb.toNearestInt(), juce::Justification::centred, true);
    }
}

bool handleFullMonitorMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (!comp.visionFullMonitorOpen)
        return false;

    const int w = comp.getWidth();
    const int h = comp.getHeight();

    juce::String capFmtClick;
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        capFmtClick = comp.cameraCaptureFormatDesc;
    }
    const bool mfSupportedMon = capFmtClick.isNotEmpty() && !capFmtClick.containsIgnoreCase("DirectShow");
    const float capFps = comp.cameraCaptureFps.load(std::memory_order_relaxed);
    if (mfSupportedMon && capFps > 0.5f && capFps < 24.0f && comp.latestGestureState.lightMeanY < 75.0f && !comp.cameraFastShutter
        && getFullMonLowLightBannerBounds(w, h).contains(pt))
    {
        comp.cameraFastShutter = true;
        if (comp.cameraWorker != nullptr)
            comp.cameraWorker->setFastShutter(true);
        comp.saveSettings();
        comp.repaint();
        return true;
    }

    for (int i = 0; i < 8; ++i)
    {
        if (getFullMonButtonBounds(w, h, i).contains(pt))
        {
            if (i == 0)
            {
                comp.eyeShowVideo = !comp.eyeShowVideo;
            }
            else if (i == 1)
            {
                comp.cameraMirror = !comp.cameraMirror;
                comp.syncVisionConfig();
                comp.saveSettings();
            }
            else if (i == 2)
            {
                comp.eyeSpatialZoneMode = !comp.eyeSpatialZoneMode;
                comp.syncVisionConfig();
                comp.saveSettings();
            }
            else if (i == 3)
            {
                if (comp.eyeServer != nullptr)
                    comp.eyeServer->triggerManualHandSwap();
            }
            else if (i == 4)
            {
                // Cicla esattamente i 3 preset CFG: 0.78 (Precisa) -> 1.00 (Bilanciata) -> 1.32 (Alta)
                if (comp.eyePinchSensitivity < 0.90f) comp.eyePinchSensitivity = 1.00f;
                else if (comp.eyePinchSensitivity < 1.15f) comp.eyePinchSensitivity = 1.32f;
                else comp.eyePinchSensitivity = 0.78f;
                comp.syncVisionConfig();
                comp.saveSettings();
            }
            else if (i == 5)
            {
                if (comp.eyeServer != nullptr)
                    comp.eyeServer->setHandsFreezeHold(!comp.eyeServer->isHandsFreezeHold());
            }
            else if (i == 6)
            {
                comp.visionFullMonitorOpen = false;
                comp.eyeDrawerOpen = true;
            }
            else
            {
                comp.visionFullMonitorOpen = false;
            }
            comp.repaint();
            return true;
        }
    }

    const auto frameBox = getFullMonFrameBounds(w, h);
    if (!frameBox.contains(pt))
    {
        comp.visionFullMonitorOpen = false;
        comp.repaint();
    }
    return true;
}

} // namespace MiMOEyeDrawer
} // namespace mimo
