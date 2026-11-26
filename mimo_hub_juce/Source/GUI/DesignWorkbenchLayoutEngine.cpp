#include "DesignWorkbenchLayoutEngine.h"
#include "DesignWorkbenchView.h"
#include "DesignWorkbenchLogic.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace mimo
{

namespace
{
bool isMovableControl(const mimo::data::MimoLayoutWidget& w) noexcept
{
    using K = mimo::data::ControlWidgetKind;
    return w.control != K::GroupBox && w.control != K::VuMeter;
}

int snapWithAnchor(int v, int step, int anchor) noexcept
{
    const int s = std::max(16, step);
    const int rel = v - anchor;
    const int snappedRel = static_cast<int>(std::round(static_cast<double>(rel) / static_cast<double>(s))) * s;
    return anchor + snappedRel;
}

int getCardInnerW(const mimo::data::MimoModManifest& m) noexcept
{
    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 16 : 48;
    return std::max(264, m.layout.widthUnits * 112) - padX - rightPad;
}
} // namespace

int DesignWorkbenchLayoutEngine::snapToStep(int v, int step) noexcept
{
    const int s = std::max(16, step);
    return static_cast<int>(std::round(static_cast<double>(v) / static_cast<double>(s))) * s;
}

bool DesignWorkbenchLayoutEngine::widgetsOverlap(const mimo::data::MimoLayoutWidget& a, const mimo::data::MimoLayoutWidget& b) noexcept
{
    const juce::Rectangle<int> ra(a.x, a.y, a.w, a.h);
    const juce::Rectangle<int> rb(b.x, b.y, b.w, b.h);
    return ra.expanded(8, 12).intersects(rb);
}

void DesignWorkbenchLayoutEngine::clampAndSnapWidget(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& w, int gridStep)
{
    using K = mimo::data::ControlWidgetKind;
    const int step = std::max(16, gridStep);

    int minW = 48;
    int minH = 40;
    if (w.control == K::Knob)          { minW = 64; minH = 80; }
    else if (w.control == K::Slider)   { minW = 48; minH = 64; }
    else if (w.control == K::DrumPad)  { minW = 48; minH = 48; }
    else if (w.control == K::VuMeter)  { minW = 32; minH = 8;  }
    else if (w.control == K::GroupBox) { minW = 64; minH = 48; }
    else if (w.control == K::Waveform) { minW = 96; minH = 48; }
    else                               { minW = 64; minH = 40; }

    w.w = (w.control == K::VuMeter) ? std::max(minW, snapToStep(w.w, 16))
                                    : std::max(minW, snapToStep(w.w, step));
    w.h = (w.control == K::VuMeter) ? 8
                                    : std::max(minH, snapToStep(w.h, std::min(step, 16)));

    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 16 : 48;
    int curInnerW = getCardInnerW(m);

    w.x = std::max(16, snapWithAnchor(w.x, step, 16));
    if (w.x + w.w > curInnerW && m.layout.widthUnits < 4)
    {
        m.layout.widthUnits = juce::jlimit(1, 4, ((w.x + w.w + padX + rightPad + 111) / 112));
        curInnerW = getCardInnerW(m);
    }

    const int maxUnitInnerW = 4 * 112 - padX - rightPad;
    const int maxAllowedX = std::max(16, snapWithAnchor(std::max(curInnerW, maxUnitInnerW) - w.w, step, 16));
    w.x = juce::jlimit(16, maxAllowedX, w.x);
    w.y = juce::jlimit(48, 720, snapWithAnchor(w.y, step, 48));
}

void DesignWorkbenchLayoutEngine::syncCardUnitsToWidgets(mimo::data::MimoModManifest& m)
{
    const int padX = m.inputs.empty() ? 0 : 16;
    const int rightPad = m.outputs.empty() ? 24 : 48;
    int maxRight = 0;
    int maxBottom = 0;
    for (const auto& w : m.layout.widgets)
    {
        if (w.control == mimo::data::ControlWidgetKind::VuMeter)
            continue;
        maxRight = std::max(maxRight, w.x + w.w + padX + rightPad);
        maxBottom = std::max(maxBottom, w.y + w.h + 24);
    }
    if (maxRight > m.layout.widthUnits * 112)
        m.layout.widthUnits = juce::jlimit(1, 4, (maxRight + 111) / 112);
    if (maxBottom > m.layout.heightUnits * 100)
        m.layout.heightUnits = juce::jlimit(1, 4, (maxBottom + 99) / 100);
}

void DesignWorkbenchLayoutEngine::placeWidgetWithoutOverlap(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& target,
                                                            int gridStep, int ignoreIdx)
{
    if (!isMovableControl(target))
        return;

    const int step = std::max(16, gridStep);
    const int innerW = getCardInnerW(m);
    const int maxX = std::max(16, innerW - target.w);

    auto hitsAny = [&](const mimo::data::MimoLayoutWidget& cand) noexcept
    {
        for (int i = 0; i < static_cast<int>(m.layout.widgets.size()); ++i)
        {
            if (i == ignoreIdx)
                continue;
            const auto& ex = m.layout.widgets[static_cast<size_t>(i)];
            if (!isMovableControl(ex))
                continue;
            if (widgetsOverlap(cand, ex))
                return true;
        }
        return false;
    };

    if (!hitsAny(target) && target.x >= 16 && target.y >= 48)
        return;

    for (int testY = 48; testY <= 720; testY += step)
    {
        for (int testX = 16; testX <= maxX; testX += step)
        {
            target.x = testX;
            target.y = testY;
            if (!hitsAny(target))
                return;
        }
    }
}

void DesignWorkbenchLayoutEngine::clearSnapGuides(DesignWorkbenchState& st) noexcept
{
    st.showGuideV = false;
    st.showGuideH = false;
    st.guideVLabel.clear();
    st.guideHLabel.clear();
    st.swapHintWidgetIdx = -1;
}

void DesignWorkbenchLayoutEngine::applyMagneticSnapAndGuides(DesignWorkbenchState& st, int movedIdx, int rawX, int rawY)
{
    auto& m = st.currentManifest;
    clearSnapGuides(st);
    if (movedIdx < 0 || movedIdx >= static_cast<int>(m.layout.widgets.size()))
        return;

    auto& w = m.layout.widgets[static_cast<size_t>(movedIdx)];
    const int step = std::max(16, st.gridStepPx);
    w.x = snapWithAnchor(rawX, step, 16);
    w.y = snapWithAnchor(rawY, step, 48);

    const float padX = m.inputs.empty() ? 0.0f : 16.0f;
    const auto cardSz = DesignWorkbenchLogic::computeCanvasCardSize(m, st.previewMode == DesignPreviewMode::StudioExpert);
    const int rightPad = m.outputs.empty() ? 16 : 48;
    const int innerW = std::max(120, static_cast<int>(cardSz.x - padX) - rightPad);
    const int innerH = std::max(100, static_cast<int>(cardSz.y) - 64);

    constexpr int kSnapTol = 12;

    if (st.snapToCenter)
    {
        const int centerTargetX = std::max(16, (innerW - w.w) / 2);
        if (std::abs(rawX - centerTargetX) <= kSnapTol)
        {
            w.x = ((centerTargetX + 4) / 8) * 8;
            st.showGuideV = true;
            st.guideVLocalX = padX + static_cast<float>(w.x) + static_cast<float>(w.w) * 0.5f;
            st.guideVLabel = "Centro X";
        }
        const int centerTargetY = std::max(48, 48 + (innerH - w.h) / 2);
        if (std::abs(rawY - centerTargetY) <= kSnapTol)
        {
            w.y = ((centerTargetY + 4) / 8) * 8;
            st.showGuideH = true;
            st.guideHLocalY = static_cast<float>(w.y) + static_cast<float>(w.h) * 0.5f;
            st.guideHLabel = "Centro Y";
        }
    }

    if (st.snapToElements)
    {
        for (int i = 0; i < static_cast<int>(m.layout.widgets.size()); ++i)
        {
            if (i == movedIdx)
                continue;
            const auto& o = m.layout.widgets[static_cast<size_t>(i)];
            if (!isMovableControl(o))
                continue;

            if (!st.showGuideV)
            {
                const int oCx = o.x + o.w / 2;
                const int candCx = oCx - w.w / 2;
                if (std::abs(rawX - o.x) <= kSnapTol)
                {
                    w.x = o.x;
                    st.showGuideV = true;
                    st.guideVLocalX = padX + static_cast<float>(o.x);
                    st.guideVLabel = "Allinea SX";
                }
                else if (std::abs(rawX - candCx) <= kSnapTol)
                {
                    w.x = candCx;
                    st.showGuideV = true;
                    st.guideVLocalX = padX + static_cast<float>(oCx);
                    st.guideVLabel = "Allinea CX";
                }
                else if (std::abs((rawX + w.w) - (o.x + o.w)) <= kSnapTol)
                {
                    w.x = o.x + o.w - w.w;
                    st.showGuideV = true;
                    st.guideVLocalX = padX + static_cast<float>(o.x + o.w);
                    st.guideVLabel = "Allinea DX";
                }
            }

            if (!st.showGuideH)
            {
                const int oCy = o.y + o.h / 2;
                const int candCy = oCy - w.h / 2;
                if (std::abs(rawY - o.y) <= kSnapTol)
                {
                    w.y = o.y;
                    st.showGuideH = true;
                    st.guideHLocalY = static_cast<float>(o.y);
                    st.guideHLabel = "Allinea Alto";
                }
                else if (std::abs(rawY - candCy) <= kSnapTol)
                {
                    w.y = candCy;
                    st.showGuideH = true;
                    st.guideHLocalY = static_cast<float>(oCy);
                    st.guideHLabel = "Allinea CY";
                }
                else if (std::abs((rawY + w.h) - (o.y + o.h)) <= kSnapTol)
                {
                    w.y = o.y + o.h - w.h;
                    st.showGuideH = true;
                    st.guideHLocalY = static_cast<float>(o.y + o.h);
                    st.guideHLabel = "Allinea Basso";
                }
            }
        }
    }

    // Clamp morbido ai bordi senza perdere un allineamento centrale intenzionale
    const int maxUnitInnerW = 4 * 112 - static_cast<int>(padX) - rightPad;
    w.x = juce::jlimit(16, std::max(16, maxUnitInnerW - w.w), w.x);
    w.y = juce::jlimit(48, 720, w.y);
    if (w.x + w.w > getCardInnerW(m) && m.layout.widthUnits < 4)
        m.layout.widthUnits = juce::jlimit(1, 4, (w.x + w.w + static_cast<int>(padX) + rightPad + 111) / 112);
}

void DesignWorkbenchLayoutEngine::resolveWidgetCollisions(mimo::data::MimoModManifest& m, int movedIdx,
                                                          int& inOutPrevX, int& inOutPrevY,
                                                          int gridStep, int* outSwappedIdx)
{
    if (outSwappedIdx != nullptr)
        *outSwappedIdx = -1;

    const int n = static_cast<int>(m.layout.widgets.size());
    const int step = std::max(16, gridStep);
    const int innerW = getCardInnerW(m);

    if (movedIdx >= 0 && movedIdx < n && isMovableControl(m.layout.widgets[static_cast<size_t>(movedIdx)]))
    {
        const auto& moved = m.layout.widgets[static_cast<size_t>(movedIdx)];
        for (int i = 0; i < n; ++i)
        {
            if (i == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(i)]))
                continue;
            auto& other = m.layout.widgets[static_cast<size_t>(i)];
            if (!widgetsOverlap(moved, other))
                continue;

            auto cand = other;
            cand.x = std::max(16, snapWithAnchor(inOutPrevX, step, 16));
            cand.y = std::max(48, snapWithAnchor(inOutPrevY, step, 48));
            clampAndSnapWidget(m, cand, step);

            bool cleanSwap = !widgetsOverlap(cand, moved);
            if (cleanSwap)
            {
                for (int j = 0; j < n; ++j)
                {
                    if (j == i || j == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(j)]))
                        continue;
                    if (widgetsOverlap(cand, m.layout.widgets[static_cast<size_t>(j)]))
                    {
                        cleanSwap = false;
                        break;
                    }
                }
            }
            if (cleanSwap)
            {
                other.x = cand.x;
                other.y = cand.y;
                inOutPrevX = moved.x;
                inOutPrevY = moved.y;
                if (outSwappedIdx != nullptr)
                    *outSwappedIdx = i;
                break;
            }
        }
    }

    std::vector<int> placed;
    if (movedIdx >= 0 && movedIdx < n && isMovableControl(m.layout.widgets[static_cast<size_t>(movedIdx)]))
        placed.push_back(movedIdx);

    for (int i = 0; i < n; ++i)
    {
        if (i == movedIdx || !isMovableControl(m.layout.widgets[static_cast<size_t>(i)]))
            continue;

        auto& cur = m.layout.widgets[static_cast<size_t>(i)];
        auto hitsPlaced = [&](const mimo::data::MimoLayoutWidget& cand) noexcept
        {
            for (int pi : placed)
                if (widgetsOverlap(cand, m.layout.widgets[static_cast<size_t>(pi)]))
                    return true;
            return false;
        };

        if (hitsPlaced(cur))
        {
            bool found = false;
            const int maxX = std::max(16, innerW - cur.w);
            for (int testY = 48; testY <= 720 && !found; testY += step)
            {
                for (int testX = 16; testX <= maxX && !found; testX += step)
                {
                    auto cand = cur;
                    cand.x = testX;
                    cand.y = testY;
                    if (!hitsPlaced(cand))
                    {
                        cur.x = testX;
                        cur.y = testY;
                        found = true;
                    }
                }
            }
        }
        placed.push_back(i);
    }

    syncCardUnitsToWidgets(m);
}

