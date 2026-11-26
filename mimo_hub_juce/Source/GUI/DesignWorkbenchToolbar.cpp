#include "DesignWorkbenchToolbar.h"
#include "DesignWorkbenchView.h"
#include "DesignWorkbenchLogic.h"
#include "DesignWorkbenchLayoutEngine.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <array>

namespace mimo
{

namespace
{
struct ToolbarRects
{
    // Riga 1: Preview, Dimensioni 1U-4U, Azioni Progetto
    juce::Rectangle<float> previewBtns[3];
    juce::Rectangle<float> wDecBtn, wIncBtn, hDecBtn, hIncBtn;
    juce::Rectangle<float> auditionBtn, resetBtn, saveBtn, copyAiBtn;

    // Riga 2: Editing rapido, Griglia & Snap, Allineamento / Auto-Griglia
    juce::Rectangle<float> undoBtn, redoBtn;
    juce::Rectangle<float> copyBtn, pasteBtn, dupBtn, delBtn;
    juce::Rectangle<float> gridStepBtn, snapCenterBtn, snapElemBtn;
    juce::Rectangle<float> alignBtns[8]; // Left, CX, Right, Top, CY, Bottom, DistH, AutoGrid
};

ToolbarRects computeToolbarRects(const juce::Rectangle<float>& tb) noexcept
{
    ToolbarRects R;
    const float r1y = tb.getY() + 6.0f;
    const float r2y = tb.getY() + 40.0f;
    const float rowH = 26.0f;

    // Riga 1
    float lx = tb.getX() + 6.0f;
    R.previewBtns[0] = { lx, r1y, 56.0f, rowH }; lx += 59.0f;
    R.previewBtns[1] = { lx, r1y, 58.0f, rowH }; lx += 61.0f;
    R.previewBtns[2] = { lx, r1y, 66.0f, rowH }; lx += 72.0f;

    R.wDecBtn = { lx, r1y, 18.0f, rowH };
    R.wIncBtn = { lx + 38.0f, r1y, 18.0f, rowH };
    lx += 62.0f;
    R.hDecBtn = { lx, r1y, 18.0f, rowH };
    R.hIncBtn = { lx + 38.0f, r1y, 18.0f, rowH };

    float rx = tb.getRight() - 6.0f;
    R.copyAiBtn   = { rx - 76.0f, r1y, 76.0f, rowH }; rx -= 80.0f;
    R.saveBtn     = { rx - 80.0f, r1y, 80.0f, rowH }; rx -= 84.0f;
    R.resetBtn    = { rx - 66.0f, r1y, 66.0f, rowH }; rx -= 70.0f;
    R.auditionBtn = { rx - 66.0f, r1y, 66.0f, rowH };

    // Riga 2 (adattiva alla larghezza disponibile)
    const float availW = tb.getWidth() - 12.0f;
    const float gap = (availW < 620.0f) ? 2.0f : 4.0f;
    const float sep = (availW < 620.0f) ? 4.0f : 7.0f;
    float x = tb.getX() + 6.0f;

    R.undoBtn = { x, r2y, 24.0f, rowH }; x += 24.0f + gap;
    R.redoBtn = { x, r2y, 24.0f, rowH }; x += 24.0f + sep;

    R.copyBtn  = { x, r2y, 40.0f, rowH }; x += 40.0f + gap;
    R.pasteBtn = { x, r2y, 44.0f, rowH }; x += 44.0f + gap;
    R.dupBtn   = { x, r2y, 38.0f, rowH }; x += 38.0f + gap;
    R.delBtn   = { x, r2y, 36.0f, rowH }; x += 36.0f + sep;

    R.gridStepBtn   = { x, r2y, 66.0f, rowH }; x += 66.0f + gap;
    R.snapCenterBtn = { x, r2y, 48.0f, rowH }; x += 48.0f + gap;
    R.snapElemBtn   = { x, r2y, 42.0f, rowH }; x += 42.0f + sep;

    const float rem = std::max(140.0f, tb.getRight() - 6.0f - x);
    const float autoW = std::min(58.0f, std::max(40.0f, rem * 0.25f));
    const float eachW = std::max(16.0f, (rem - autoW - 7.0f * gap) / 7.0f);
    for (int i = 0; i < 7; ++i)
    {
        R.alignBtns[i] = { x, r2y, eachW, rowH };
        x += eachW + gap;
    }
    R.alignBtns[7] = { x, r2y, autoW, rowH };
    return R;
}

void drawToolBtn(juce::Graphics& g, juce::Rectangle<float> r, int seed, juce::Colour col, float alpha,
                 const juce::String& text, bool enabled = true, float fontSize = 9.2f)
{
    MiMOLookAndFeel::drawSketchBox(g, r, seed, col, enabled ? alpha : 0.22f,
                                   juce::Colours::transparentBlack, 1.1f, false, MiMOLookAndFeel::paperCard);
    g.setColour(enabled ? MiMOLookAndFeel::fountainInk : MiMOLookAndFeel::inkMuted.withAlpha(0.45f));
    g.setFont(juce::Font(fontSize, juce::Font::bold));
    g.drawText(text, r.toNearestInt(), juce::Justification::centred, true);
}
} // namespace

void DesignWorkbenchToolbar::paint(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& toolbarRect)
{
    const auto& st = DesignWorkbenchView::getState(comp);
    const auto& m = st.currentManifest;
    const juce::Colour famCol = MiMOLookAndFeel::familyColour(m.family);
    const auto R = computeToolbarRects(toolbarRect);

    MiMOLookAndFeel::drawSketchBox(g, toolbarRect, 9400, MiMOLookAndFeel::paperBg, 0.88f, MiMOLookAndFeel::borderSubtle, 1.2f);

    // Riga 1: Preview, Size, Azioni Progetto
    const char* prevLabels[3] = { "Base", "Espansa", "Rock Pi" };
    for (int p = 0; p < 3; ++p)
    {
        const bool active = (static_cast<int>(st.previewMode) == p);
        drawToolBtn(g, R.previewBtns[p], 9410 + p, active ? famCol : MiMOLookAndFeel::paperCard,
                    active ? 0.65f : 0.72f, prevLabels[p], true, 9.5f);
    }

    auto drawUnitStepper = [&](juce::Rectangle<float> decR, juce::Rectangle<float> incR, const juce::String& lbl, int seed)
    {
        drawToolBtn(g, decR, seed, MiMOLookAndFeel::paperCard, 0.75f, "-", true, 10.5f);
        drawToolBtn(g, incR, seed + 1, MiMOLookAndFeel::paperCard, 0.75f, "+", true, 10.5f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.2f, juce::Font::bold));
        g.drawText(lbl, static_cast<int>(decR.getRight()), static_cast<int>(decR.getY()),
                   static_cast<int>(incR.getX() - decR.getRight()), static_cast<int>(decR.getHeight()), juce::Justification::centred);
    };
    drawUnitStepper(R.wDecBtn, R.wIncBtn, juce::String(m.layout.widthUnits) + "U", 9420);
    drawUnitStepper(R.hDecBtn, R.hIncBtn, juce::String(m.layout.heightUnits) + "U", 9422);

