#include "DesignWorkbenchView.h"
#include "DesignWorkbenchLogic.h"
#include "DesignWorkbenchInspector.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "ThemeManager.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
constexpr float kLeftColW  = 248.0f;
constexpr float kRightColW = 296.0f;

struct WorkbenchLayoutRects
{
    juce::Rectangle<float> panel;
    juce::Rectangle<float> leftCol;
    juce::Rectangle<float> centerCol;
    juce::Rectangle<float> rightCol;

    juce::Rectangle<float> newModBtn;
    juce::Rectangle<float> listArea;
    juce::Rectangle<float> bricksArea;

    juce::Rectangle<float> toolbar;
    juce::Rectangle<float> previewBtns[3];
    juce::Rectangle<float> wDecBtn, wIncBtn, hDecBtn, hIncBtn;
    juce::Rectangle<float> auditionBtn;
    juce::Rectangle<float> saveBtn, copyAiBtn;
    juce::Rectangle<float> stageArea;

    juce::Rectangle<float> inspectorTabMod;
    juce::Rectangle<float> inspectorTabCtrl;
    juce::Rectangle<float> inspectorBody;
};

WorkbenchLayoutRects computeLayout(const MainComponent& comp) noexcept
{
    WorkbenchLayoutRects L;
    const float w = static_cast<float>(comp.getWidth());
    const float h = static_cast<float>(comp.getHeight());
    L.panel = { 12.0f, 12.0f, std::max(640.0f, w - 24.0f), std::max(400.0f, h - 72.0f) };

    L.leftCol   = { L.panel.getX() + 10.0f, L.panel.getY() + 10.0f, kLeftColW, L.panel.getHeight() - 20.0f };
    L.rightCol  = { L.panel.getRight() - kRightColW - 10.0f, L.panel.getY() + 10.0f, kRightColW, L.panel.getHeight() - 20.0f };
    const float centerX = L.leftCol.getRight() + 10.0f;
    const float centerW = std::max(260.0f, L.rightCol.getX() - centerX - 10.0f);
    L.centerCol = { centerX, L.panel.getY() + 10.0f, centerW, L.panel.getHeight() - 20.0f };

    L.newModBtn  = { L.leftCol.getRight() - 80.0f, L.leftCol.getY() + 8.0f, 72.0f, 24.0f };
    const float bricksH = 228.0f;
    L.listArea   = { L.leftCol.getX() + 6.0f, L.leftCol.getY() + 38.0f, L.leftCol.getWidth() - 12.0f,
                     std::max(100.0f, L.leftCol.getHeight() - 48.0f - bricksH) };
    L.bricksArea = { L.leftCol.getX() + 6.0f, L.listArea.getBottom() + 8.0f, L.leftCol.getWidth() - 12.0f, bricksH - 8.0f };

    L.toolbar = { L.centerCol.getX(), L.centerCol.getY(), L.centerCol.getWidth(), 72.0f };
    // Riga 1 toolbar: Preview switches + Size steppers
    const float r1y = L.toolbar.getY() + 6.0f;
    L.previewBtns[0] = { L.toolbar.getX() + 8.0f,   r1y, 88.0f, 26.0f };
    L.previewBtns[1] = { L.toolbar.getX() + 100.0f, r1y, 76.0f, 26.0f };
    L.previewBtns[2] = { L.toolbar.getX() + 180.0f, r1y, 96.0f, 26.0f };

    const float rx = L.toolbar.getRight() - 8.0f;
    L.hIncBtn = { rx - 22.0f, r1y, 22.0f, 26.0f };
    L.hDecBtn = { rx - 66.0f, r1y, 22.0f, 26.0f };
    L.wIncBtn = { rx - 102.0f, r1y, 22.0f, 26.0f };
    L.wDecBtn = { rx - 146.0f, r1y, 22.0f, 26.0f };

    // Riga 2 toolbar: Prova Suono Live + Salva + Copia AI
    const float r2y = L.toolbar.getY() + 38.0f;
    L.auditionBtn = { L.toolbar.getX() + 8.0f, r2y, 134.0f, 28.0f };
    L.copyAiBtn   = { L.toolbar.getRight() - 168.0f, r2y, 160.0f, 28.0f };
    L.saveBtn     = { L.copyAiBtn.getX() - 172.0f, r2y, 164.0f, 28.0f };

    L.stageArea = { L.centerCol.getX(), L.toolbar.getBottom() + 8.0f, L.centerCol.getWidth(),
                    std::max(120.0f, L.centerCol.getBottom() - L.toolbar.getBottom() - 8.0f) };

    L.inspectorTabMod  = { L.rightCol.getX() + 8.0f, L.rightCol.getY() + 34.0f, (L.rightCol.getWidth() - 22.0f) * 0.5f, 24.0f };
    L.inspectorTabCtrl = { L.inspectorTabMod.getRight() + 6.0f, L.rightCol.getY() + 34.0f, L.inspectorTabMod.getWidth(), 24.0f };
    L.inspectorBody    = { L.rightCol.getX() + 8.0f, L.rightCol.getY() + 64.0f, L.rightCol.getWidth() - 16.0f,
                           std::max(100.0f, L.rightCol.getHeight() - 72.0f) };
    return L;
}