bool DesignWorkbenchLayoutEngine::applyAlignment(DesignWorkbenchState& st, DesignAlignMode mode)
{
    auto& m = st.currentManifest;
    std::vector<int> movables;
    for (int i = 0; i < static_cast<int>(m.layout.widgets.size()); ++i)
        if (isMovableControl(m.layout.widgets[static_cast<size_t>(i)]))
            movables.push_back(i);

    if (movables.empty())
        return false;

    DesignWorkbenchLogic::pushUndoSnapshot(st);
    const int step = std::max(16, st.gridStepPx);
    const int innerW = getCardInnerW(m);

    if (mode == DesignAlignMode::AutoGrid)
    {
        const int cols = juce::jlimit(2, 4, m.layout.widthUnits + 1);
        int maxW = 64;
        for (int idx : movables)
            maxW = std::max(maxW, m.layout.widgets[static_cast<size_t>(idx)].w);
        const int cellStepX = std::max(step, snapToStep(maxW + 16, step));
        int curX = 16;
        int curY = 48;
        int col = 0;
        int rowMaxH = 80;

        for (int idx : movables)
        {
            auto& w = m.layout.widgets[static_cast<size_t>(idx)];
            w.x = curX;
            w.y = curY;
            rowMaxH = std::max(rowMaxH, w.h);
            col++;
            if (col >= cols)
            {
                col = 0;
                curX = 16;
                curY += std::max(step, snapToStep(rowMaxH + 16, step));
                rowMaxH = 80;
            }
            else
            {
                curX += cellStepX;
            }
        }
        syncCardUnitsToWidgets(m);
        st.isDirty = true;
        return true;
    }

    if (mode == DesignAlignMode::DistributeH || mode == DesignAlignMode::DistributeV)
    {
        if (movables.size() < 2)
            return false;
        if (mode == DesignAlignMode::DistributeH)
        {
            std::sort(movables.begin(), movables.end(), [&](int a, int b) {
                return m.layout.widgets[static_cast<size_t>(a)].x < m.layout.widgets[static_cast<size_t>(b)].x;
            });
            const int firstX = 16;
            const int lastX = std::max(firstX + step, innerW - m.layout.widgets[static_cast<size_t>(movables.back())].w - 16);
            for (size_t k = 0; k < movables.size(); ++k)
            {
                const float t = (movables.size() > 1) ? static_cast<float>(k) / static_cast<float>(movables.size() - 1) : 0.0f;
                auto& w = m.layout.widgets[static_cast<size_t>(movables[k])];
                w.x = snapWithAnchor(firstX + static_cast<int>(std::round(t * static_cast<float>(lastX - firstX))), step, 16);
            }
        }
        else
        {
            std::sort(movables.begin(), movables.end(), [&](int a, int b) {
                return m.layout.widgets[static_cast<size_t>(a)].y < m.layout.widgets[static_cast<size_t>(b)].y;
            });
            int cy = 48;
            for (int idx : movables)
            {
                auto& w = m.layout.widgets[static_cast<size_t>(idx)];
                w.y = cy;
                cy += std::max(step, snapToStep(w.h + 16, step));
            }
        }
        int ox = 16, oy = 48;
        resolveWidgetCollisions(m, movables.front(), ox, oy, step);
        st.isDirty = true;
        return true;
    }

    // Allineamento rispetto al pannello del controllo selezionato (o del primo controllo)
    const int targetIdx = (st.selectedWidgetIdx >= 0 && st.selectedWidgetIdx < static_cast<int>(m.layout.widgets.size())
                           && isMovableControl(m.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)]))
                        ? st.selectedWidgetIdx
                        : movables.front();
    auto& w = m.layout.widgets[static_cast<size_t>(targetIdx)];
    int ox = w.x, oy = w.y;
    const auto cardSz = DesignWorkbenchLogic::computeCanvasCardSize(m, st.previewMode == DesignPreviewMode::StudioExpert);
    const int innerH = std::max(100, static_cast<int>(cardSz.y) - 64);

    switch (mode)
    {
        case DesignAlignMode::Left:    w.x = 16; break;
        case DesignAlignMode::CenterX: w.x = std::max(16, ((innerW - w.w) / 2 / 8) * 8); break;
        case DesignAlignMode::Right:   w.x = std::max(16, snapWithAnchor(innerW - w.w, step, 16)); break;
        case DesignAlignMode::Top:     w.y = 48; break;
        case DesignAlignMode::CenterY: w.y = std::max(48, ((48 + (innerH - w.h) / 2) / 8) * 8); break;
        case DesignAlignMode::Bottom:  w.y = std::max(48, snapWithAnchor(48 + innerH - w.h, step, 48)); break;
        default: break;
    }

    resolveWidgetCollisions(m, targetIdx, ox, oy, step);
    st.selectedWidgetIdx = targetIdx;
    st.isDirty = true;
    return true;
}

} // namespace mimo