    drawToolBtn(g, R.auditionBtn, 9430, MiMOLookAndFeel::familyMix, 0.55f, juce::String::fromUTF8("\xe2\x96\xb6 Prova"), true, 9.5f);
    drawToolBtn(g, R.resetBtn, 9433, MiMOLookAndFeel::alarmRed, 0.25f, "Ripristina", true, 9.5f);
    drawToolBtn(g, R.saveBtn, 9431, st.isDirty ? MiMOLookAndFeel::crayonOchre : famCol, 0.65f,
                st.isDirty ? "Salva *" : "Salva File", true, 9.5f);
    drawToolBtn(g, R.copyAiBtn, 9432, MiMOLookAndFeel::familyInput, 0.48f, "Copia AI", true, 9.5f);

    // Separatore leggero tra le 2 righe
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.5f));
    g.drawLine(toolbarRect.getX() + 6.0f, toolbarRect.getY() + 35.0f, toolbarRect.getRight() - 6.0f, toolbarRect.getY() + 35.0f, 1.0f);

    // Riga 2: Editing rapido, Griglia & Magneti, Allineamento
    const bool hasSel = (st.selectedWidgetIdx >= 0 && st.selectedWidgetIdx < static_cast<int>(m.layout.widgets.size()));
    drawToolBtn(g, R.undoBtn, 9440, MiMOLookAndFeel::paperCard, 0.85f, "<-", !st.undoStack.empty(), 10.5f);
    drawToolBtn(g, R.redoBtn, 9441, MiMOLookAndFeel::paperCard, 0.85f, "->", !st.redoStack.empty(), 10.5f);
    drawToolBtn(g, R.copyBtn, 9442, MiMOLookAndFeel::paperCard, 0.82f, "Copia", hasSel, 8.8f);
    drawToolBtn(g, R.pasteBtn, 9443, MiMOLookAndFeel::paperCard, 0.82f, "Incolla", st.hasClipboardWidget, 8.8f);
    drawToolBtn(g, R.dupBtn, 9444, MiMOLookAndFeel::paperCard, 0.82f, "Dupl", hasSel, 8.8f);
    drawToolBtn(g, R.delBtn, 9445, MiMOLookAndFeel::alarmRed, hasSel ? 0.35f : 0.15f, "Canc", hasSel, 8.8f);

    drawToolBtn(g, R.gridStepBtn, 9446, MiMOLookAndFeel::familyTempo, 0.48f,
                "Griglia:" + juce::String(st.gridStepPx), true, 8.8f);
    drawToolBtn(g, R.snapCenterBtn, 9447, st.snapToCenter ? MiMOLookAndFeel::familyVisual : MiMOLookAndFeel::paperCard,
                st.snapToCenter ? 0.45f : 0.65f, "Centro", true, 8.8f);
    drawToolBtn(g, R.snapElemBtn, 9448, st.snapToElements ? MiMOLookAndFeel::familyInput : MiMOLookAndFeel::paperCard,
                st.snapToElements ? 0.45f : 0.65f, "Snap", true, 8.8f);

    const char* alignLbls[8] = { "|<", "-|-", ">|", "^", "=", "v", "<->", "Auto" };
    for (int i = 0; i < 8; ++i)
    {
        drawToolBtn(g, R.alignBtns[i], 9460 + i,
                    (i == 7) ? famCol : MiMOLookAndFeel::paperCard,
                    (i == 7) ? 0.45f : 0.80f, alignLbls[i], true, 8.8f);
    }
}