juce::Rectangle<float> getCardRectOnStage(const MainComponent& comp, const WorkbenchLayoutRects& L) noexcept
{
    const auto& st = DesignWorkbenchView::getState(comp);
    const bool showExp = (st.previewMode == DesignPreviewMode::StudioExpert);
    const auto sz = DesignWorkbenchLogic::computeCanvasCardSize(st.currentManifest, showExp);
    const float cx = std::round((L.stageArea.getCentreX() - sz.x * 0.5f) / 8.0f) * 8.0f;
    const float cy = std::round((L.stageArea.getCentreY() - sz.y * 0.5f) / 8.0f) * 8.0f;
    return { cx, cy, sz.x, sz.y };
}

juce::Rectangle<float> getWidgetRectOnStage(const MainComponent& comp, const juce::Rectangle<float>& cardRect,
                                            const mimo::data::MimoLayoutWidget& w) noexcept
{
    const auto& st = DesignWorkbenchView::getState(comp);
    if (w.control == mimo::data::ControlWidgetKind::VuMeter)
        return { cardRect.getX() + 16.0f, cardRect.getBottom() - 12.0f, cardRect.getWidth() - 32.0f, 6.0f };
    const float padX = st.currentManifest.inputs.empty() ? 0.0f : 16.0f;
    return { cardRect.getX() + static_cast<float>(w.x) + padX,
             cardRect.getY() + static_cast<float>(w.y),
             static_cast<float>(w.w),
             static_cast<float>(w.h) };
}

juce::Rectangle<float> getResizeHandleRect(const juce::Rectangle<float>& wb) noexcept
{
    return { wb.getRight() - 10.0f, wb.getBottom() - 10.0f, 10.0f, 10.0f };
}

struct BrickPaletteSpec
{
    mimo::data::ControlWidgetKind kind;
    const char* label;
};

const std::array<BrickPaletteSpec, 9>& getBrickPalette() noexcept
{
    static const std::array<BrickPaletteSpec, 9> kBricks = {{
        { mimo::data::ControlWidgetKind::Knob,       "Manopola" },
        { mimo::data::ControlWidgetKind::Slider,     "Slider" },
        { mimo::data::ControlWidgetKind::Toggle,     "Toggle" },
        { mimo::data::ControlWidgetKind::Dropdown,   "Tendina" },
        { mimo::data::ControlWidgetKind::LcdNumeric, "LCD Num" },
        { mimo::data::ControlWidgetKind::Waveform,   "Waveform" },
        { mimo::data::ControlWidgetKind::DrumPad,    "Pad" },
        { mimo::data::ControlWidgetKind::VuMeter,    "VU-Meter" },
        { mimo::data::ControlWidgetKind::GroupBox,   "Gruppo" }
    }};
    return kBricks;
}

juce::Rectangle<float> getBrickCellBounds(const juce::Rectangle<float>& bricksArea, int idx) noexcept
{
    const float topY = bricksArea.getY() + 24.0f;
    const float colW = (bricksArea.getWidth() - 6.0f) * 0.5f;
    const int col = idx % 2;
    const int row = idx / 2;
    return { bricksArea.getX() + static_cast<float>(col) * (colW + 6.0f),
             topY + static_cast<float>(row) * 34.0f, colW, 28.0f };
}

juce::Rectangle<float> getFamilyPickerCellBounds(const WorkbenchLayoutRects& L, int famIdx) noexcept
{
    const float px = L.leftCol.getX() + 10.0f;
    const float py = L.leftCol.getY() + 38.0f;
    const float cw = (L.leftCol.getWidth() - 26.0f) * 0.5f;
    return { px + static_cast<float>(famIdx % 2) * (cw + 6.0f), py + static_cast<float>(famIdx / 2) * 34.0f, cw, 28.0f };
}

void ensureInitialManifestLoaded(MainComponent& comp)
{
    auto& st = DesignWorkbenchView::getState(comp);
    if (st.hasLoadedManifest)
        return;
    const auto list = DesignWorkbenchLogic::buildModuleList(comp);
    if (!list.empty())
    {
        st.currentManifest = DesignWorkbenchLogic::loadOrSynthesizeManifest(comp, list.front().id);
        st.selectedCatalogIdx = 0;
    }
    else
    {
        st.currentManifest = DesignWorkbenchLogic::createTemplateManifest(mimo::ModuleFamily::Instrument);
    }
    st.hasLoadedManifest = true;
    st.isDirty = false;
}

void setBanner(MainComponent& comp, const juce::String& text, bool isError)
{
    auto& st = DesignWorkbenchView::getState(comp);
    st.feedbackText = text;
    st.feedbackIsError = isError;
    st.feedbackExpireSec = juce::Time::getMillisecondCounterHiRes() * 0.001 + 4.5;
}

