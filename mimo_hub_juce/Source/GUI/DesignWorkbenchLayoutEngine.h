#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/MimoModSchema.h"

namespace mimo
{

struct DesignWorkbenchState;

enum class DesignAlignMode
{
    Left = 0,
    CenterX,
    Right,
    Top,
    CenterY,
    Bottom,
    DistributeH,
    DistributeV,
    AutoGrid
};

// =============================================================================
// DesignWorkbenchLayoutEngine: Griglia Rigida, Smart Snap Guides & Allineamento
// =============================================================================
class DesignWorkbenchLayoutEngine
{
public:
    static int snapToStep(int v, int step) noexcept;
    static bool widgetsOverlap(const mimo::data::MimoLayoutWidget& a, const mimo::data::MimoLayoutWidget& b) noexcept;

    static void clampAndSnapWidget(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& w, int gridStep);
    static void syncCardUnitsToWidgets(mimo::data::MimoModManifest& m);
    static void placeWidgetWithoutOverlap(mimo::data::MimoModManifest& m, mimo::data::MimoLayoutWidget& target,
                                          int gridStep, int ignoreIdx = -1);

    // Consigli di allineamento & magnete centro/elementi durante drag/resize
    static void applyMagneticSnapAndGuides(DesignWorkbenchState& st, int movedIdx, int rawX, int rawY);
    static void clearSnapGuides(DesignWorkbenchState& st) noexcept;

    // Anti-conflitto deterministico (Swap + Reflow + Auto-Espansione card)
    static void resolveWidgetCollisions(mimo::data::MimoModManifest& m, int movedIdx,
                                        int& inOutPrevX, int& inOutPrevY,
                                        int gridStep, int* outSwappedIdx = nullptr);

    // Azioni barra strumenti di allineamento e griglia automatica
    static bool applyAlignment(DesignWorkbenchState& st, DesignAlignMode mode);
};

} // namespace mimo