bool DesignWorkbenchToolbar::handleMouseDown(MainComponent& comp, const juce::Rectangle<float>& toolbarRect, const juce::Point<float>& pt)
{
    if (!toolbarRect.contains(pt))
        return false;

    auto& st = DesignWorkbenchView::getState(comp);
    auto& m = st.currentManifest;
    const auto R = computeToolbarRects(toolbarRect);

    for (int p = 0; p < 3; ++p)
    {
        if (R.previewBtns[p].contains(pt))
        {
            st.previewMode = static_cast<DesignPreviewMode>(p);
            comp.repaint();
            return true;
        }
    }

    if (R.wDecBtn.contains(pt) || R.wIncBtn.contains(pt) || R.hDecBtn.contains(pt) || R.hIncBtn.contains(pt))
    {
        DesignWorkbenchLogic::pushUndoSnapshot(st);
        if (R.wDecBtn.contains(pt)) m.layout.widthUnits = std::max(1, m.layout.widthUnits - 1);
        if (R.wIncBtn.contains(pt)) m.layout.widthUnits = std::min(4, m.layout.widthUnits + 1);
        if (R.hDecBtn.contains(pt)) m.layout.heightUnits = std::max(1, m.layout.heightUnits - 1);
        if (R.hIncBtn.contains(pt)) m.layout.heightUnits = std::min(4, m.layout.heightUnits + 1);
        int ox = 16, oy = 48;
        DesignWorkbenchLayoutEngine::resolveWidgetCollisions(m, -1, ox, oy, st.gridStepPx);
        st.isDirty = true;
        comp.repaint();
        return true;
    }

    if (R.auditionBtn.contains(pt))
    {
        juce::String msg;
        bool isErr = false;
        DesignWorkbenchLogic::triggerLiveAudition(comp, m, msg, isErr);
        DesignWorkbenchView::setBanner(comp, msg, isErr);
        comp.repaint();
        return true;
    }

    if (R.resetBtn.contains(pt))
    {
        st.pendingResetConfirm = true;
        st.editingFieldId.clear();
        comp.repaint();
        return true;
    }

    if (R.saveBtn.contains(pt))
    {
        DesignWorkbenchView::saveCurrentManifest(comp);
        comp.repaint();
        return true;
    }

    if (R.copyAiBtn.contains(pt))
    {
        juce::SystemClipboard::copyTextToClipboard(DesignWorkbenchLogic::buildAiSpecPrompt(m));
        DesignWorkbenchView::setBanner(comp, juce::String::fromUTF8("Specifica AI copiata negli appunti \xe2\x80\x94 pronta da incollare in Antigravity."), false);
        comp.repaint();
        return true;
    }

    if (R.undoBtn.contains(pt))
    {
        if (DesignWorkbenchLogic::performUndo(st))
            DesignWorkbenchView::setBanner(comp, "Annullato (Undo)", false);
        comp.repaint();
        return true;
    }
    if (R.redoBtn.contains(pt))
    {
        if (DesignWorkbenchLogic::performRedo(st))
            DesignWorkbenchView::setBanner(comp, "Ripristinato (Redo)", false);
        comp.repaint();
        return true;
    }
    if (R.copyBtn.contains(pt))
    {
        if (DesignWorkbenchLogic::copySelectedWidget(st))
            DesignWorkbenchView::setBanner(comp, "Controllo copiato (Ctrl+V per incollare).", false);
        comp.repaint();
        return true;
    }
    if (R.pasteBtn.contains(pt))
    {
        if (DesignWorkbenchLogic::pasteClipboardWidget(st) >= 0)
            DesignWorkbenchView::setBanner(comp, "Controllo incollato senza sovrapposizioni.", false);
        comp.repaint();
        return true;
    }
    if (R.dupBtn.contains(pt))
    {
        if (DesignWorkbenchLogic::duplicateSelectedWidget(st) >= 0)
            DesignWorkbenchView::setBanner(comp, "Controllo duplicato.", false);
        comp.repaint();
        return true;
    }
    if (R.delBtn.contains(pt) && st.selectedWidgetIdx >= 0)
    {
        DesignWorkbenchLogic::pushUndoSnapshot(st);
        DesignWorkbenchLogic::removeWidgetAndCleanup(m, st.selectedWidgetIdx);
        st.selectedWidgetIdx = -1;
        st.inspectorOnModule = true;
        st.isDirty = true;
        comp.repaint();
        return true;
    }

    if (R.gridStepBtn.contains(pt))
    {
        st.gridStepPx = (st.gridStepPx == 16) ? 24 : (st.gridStepPx == 24 ? 32 : 16);
        DesignWorkbenchView::setBanner(comp, "Passo griglia impostato a " + juce::String(st.gridStepPx) + " px.", false);
        comp.repaint();
        return true;
    }
    if (R.snapCenterBtn.contains(pt))
    {
        st.snapToCenter = !st.snapToCenter;
        comp.repaint();
        return true;
    }
    if (R.snapElemBtn.contains(pt))
    {
        st.snapToElements = !st.snapToElements;
        comp.repaint();
        return true;
    }

    constexpr std::array<DesignAlignMode, 8> kAlignModes = {
        DesignAlignMode::Left, DesignAlignMode::CenterX, DesignAlignMode::Right,
        DesignAlignMode::Top, DesignAlignMode::CenterY, DesignAlignMode::Bottom,
        DesignAlignMode::DistributeH, DesignAlignMode::AutoGrid
    };
    for (int i = 0; i < 8; ++i)
    {
        if (R.alignBtns[i].contains(pt))
        {
            if (DesignWorkbenchLayoutEngine::applyAlignment(st, kAlignModes[static_cast<size_t>(i)]))
                DesignWorkbenchView::setBanner(comp, i == 7 ? "Controlli riordinati sulla griglia." : "Allineamento applicato.", false);
            comp.repaint();
            return true;
        }
    }

    return true;
}

} // namespace mimo