void drawRockPiPreview(juce::Graphics& g, const juce::Rectangle<float>& stage, const mimo::data::MimoModManifest& m)
{
    const juce::Colour famCol = MiMOLookAndFeel::familyColour(m.family);
    const float chassisW = std::min(stage.getWidth() - 32.0f, 540.0f);
    const float chassisH = std::min(stage.getHeight() - 32.0f, 390.0f);
    const juce::Rectangle<float> chassis(stage.getCentreX() - chassisW * 0.5f, stage.getCentreY() - chassisH * 0.5f, chassisW, chassisH);

    MiMOLookAndFeel::drawSketchBox(g, chassis, 9301, juce::Colour(0xFF1F242D), 0.96f, MiMOLookAndFeel::fountainInk, 2.0f);

    g.setColour(juce::Colour(0xFFEAF0F6));
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("ROCK PI 4 \xe2\x80\x94 Display SPI 3.5\" (480\xc3\x97" "320)"),
               static_cast<int>(chassis.getX() + 14), static_cast<int>(chassis.getY() + 8),
               static_cast<int>(chassis.getWidth() - 28), 18, juce::Justification::centredLeft);

    const juce::Rectangle<float> lcd(chassis.getX() + 16.0f, chassis.getY() + 30.0f, chassis.getWidth() - 32.0f, chassis.getHeight() - 108.0f);
    g.setColour(juce::Colour(0xFF11151C));
    g.fillRoundedRectangle(lcd, 6.0f);
    g.setColour(famCol);
    g.drawRoundedRectangle(lcd, 6.0f, 1.8f);

    // Header LCD
    g.setColour(famCol.withAlpha(0.22f));
    g.fillRoundedRectangle(lcd.getX() + 2.0f, lcd.getY() + 2.0f, lcd.getWidth() - 4.0f, 28.0f, 4.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(m.name + "  [" + ThemeManager::getFamilyBadge(m.family) + "]",
               static_cast<int>(lcd.getX() + 10), static_cast<int>(lcd.getY() + 5),
               static_cast<int>(lcd.getWidth() - 20), 22, juce::Justification::centredLeft, true);

    // Griglia 2x4 Macro (fino a 8 Macro Rock Pi)
    const float cellW = (lcd.getWidth() - 30.0f) / 4.0f;
    const float cellH = (lcd.getHeight() - 46.0f) / 2.0f;
    for (int i = 0; i < 8; ++i)
    {
        const int col = i % 4;
        const int row = i / 4;
        const juce::Rectangle<float> cell(lcd.getX() + 6.0f + static_cast<float>(col) * (cellW + 6.0f),
                                          lcd.getY() + 36.0f + static_cast<float>(row) * (cellH + 6.0f),
                                          cellW, cellH);
        const bool hasMacro = (i < m.rockpiMacros.size());
        g.setColour(hasMacro ? juce::Colour(0xFF1D2430) : juce::Colour(0xFF161A22));
        g.fillRoundedRectangle(cell, 4.0f);
        g.setColour(hasMacro ? famCol.withAlpha(0.65f) : juce::Colour(0xFF283040));
        g.drawRoundedRectangle(cell, 4.0f, 1.0f);

        if (hasMacro)
        {
            const auto* ps = m.findParameter(m.rockpiMacros[i]);
            const juce::String lbl = ps ? ps->label : m.rockpiMacros[i];
            const juce::String valTxt = ps ? (juce::String(ps->defaultVal, ps->defaultVal >= 10.0f ? 0 : 1) + " " + ps->unit) : "-";
            g.setColour(famCol);
            g.setFont(juce::Font(9.0f, juce::Font::bold));
            g.drawText("M" + juce::String(i + 1), static_cast<int>(cell.getX() + 6), static_cast<int>(cell.getY() + 4), 24, 12, juce::Justification::centredLeft);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText(lbl, static_cast<int>(cell.getX() + 6), static_cast<int>(cell.getY() + 20), static_cast<int>(cell.getWidth() - 12), 18, juce::Justification::centredLeft, true);
            g.setColour(juce::Colour(0xFF9FB0C8));
            g.setFont(juce::Font(11.5f, juce::Font::plain));
            g.drawText(valTxt, static_cast<int>(cell.getX() + 6), static_cast<int>(cell.getBottom() - 24), static_cast<int>(cell.getWidth() - 12), 18, juce::Justification::centredLeft, true);
        }
        else
        {
            g.setColour(juce::Colour(0xFF556278));
            g.setFont(juce::Font(9.5f, juce::Font::plain));
            g.drawText("M" + juce::String(i + 1) + " libero", cell.toNearestInt(), juce::Justification::centred);
        }
    }

    // 3 Encoder + 5 Tasti fisici sotto lo schermo
    const float hwY = lcd.getBottom() + 14.0f;
    for (int e = 0; e < 3; ++e)
    {
        const float ex = chassis.getX() + 42.0f + static_cast<float>(e) * 62.0f;
        g.setColour(juce::Colour(0xFF333B4A));
        g.fillEllipse(ex - 16.0f, hwY, 32.0f, 32.0f);
        g.setColour(famCol);
        g.drawEllipse(ex - 16.0f, hwY, 32.0f, 32.0f, 1.6f);
        g.drawLine(ex, hwY + 16.0f, ex, hwY + 5.0f, 2.0f);
    }
    for (int b = 0; b < 5; ++b)
    {
        const float bx = chassis.getRight() - 220.0f + static_cast<float>(b) * 40.0f;
        const juce::Rectangle<float> btnR(bx, hwY + 4.0f, 28.0f, 24.0f);
        g.setColour(b == 0 ? famCol : juce::Colour(0xFF2B323F));
        g.fillRoundedRectangle(btnR, 4.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("S" + juce::String(b + 1), btnR.toNearestInt(), juce::Justification::centred);
    }
}
} // namespace

DesignWorkbenchState& DesignWorkbenchView::getState(MainComponent& comp) noexcept
{
    return comp.designState;
}

const DesignWorkbenchState& DesignWorkbenchView::getState(const MainComponent& comp) noexcept
{
    return comp.designState;
}

void DesignWorkbenchView::paint(juce::Graphics& g, MainComponent& comp)
{
    ensureInitialManifestLoaded(comp);
    const auto L = computeLayout(comp);
    const auto& m = comp.designState.currentManifest;
    const juce::Colour famCol = MiMOLookAndFeel::familyColour(m.family);
    const bool showExpert = (comp.designState.previewMode == DesignPreviewMode::StudioExpert);

    MiMOLookAndFeel::drawSketchBox(g, L.panel, 9100, MiMOLookAndFeel::paperCard, 0.95f,
                                   MiMOLookAndFeel::borderSubtle, 1.5f, false, MiMOLookAndFeel::paperCard);

    // =========================================================================
    // COLONNA SINISTRA: Moduli & Mattoncini
    // =========================================================================
    MiMOLookAndFeel::drawSketchBox(g, L.leftCol, 9101, MiMOLookAndFeel::paperBg, 0.90f, MiMOLookAndFeel::borderSubtle, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText("MODULI", static_cast<int>(L.leftCol.getX() + 10), static_cast<int>(L.leftCol.getY() + 8), 110, 24, juce::Justification::centredLeft);

    MiMOLookAndFeel::drawSketchBox(g, L.newModBtn, 9102, famCol, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.8f, juce::Font::bold));
    g.drawText(comp.designState.newModPickerOpen ? "Chiudi" : "+ Nuovo", L.newModBtn.toNearestInt(), juce::Justification::centred);

    if (comp.designState.newModPickerOpen)
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("Scegli Famiglia Template:", static_cast<int>(L.leftCol.getX() + 10), static_cast<int>(L.leftCol.getY() + 22), 180, 16, juce::Justification::centredLeft);
        for (int fi = 0; fi < 6; ++fi)
        {
            const auto fam = static_cast<mimo::ModuleFamily>(fi);
            const auto r = getFamilyPickerCellBounds(L, fi);
            MiMOLookAndFeel::drawSketchBox(g, r, 9110 + fi, MiMOLookAndFeel::familyColour(fam), 0.65f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(ThemeManager::getFamilyBadge(fam), r.toNearestInt(), juce::Justification::centred, true);
        }
    }
    else
    {
        const auto list = DesignWorkbenchLogic::buildModuleList(comp);
        g.saveState();
        g.reduceClipRegion(L.listArea.toNearestInt());
        float iy = L.listArea.getY() - comp.designState.leftScrollY;
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& entry = list[i];
            const juce::Rectangle<float> row(L.leftCol.getX() + 8.0f, iy, L.leftCol.getWidth() - 16.0f, 34.0f);
            if (row.getBottom() >= L.listArea.getY() && row.getY() <= L.listArea.getBottom())
            {
                const bool sel = (entry.id == m.id);
                const juce::Colour ec = MiMOLookAndFeel::familyColour(entry.family);
                MiMOLookAndFeel::drawSketchBox(g, row, 9200 + static_cast<int>(i), sel ? ec : MiMOLookAndFeel::paperCard,
                                               sel ? 0.55f : 0.72f);
                g.setColour(ec);
                g.fillEllipse(row.getX() + 8.0f, row.getCentreY() - 4.0f, 8.0f, 8.0f);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(10.8f, sel ? juce::Font::bold : juce::Font::plain));
                g.drawText(entry.name, static_cast<int>(row.getX() + 22), static_cast<int>(row.getY() + 3),
                           static_cast<int>(row.getWidth() - 56), 15, juce::Justification::centredLeft, true);
                g.setColour(MiMOLookAndFeel::inkMuted);
                g.setFont(juce::Font(8.8f, juce::Font::plain));
                g.drawText(entry.isNativeMimoMod ? ".mimomod V4" : entry.subtitle,
                           static_cast<int>(row.getX() + 22), static_cast<int>(row.getY() + 17),
                           static_cast<int>(row.getWidth() - 30), 13, juce::Justification::centredLeft, true);
            }
            iy += 38.0f;
        }
        g.restoreState();
    }

    // Mattoncini Standard UI
    g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.35f));
    g.drawLine(L.bricksArea.getX(), L.bricksArea.getY() - 4.0f, L.bricksArea.getRight(), L.bricksArea.getY() - 4.0f, 1.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("MATTONCINI UI (Click +)", static_cast<int>(L.bricksArea.getX() + 2), static_cast<int>(L.bricksArea.getY()),
               static_cast<int>(L.bricksArea.getWidth()), 20, juce::Justification::centredLeft);
    const auto& bricks = getBrickPalette();
    for (int i = 0; i < static_cast<int>(bricks.size()); ++i)
    {
        const auto cell = getBrickCellBounds(L.bricksArea, i);
        MiMOLookAndFeel::drawSketchBox(g, cell, 9350 + i, famCol, 0.25f, juce::Colours::transparentBlack, 1.1f, false, MiMOLookAndFeel::paperCard);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("+ " + juce::String(bricks[static_cast<size_t>(i)].label), cell.toNearestInt(), juce::Justification::centred);
    }

    // =========================================================================
    // COLONNA CENTRALE: Toolbar & Banco a Griglia 8px / Rock Pi 3.5"
    // =========================================================================
    MiMOLookAndFeel::drawSketchBox(g, L.toolbar, 9400, MiMOLookAndFeel::paperBg, 0.85f, MiMOLookAndFeel::borderSubtle, 1.2f);

    const char* prevLabels[3] = { "Studio Base", "Espansa", "Rock Pi 3.5\"" };
    for (int p = 0; p < 3; ++p)
    {
        const bool active = (static_cast<int>(comp.designState.previewMode) == p);
        MiMOLookAndFeel::drawSketchBox(g, L.previewBtns[p], 9410 + p, active ? famCol : MiMOLookAndFeel::paperCard, active ? 0.65f : 0.70f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.0f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(prevLabels[p], L.previewBtns[p].toNearestInt(), juce::Justification::centred);
    }

    auto drawStepPair = [&](juce::Rectangle<float> decR, juce::Rectangle<float> incR, const juce::String& label, int seed)
    {
        MiMOLookAndFeel::drawSketchBox(g, decR, seed, MiMOLookAndFeel::paperCard, 0.75f);
        MiMOLookAndFeel::drawSketchBox(g, incR, seed + 1, MiMOLookAndFeel::paperCard, 0.75f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        g.drawText("-", decR.toNearestInt(), juce::Justification::centred);
        g.drawText("+", incR.toNearestInt(), juce::Justification::centred);
        g.drawText(label, static_cast<int>(decR.getRight()), static_cast<int>(decR.getY()),
                   static_cast<int>(incR.getX() - decR.getRight()), static_cast<int>(decR.getHeight()), juce::Justification::centred);
    };
    drawStepPair(L.wDecBtn, L.wIncBtn, juce::String(m.layout.widthUnits) + "U", 9420);
    drawStepPair(L.hDecBtn, L.hIncBtn, juce::String(m.layout.heightUnits) + "U", 9422);

    MiMOLookAndFeel::drawSketchBox(g, L.auditionBtn, 9430, MiMOLookAndFeel::familyMix, 0.55f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\xe2\x96\xb6 Prova Suono Live"), L.auditionBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, L.saveBtn, 9431, comp.designState.isDirty ? MiMOLookAndFeel::crayonOchre : famCol, 0.62f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText(comp.designState.isDirty ? "Salva Modifiche *" : "Salva su File", L.saveBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, L.copyAiBtn, 9432, MiMOLookAndFeel::familyInput, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("Copia Specifica per AI", L.copyAiBtn.toNearestInt(), juce::Justification::centred);

    // Stage area
    MiMOLookAndFeel::drawSketchBox(g, L.stageArea, 9450, MiMOLookAndFeel::paperBg, 0.94f, MiMOLookAndFeel::borderSubtle, 1.2f);

    if (comp.designState.previewMode == DesignPreviewMode::RockPi35)
    {
        drawRockPiPreview(g, L.stageArea, m);
    }
    else
    {
        const auto cardRect = getCardRectOnStage(comp, L);

        // Griglia vincolata 8px visibile nell'area banco
        g.saveState();
        g.reduceClipRegion(L.stageArea.reduced(2.0f).toNearestInt());
        g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.11f));
        for (float gx = cardRect.getX() - 48.0f; gx <= cardRect.getRight() + 48.0f; gx += 8.0f)
            g.drawVerticalLine(static_cast<int>(gx), L.stageArea.getY() + 4.0f, L.stageArea.getBottom() - 4.0f);
        for (float gy = cardRect.getY() - 48.0f; gy <= cardRect.getBottom() + 48.0f; gy += 8.0f)
            g.drawHorizontalLine(static_cast<int>(gy), L.stageArea.getX() + 4.0f, L.stageArea.getRight() - 4.0f);

        // Card del Modulo con testata fissa obbligatoria
        MiMOLookAndFeel::drawNeutralFamilyCard(g, cardRect, 9500, m.family, famCol, false, false, juce::Colours::transparentBlack);

        // LED + Titolo + Badge Famiglia
        g.setColour(MiMOLookAndFeel::familyMix);
        g.fillEllipse(cardRect.getX() + 11.0f, cardRect.getY() + 12.0f, 9.0f, 9.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText(m.name, static_cast<int>(cardRect.getX() + 26), static_cast<int>(cardRect.getY() + 7),
                   static_cast<int>(cardRect.getWidth() - 90), 18, juce::Justification::centredLeft, true);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(ThemeManager::getFamilyBadge(m.family) + juce::String::fromUTF8(showExpert ? " \xe2\x80\xa2 ESPERTO" : " \xe2\x80\xa2 BASE"),
                   static_cast<int>(cardRect.getX() + 26), static_cast<int>(cardRect.getY() + 23),
                   static_cast<int>(cardRect.getWidth() - 90), 13, juce::Justification::centredLeft, true);

        // Porte Input & Output con forme canoniche inviolabili
        for (size_t i = 0; i < m.inputs.size(); ++i)
        {
            const float py = cardRect.getY() + 48.0f + static_cast<float>(i) * 24.0f;
            MiMOLookAndFeel::drawPinJack(g, { cardRect.getX(), py }, 5.5f, m.inputs[i].shapeType, famCol);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.78f));
            g.setFont(juce::Font(7.8f, juce::Font::bold));
            g.drawText(m.inputs[i].label.isNotEmpty() ? m.inputs[i].label : m.inputs[i].kind.toUpperCase(),
                       static_cast<int>(cardRect.getX() + 8), static_cast<int>(py - 7.0f), 36, 14, juce::Justification::centredLeft, true);
        }
        for (size_t i = 0; i < m.outputs.size(); ++i)
        {
            const float py = cardRect.getY() + 48.0f + static_cast<float>(i) * 24.0f;
            MiMOLookAndFeel::drawPinJack(g, { cardRect.getRight(), py }, 5.5f, m.outputs[i].shapeType, famCol);
            g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.78f));
            g.setFont(juce::Font(7.8f, juce::Font::bold));
            g.drawText(m.outputs[i].label.isNotEmpty() ? m.outputs[i].label : m.outputs[i].kind.toUpperCase(),
                       static_cast<int>(cardRect.getRight() - 44), static_cast<int>(py - 7.0f), 36, 14, juce::Justification::centredRight, true);
        }

        // Widget su griglia 8px
        for (size_t wi = 0; wi < m.layout.widgets.size(); ++wi)
        {
            const auto& w = m.layout.widgets[wi];
            const auto* ps = w.paramKey.isNotEmpty() ? m.findParameter(w.paramKey) : nullptr;
            if (!showExpert && ps != nullptr && ps->tier == mimo::data::ParamTier::Expert)
                continue;

            const auto wb = getWidgetRectOnStage(comp, cardRect, w);
            const juce::String lbl = w.label.isNotEmpty() ? w.label : (ps ? ps->label : w.id);
            const float normVal = (ps && ps->maxVal > ps->minVal) ? ((ps->defaultVal - ps->minVal) / (ps->maxVal - ps->minVal)) : 0.5f;
            const juce::String valStr = ps ? (juce::String(ps->defaultVal, ps->defaultVal >= 10.0f ? 0 : 1) + " " + ps->unit) : "";

            using K = mimo::data::ControlWidgetKind;
            if (w.control == K::Knob)
            {
                MiMOLookAndFeel::drawCrayonKnob(g, wb, normVal, famCol, lbl, valStr, 9600 + static_cast<int>(wi));
            }
            else if (w.control == K::VuMeter)
            {
                g.setColour(MiMOLookAndFeel::paperBg);
                g.fillRoundedRectangle(wb, 3.0f);
                g.setColour(MiMOLookAndFeel::familyMix.withAlpha(0.75f));
                g.fillRoundedRectangle(wb.withWidth(wb.getWidth() * 0.45f), 3.0f);
            }
            else if (w.control == K::GroupBox)
            {
                g.setColour(famCol.withAlpha(0.16f));
                g.fillRoundedRectangle(wb, 5.0f);
                g.setColour(famCol.withAlpha(0.70f));
                g.drawRoundedRectangle(wb, 5.0f, 1.2f);
            }
            else
            {
                MiMOLookAndFeel::drawSketchBox(g, wb, 9650 + static_cast<int>(wi), famCol, 0.25f, juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperBg);
                g.setColour(MiMOLookAndFeel::fountainInk);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(lbl, wb.toNearestInt(), juce::Justification::centred, true);
            }

            if (ps && ps->modulatable && w.control != K::VuMeter)
            {
                MiMOLookAndFeel::drawPinJack(g, { wb.getCentreX(), wb.getBottom() + 4.0f }, 4.5f,
                                             PinShapeType::ModulationTri, MiMOLookAndFeel::familyInput);
            }

            if (static_cast<int>(wi) == comp.designState.selectedWidgetIdx)
            {
                g.setColour(MiMOLookAndFeel::focusRing);
                g.drawRoundedRectangle(wb.expanded(2.0f), 4.0f, 2.0f);
                if (w.control != K::VuMeter)
                {
                    const auto rh = getResizeHandleRect(wb);
                    g.fillRect(rh);
                }
            }
        }
        g.restoreState();
    }

    // Banner conferma o warning / dirty confirm
    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (comp.designState.pendingDiscardConfirm)
    {
        const juce::Rectangle<float> ban(L.stageArea.getX() + 12.0f, L.stageArea.getBottom() - 40.0f, L.stageArea.getWidth() - 24.0f, 32.0f);
        MiMOLookAndFeel::drawSketchBox(g, ban, 9701, MiMOLookAndFeel::crayonOchre, 0.85f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("Modifiche non salvate: riclicca il modulo per confermare lo scarto o premi Salva.",
                   ban.toNearestInt(), juce::Justification::centred, true);
    }
    else if (comp.designState.feedbackText.isNotEmpty() && nowSec < comp.designState.feedbackExpireSec)
    {
        const juce::Rectangle<float> ban(L.stageArea.getX() + 12.0f, L.stageArea.getBottom() - 40.0f, L.stageArea.getWidth() - 24.0f, 32.0f);
        MiMOLookAndFeel::drawSketchBox(g, ban, 9702,
                                       comp.designState.feedbackIsError ? MiMOLookAndFeel::alarmRed : MiMOLookAndFeel::familyMix, 0.78f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(comp.designState.feedbackText, ban.toNearestInt(), juce::Justification::centred, true);
    }

    // =========================================================================
    // COLONNA DESTRA: Inspector (V4.3.2 base + completamento in V4.3.3)
    // =========================================================================
    MiMOLookAndFeel::drawSketchBox(g, L.rightCol, 9800, MiMOLookAndFeel::paperBg, 0.90f, MiMOLookAndFeel::borderSubtle, 1.2f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText("INSPECTOR", static_cast<int>(L.rightCol.getX() + 10), static_cast<int>(L.rightCol.getY() + 8), 160, 22, juce::Justification::centredLeft);

    const bool onMod = comp.designState.inspectorOnModule || comp.designState.selectedWidgetIdx < 0;
    MiMOLookAndFeel::drawSketchBox(g, L.inspectorTabMod, 9801, onMod ? famCol : MiMOLookAndFeel::paperCard, onMod ? 0.55f : 0.70f);
    MiMOLookAndFeel::drawSketchBox(g, L.inspectorTabCtrl, 9802, !onMod ? famCol : MiMOLookAndFeel::paperCard, !onMod ? 0.55f : 0.70f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.2f, juce::Font::bold));
    g.drawText("Modulo", L.inspectorTabMod.toNearestInt(), juce::Justification::centred);
    g.drawText("Controllo", L.inspectorTabCtrl.toNearestInt(), juce::Justification::centred);

    DesignWorkbenchInspector::paint(g, comp, L.inspectorBody);
}

bool DesignWorkbenchView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e)
{
    juce::ignoreUnused(e);
    ensureInitialManifestLoaded(comp);
    const auto L = computeLayout(comp);
    auto& st = comp.designState;
    auto& m = st.currentManifest;

    if (L.newModBtn.contains(pt))
    {
        st.newModPickerOpen = !st.newModPickerOpen;
        comp.repaint();
        return true;
    }

    if (st.newModPickerOpen)
    {
        for (int fi = 0; fi < 6; ++fi)
        {
            if (getFamilyPickerCellBounds(L, fi).contains(pt))
            {
                m = DesignWorkbenchLogic::createTemplateManifest(static_cast<mimo::ModuleFamily>(fi));
                st.newModPickerOpen = false;
                st.selectedWidgetIdx = -1;
                st.isDirty = true;
                st.pendingDiscardConfirm = false;
                setBanner(comp, "Creato nuovo template '" + m.name + "'.", false);
                comp.repaint();
                return true;
            }
        }
    }
    else if (L.listArea.contains(pt))
    {
        const auto list = DesignWorkbenchLogic::buildModuleList(comp);
        float iy = L.listArea.getY() - st.leftScrollY;
        for (size_t i = 0; i < list.size(); ++i)
        {
            const juce::Rectangle<float> row(L.leftCol.getX() + 8.0f, iy, L.leftCol.getWidth() - 16.0f, 34.0f);
            if (row.contains(pt))
            {
                const int idx = static_cast<int>(i);
                if (st.isDirty && (!st.pendingDiscardConfirm || st.pendingLoadIdx != idx))
                {
                    st.pendingDiscardConfirm = true;
                    st.pendingLoadIdx = idx;
                    comp.repaint();
                    return true;
                }
                m = DesignWorkbenchLogic::loadOrSynthesizeManifest(comp, list[i].id);
                st.selectedCatalogIdx = idx;
                st.selectedWidgetIdx = -1;
                st.isDirty = false;
                st.pendingDiscardConfirm = false;
                st.pendingLoadIdx = -1;
                comp.repaint();
                return true;
            }
            iy += 38.0f;
        }
    }

    // Click Mattoncini UI
    if (L.bricksArea.contains(pt))
    {
        const auto& bricks = getBrickPalette();
        for (int i = 0; i < static_cast<int>(bricks.size()); ++i)
        {
            if (getBrickCellBounds(L.bricksArea, i).contains(pt))
            {
                st.selectedWidgetIdx = DesignWorkbenchLogic::addWidgetWithAutomation(m, bricks[static_cast<size_t>(i)].kind);
                st.inspectorOnModule = false;
                st.isDirty = true;
                comp.repaint();
                return true;
            }
        }
    }

    // Toolbar controls
    for (int p = 0; p < 3; ++p)
    {
        if (L.previewBtns[p].contains(pt))
        {
            st.previewMode = static_cast<DesignPreviewMode>(p);
            comp.repaint();
            return true;
        }
    }
    if (L.wDecBtn.contains(pt)) { m.layout.widthUnits = std::max(1, m.layout.widthUnits - 1); st.isDirty = true; comp.repaint(); return true; }
    if (L.wIncBtn.contains(pt)) { m.layout.widthUnits = std::min(4, m.layout.widthUnits + 1); st.isDirty = true; comp.repaint(); return true; }
    if (L.hDecBtn.contains(pt)) { m.layout.heightUnits = std::max(1, m.layout.heightUnits - 1); st.isDirty = true; comp.repaint(); return true; }
    if (L.hIncBtn.contains(pt)) { m.layout.heightUnits = std::min(4, m.layout.heightUnits + 1); st.isDirty = true; comp.repaint(); return true; }

    if (L.auditionBtn.contains(pt))
    {
        juce::String msg;
        bool isErr = false;
        DesignWorkbenchLogic::triggerLiveAudition(comp, m, msg, isErr);
        setBanner(comp, msg, isErr);
        comp.repaint();
        return true;
    }
    if (L.saveBtn.contains(pt))
    {
        juce::String msg;
        if (DesignWorkbenchLogic::saveManifestToProject(m, comp, msg))
        {
            st.isDirty = false;
            st.pendingDiscardConfirm = false;
            setBanner(comp, msg, false);
        }
        else
        {
            setBanner(comp, msg, true);
        }
        comp.repaint();
        return true;
    }

    if (L.copyAiBtn.contains(pt))
    {
        const juce::String prompt = DesignWorkbenchLogic::buildAiSpecPrompt(m);
        juce::SystemClipboard::copyTextToClipboard(prompt);
        setBanner(comp, juce::String::fromUTF8("Specifica AI copiata negli appunti \xe2\x80\x94 pronta da incollare in Antigravity."), false);
        comp.repaint();
        return true;
    }

    if (L.inspectorTabMod.contains(pt))  { st.inspectorOnModule = true; st.editingFieldId.clear(); comp.repaint(); return true; }
    if (L.inspectorTabCtrl.contains(pt)) { st.inspectorOnModule = false; st.editingFieldId.clear(); comp.repaint(); return true; }

    if (DesignWorkbenchInspector::handleMouseDown(comp, L.inspectorBody, pt))
        return true;

    st.editingFieldId.clear();

    // Click sul banco centrale 8px -> seleziona / trascina / ridimensiona widget
    if (st.previewMode != DesignPreviewMode::RockPi35 && L.stageArea.contains(pt))
    {
        const auto cardRect = getCardRectOnStage(comp, L);
        const bool showExpert = (st.previewMode == DesignPreviewMode::StudioExpert);
        for (int wi = static_cast<int>(m.layout.widgets.size()) - 1; wi >= 0; --wi)
        {
            const auto& w = m.layout.widgets[static_cast<size_t>(wi)];
            const auto* ps = w.paramKey.isNotEmpty() ? m.findParameter(w.paramKey) : nullptr;
            if (!showExpert && ps != nullptr && ps->tier == mimo::data::ParamTier::Expert)
                continue;
            const auto wb = getWidgetRectOnStage(comp, cardRect, w);
            if (wi == st.selectedWidgetIdx && w.control != mimo::data::ControlWidgetKind::VuMeter && getResizeHandleRect(wb).contains(pt))
            {
                st.resizingWidget = true;
                st.dragAnchorOffset = pt;
                st.dragOrigW = w.w;
                st.dragOrigH = w.h;
                return true;
            }
            if (wb.contains(pt))
            {
                st.selectedWidgetIdx = wi;
                st.inspectorOnModule = false;
                st.draggingWidget = (w.control != mimo::data::ControlWidgetKind::VuMeter);
                st.dragAnchorOffset = pt;
                st.dragOrigX = w.x;
                st.dragOrigY = w.y;
                comp.repaint();
                return true;
            }
        }
        st.selectedWidgetIdx = -1;
        st.inspectorOnModule = true;
        comp.repaint();
        return true;
    }

    return true;
}

bool DesignWorkbenchView::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    juce::ignoreUnused(comp, pt);
    return true;
}

bool DesignWorkbenchView::handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.designState;
    if ((!st.draggingWidget && !st.resizingWidget) || st.selectedWidgetIdx < 0
        || st.selectedWidgetIdx >= static_cast<int>(st.currentManifest.layout.widgets.size()))
        return false;

    auto& w = st.currentManifest.layout.widgets[static_cast<size_t>(st.selectedWidgetIdx)];
    const int dx = static_cast<int>(std::round(pt.x - st.dragAnchorOffset.x));
    const int dy = static_cast<int>(std::round(pt.y - st.dragAnchorOffset.y));
    const bool showExp = (st.previewMode == DesignPreviewMode::StudioExpert);

    if (st.draggingWidget)
    {
        w.x = st.dragOrigX + dx;
        w.y = st.dragOrigY + dy;
        DesignWorkbenchLogic::clampAndSnapWidget(st.currentManifest, w, showExp);
        st.isDirty = true;
        comp.repaint();
        return true;
    }

    if (st.resizingWidget)
    {
        w.w = st.dragOrigW + dx;
        w.h = st.dragOrigH + dy;
        DesignWorkbenchLogic::clampAndSnapWidget(st.currentManifest, w, showExp);
        st.isDirty = true;
        comp.repaint();
        return true;
    }
    return false;
}

bool DesignWorkbenchView::handleMouseUp(MainComponent& comp, const juce::Point<float>& pt)
{
    juce::ignoreUnused(pt);
    comp.designState.draggingWidget = false;
    comp.designState.resizingWidget = false;
    return true;
}

bool DesignWorkbenchView::handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt, float deltaY)
{
    const auto L = computeLayout(comp);
    if (L.listArea.contains(pt))
    {
        const auto list = DesignWorkbenchLogic::buildModuleList(comp);
        const float contentH = static_cast<float>(list.size()) * 38.0f;
        const float maxScroll = std::max(0.0f, contentH - L.listArea.getHeight() + 12.0f);
        comp.designState.leftScrollY = juce::jlimit(0.0f, maxScroll, comp.designState.leftScrollY - deltaY * 60.0f);
        comp.repaint();
        return true;
    }
    if (L.inspectorBody.contains(pt))
        return DesignWorkbenchInspector::handleMouseWheel(comp, L.inspectorBody, deltaY);
    return false;
}

bool DesignWorkbenchView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() && (key.getKeyCode() == 'S' || key.getKeyCode() == 's'))
    {
        auto& st = comp.designState;
        juce::String msg;
        if (DesignWorkbenchLogic::saveManifestToProject(st.currentManifest, comp, msg))
        {
            st.isDirty = false;
            st.pendingDiscardConfirm = false;
            setBanner(comp, msg, false);
        }
        else
        {
            setBanner(comp, msg, true);
        }
        comp.repaint();
        return true;
    }

    if (DesignWorkbenchInspector::handleKeyPressed(comp, key))
        return true;

    if (key == juce::KeyPress::deleteKey && comp.designState.editingFieldId.isEmpty() && comp.designState.selectedWidgetIdx >= 0)
    {
        DesignWorkbenchLogic::removeWidgetAndCleanup(comp.designState.currentManifest, comp.designState.selectedWidgetIdx);
        comp.designState.selectedWidgetIdx = -1;
        comp.designState.isDirty = true;
        comp.repaint();
        return true;
    }
    return false;
}

} // namespace mimo
