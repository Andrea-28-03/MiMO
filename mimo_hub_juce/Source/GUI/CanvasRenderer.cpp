#include "CanvasRenderer.h"
#include "MainComponent.h"
#include "PresetCatalog.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>

namespace mimo
{

void CanvasRenderer::paintStudioCanvas(juce::Graphics& g, MainComponent& comp)
{
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::scale(comp.canvasZoom).translated(comp.canvasOffset.x, comp.canvasOffset.y));

    const auto allPins = comp.collectAllPins();

    // 1. Disegna tutti i Cavi con evidenziazione selettiva
    paintCables(g, comp, allPins);

    // 2. Cavo in fase di disegno a mano libera
    paintLiveCable(g, comp);

    // 3. Disegna tutti i Nodi del Canvas
    for (const auto& node : comp.nodes)
        paintCanvasNode(g, comp, node);

    // 4. Disegna i Pin di Connessione con forme, color coding e animazioni
    paintPins(g, comp, allPins);

    // 5. Tendine interattive per la selezione diretta di Webcam / Microfono
    paintCanvasDropdowns(g, comp);
}

void CanvasRenderer::paintCables(juce::Graphics& g, MainComponent& comp, const std::vector<PinHit>& allPins)
{
    auto findPinInfo = [&allPins](const juce::String& nId, const juce::String& pId, juce::Point<float>& outPos, juce::Point<float>& outNorm)
    {
        for (const auto& p : allPins)
        {
            if (p.nodeId == nId && p.pinId == pId)
            {
                outPos = p.worldPos;
                outNorm = p.normal;
                return;
            }
        }
        outPos = {};
        outNorm = {};
    };

    const int trigSrc = comp.lastTriggerSourceCode.load();
    const float pulseVal = comp.triggerPulseAlpha.load();
    const bool isPulse = (pulseVal > 0.08f);

    for (size_t i = 0; i < comp.cables.size(); ++i)
    {
        const auto& c = comp.cables[i];
        juce::Point<float> p1, p2, n1, n2;
        findPinInfo(c.sourceNodeId, c.sourcePinId, p1, n1);
        findPinInfo(c.targetNodeId, c.targetPinId, p2, n2);
        const bool isHover = (c.id == comp.hoveredAudioCableId || c.id == comp.selectedCableId);
        const bool isTrigCable = (c.isTrigger || c.sourcePinId.startsWith("trigger:") || c.targetPinId.startsWith("trigger:"));

        bool cableMatches = false;
        if (isPulse)
        {
            if (trigSrc == 1) // hw-drum
            {
                if (c.sourceNodeId == "hw-drum" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p1"))
                    cableMatches = true;
            }
            else if (trigSrc == 2) // hw-mic
            {
                if (c.sourceNodeId == "hw-mic" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p4"))
                    cableMatches = true;
            }
            else if (trigSrc == 3) // hw-eye
            {
                if (c.sourceNodeId == "hw-eye" || c.sourceNodeId == "hw-webcam" || (c.sourceNodeId == "rockpi" && c.sourcePinId == "audio:p2"))
                {
                    const int fIdx = comp.lastTriggerFingerIdx.load();
                    const bool isSec = comp.lastTriggerIsSecondary.load();
                    if (fIdx >= 0)
                    {
                        if (!isSec)
                        {
                            if (fIdx == 0 && (c.sourcePinId == "trigger:dx_pinch_idx" || c.sourcePinId == "trigger:out")) cableMatches = true;
                            else if (fIdx == 1 && c.sourcePinId == "trigger:dx_pinch_mid") cableMatches = true;
                            else if (fIdx == 2 && c.sourcePinId == "trigger:dx_pinch_rng") cableMatches = true;
                            else if (fIdx == 3 && c.sourcePinId == "trigger:dx_pinch_pky") cableMatches = true;
                        }
                        else
                        {
                            if (fIdx == 0 && (c.sourcePinId == "trigger:sx_pinch_idx" || c.sourcePinId == "trigger:out")) cableMatches = true;
                            else if (fIdx == 1 && c.sourcePinId == "trigger:sx_pinch_mid") cableMatches = true;
                            else if (fIdx == 2 && c.sourcePinId == "trigger:sx_pinch_rng") cableMatches = true;
                            else if (fIdx == 3 && c.sourcePinId == "trigger:sx_pinch_pky") cableMatches = true;
                        }
                    }
                    else
                    {
                        cableMatches = true;
                    }
                }
            }
            else if (trigSrc == 4) // instrument
            {
                if (c.targetNodeId == comp.selectedNodeId || c.sourceNodeId == comp.selectedNodeId)
                    cableMatches = true;
            }
        }

        juce::Colour cableColor = c.colour;
        if (!c.isModulation && !isTrigCable)
        {
            for (const auto& n : comp.nodes)
            {
                if (n.id == c.sourceNodeId && (n.type == NodeType::NestedEffect || n.type == NodeType::InstrumentNode))
                {
                    cableColor = n.crayonColour;
                    break;
                }
            }
        }

        MiMOLookAndFeel::drawInkCable(g, p1, p2, c.freehandNorm,
                                      static_cast<int>(i) * 37 + 11, comp.boilTick,
                                      c.isModulation,
                                      cableColor,
                                      isHover, false,
                                      n1, n2,
                                      isTrigCable,
                                      (cableMatches && isTrigCable) ? pulseVal : 0.0f);
    }
}

void CanvasRenderer::paintLiveCable(juce::Graphics& g, MainComponent& comp)
{
    if (comp.dragMode == MainComponent::DragMode::DrawCable)
    {
        juce::Path livePath;
        livePath.startNewSubPath(comp.cableStartWorld);
        for (const auto& pt : comp.cableFreehandWorld)
            livePath.lineTo(pt);
        livePath.lineTo(comp.cableCurrentWorld);

        if (comp.cableSourceIsTrigger)
        {
            g.setColour(juce::Colour(0xFFFF7A18).withAlpha(0.9f));
            g.strokePath(livePath, juce::PathStrokeType(4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceIsMod)
        {
            g.setColour(comp.cableSourceColour.withAlpha(0.85f));
            g.strokePath(livePath, juce::PathStrokeType(5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (comp.cableSourceColour != MiMOLookAndFeel::fountainInk && comp.cableSourceColour != juce::Colours::transparentBlack)
        {
            g.setColour(comp.cableSourceColour.withAlpha(0.85f));
            g.strokePath(livePath, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.strokePath(livePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void CanvasRenderer::paintPins(juce::Graphics& g, MainComponent& comp, const std::vector<PinHit>& allPins)
{
    const int trigSrc = comp.lastTriggerSourceCode.load();
    const float pulseVal = comp.triggerPulseAlpha.load();
    const bool isPulse = (pulseVal > 0.08f);

    for (const auto& pin : allPins)
    {
        const float r = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond) ? 7.5f : (pin.isMod ? 6.5f : 6.0f);
        const bool isHovered = (comp.hasHoveredPin && comp.hoveredPinNodeId == pin.nodeId && comp.hoveredPinId == pin.pinId);
        const bool isSelected = (comp.selectedPinNodeId == pin.nodeId && comp.selectedPinId == pin.pinId);

        const bool pinIsTrig = (pin.shapeType == MiMOLookAndFeel::PinShapeType::TriggerDiamond || pin.pinId.startsWith("trigger:") || pin.pinId.startsWith("inst:"));
        bool typeCompatible = false;
        if (comp.cableSourceIsMod) typeCompatible = pin.isMod;
        else if (pin.isMod) typeCompatible = false;
        else if (comp.cableSourceIsTrigger) typeCompatible = pinIsTrig || pin.pinId == "audio:in";
        else typeCompatible = (!pinIsTrig) || pin.pinId == "trigger:in";

        const bool isValidTarget = (comp.dragMode == MainComponent::DragMode::DrawCable && pin.nodeId != comp.cableSourceNodeId &&
                                    (pin.isOutput != comp.cableSourceIsOutput) && typeCompatible);

        bool pinMatches = false;
        if (isPulse)
        {
            if (trigSrc == 1 && pin.nodeId == "hw-drum") pinMatches = true;
            else if (trigSrc == 2 && (pin.nodeId == "hw-mic")) pinMatches = true;
            else if (trigSrc == 3 && (pin.nodeId == "hw-eye" || pin.nodeId == "hw-webcam"))
            {
                const int fIdx = comp.lastTriggerFingerIdx.load();
                const bool isSec = comp.lastTriggerIsSecondary.load();
                if (fIdx >= 0)
                {
                    if (!isSec)
                    {
                        if (fIdx == 0 && pin.pinId == "trigger:dx_pinch_idx") pinMatches = true;
                        else if (fIdx == 1 && pin.pinId == "trigger:dx_pinch_mid") pinMatches = true;
                        else if (fIdx == 2 && pin.pinId == "trigger:dx_pinch_rng") pinMatches = true;
                        else if (fIdx == 3 && pin.pinId == "trigger:dx_pinch_pky") pinMatches = true;
                    }
                    else
                    {
                        if (fIdx == 0 && pin.pinId == "trigger:sx_pinch_idx") pinMatches = true;
                        else if (fIdx == 1 && pin.pinId == "trigger:sx_pinch_mid") pinMatches = true;
                        else if (fIdx == 2 && pin.pinId == "trigger:sx_pinch_rng") pinMatches = true;
                        else if (fIdx == 3 && pin.pinId == "trigger:sx_pinch_pky") pinMatches = true;
                    }
                }
                else
                {
                    pinMatches = true;
                }
            }
        }
        const bool isFiring = (pinIsTrig && pinMatches && isPulse);

        MiMOLookAndFeel::drawPinJack(g, pin.worldPos, r, pin.shapeType, pin.colour,
                                     isHovered, isSelected, isValidTarget, isFiring);
    }

    // 5. Riquadro di Selezione Multipla Lasso Pastello (Task 1.1)
    if (comp.dragMode == MainComponent::DragMode::LassoSelection)
    {
        const auto lasso = comp.getLassoWorldRect();
        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.18f));
        g.fillRect(lasso);

        g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.85f));
        const float dashPattern[2] = { 6.0f, 4.0f };
        g.drawDashedLine(juce::Line<float>(lasso.getTopLeft(), lasso.getTopRight()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getTopRight(), lasso.getBottomRight()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getBottomRight(), lasso.getBottomLeft()), dashPattern, 2, 1.6f);
        g.drawDashedLine(juce::Line<float>(lasso.getBottomLeft(), lasso.getTopLeft()), dashPattern, 2, 1.6f);
    }
}

void CanvasRenderer::paintCanvasDropdowns(juce::Graphics& g, MainComponent& comp)
{
    if (!comp.camDropdownOpen && !comp.micDropdownOpen)
        return;

    for (const auto& node : comp.nodes)
    {
        if (node.type != NodeType::HardwareModule)
            continue;

        const bool isMicNode = (node.isIntegratedMic || node.id == "hw-mic");
        const bool isCamNode = (node.isIntegratedCamera || node.id == "hw-webcam" || node.id == "hw-eye");
        if (isMicNode && !comp.micDropdownOpen)
            continue;
        if (isCamNode && !comp.camDropdownOpen)
            continue;

        const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
        const auto devRow = MainComponent::getIntegratedDeviceRowBounds(box);
        const juce::StringArray options = isMicNode ? comp.getMicDropdownOptions() : comp.getCameraDropdownOptions();
        if (options.isEmpty())
            continue;

        const float itemH = 22.0f;
        const float totalH = static_cast<float>(options.size()) * itemH + 6.0f;
        const juce::Rectangle<float> dropdownBox(devRow.getX(), devRow.getBottom() + 3.0f, devRow.getWidth(), totalH);

        // Ombra sotto la tendina
        g.setColour(juce::Colours::black.withAlpha(comp.isDarkMode ? 0.40f : 0.18f));
        g.fillRoundedRectangle(dropdownBox.translated(0.0f, 3.0f), 5.0f);

        // Sfondo tendina
        g.setColour(MiMOLookAndFeel::paperBg);
        g.fillRoundedRectangle(dropdownBox, 4.0f);
        MiMOLookAndFeel::drawSketchBox(g, dropdownBox, 888, MiMOLookAndFeel::crayonCyan, 0.40f,
                                       juce::Colours::transparentBlack, 1.2f, false, MiMOLookAndFeel::paperBg);

        const int currentIdx = isMicNode ? comp.micDeviceIndex.load() : comp.cameraDeviceIndex.load();
        const bool isPhoneActive = isCamNode && comp.useSmartphoneEye;

        for (int i = 0; i < options.size(); ++i)
        {
            const juce::Rectangle<float> itemRect(dropdownBox.getX() + 3.0f, dropdownBox.getY() + 3.0f + static_cast<float>(i) * itemH,
                                                  dropdownBox.getWidth() - 6.0f, itemH);

            bool isSelected = false;
            if (isCamNode)
            {
                if (i == 0) isSelected = !isPhoneActive && (currentIdx == -1);
                else if (i == options.size() - 1) isSelected = isPhoneActive;
                else isSelected = !isPhoneActive && (currentIdx == (i - 1));
            }
            else
            {
                if (i == 0) isSelected = (currentIdx == -1);
                else isSelected = (currentIdx == (i - 1));
            }

            if (isSelected)
            {
                g.setColour(MiMOLookAndFeel::crayonCyan.withAlpha(0.25f));
                g.fillRoundedRectangle(itemRect, 3.0f);
            }

            if (i > 0)
            {
                g.setColour(MiMOLookAndFeel::inkMuted.withAlpha(0.20f));
                g.drawLine(itemRect.getX() + 4.0f, itemRect.getY(), itemRect.getRight() - 4.0f, itemRect.getY(), 0.8f);
            }

            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(9.5f, isSelected ? juce::Font::bold : juce::Font::plain));
            const juce::String prefix = isSelected ? "* " : "   ";
            g.drawText(prefix + options[i], itemRect.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
        }
    }
}

void CanvasRenderer::paintNestedModal(juce::Graphics& g, MainComponent& comp, const CanvasNode& node)
{
    g.fillAll(MiMOLookAndFeel::fountainInk.withAlpha(0.62f));

    const auto modal = comp.getLocalBounds().toFloat().reduced(36.0f, 30.0f);
    MiMOLookAndFeel::drawSketchBox(g, modal, 600, node.crayonColour, 0.16f,
                                   juce::Colours::transparentBlack, 2.5f, false, MiMOLookAndFeel::paperBg);

    // Header Modale (Fase 9.1, 9.2 & 9.3)
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(18.5f, juce::Font::bold));
    g.drawText("SUB-CANVAS MODULARE (FAUST DSP): " + node.label,
               static_cast<int>(modal.getX() + 20), static_cast<int>(modal.getY() + 14), 520, 24, juce::Justification::centredLeft);

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(12.0f, juce::Font::plain));
    g.drawText("Aggiungi micro-blocchi dalla palette a destra, esponi manopole ([*] Esposto) o salva il tuo preset personalizzato!",
               static_cast<int>(modal.getX() + 20), static_cast<int>(modal.getY() + 38), 640, 18, juce::Justification::centredLeft);

    // 4 Pulsanti Gestione Preset & Ritorno (Fase 9.3)
    const juce::Rectangle<float> saveBtn(modal.getRight() - 620.0f, modal.getY() + 14.0f, 126.0f, 34.0f);
    const juce::Rectangle<float> copyBtn(modal.getRight() - 486.0f, modal.getY() + 14.0f, 134.0f, 34.0f);
    const juce::Rectangle<float> resetBtn(modal.getRight() - 344.0f, modal.getY() + 14.0f, 152.0f, 34.0f);
    const juce::Rectangle<float> closeBtn(modal.getRight() - 184.0f, modal.getY() + 14.0f, 166.0f, 34.0f);

    auto drawHdrBtn = [&](juce::Rectangle<float> r, const juce::String& txt, juce::Colour col, int seedId) {
        MiMOLookAndFeel::drawSketchBox(g, r, seedId, col, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(txt, r.toNearestInt(), juce::Justification::centred);
    };
    drawHdrBtn(saveBtn,  "Salva Preset",         MiMOLookAndFeel::crayonSage,   604);
    drawHdrBtn(copyBtn,  "+ Salva Copia Custom", MiMOLookAndFeel::crayonCyan,   605);
    drawHdrBtn(resetBtn, "Ripristina Originale", MiMOLookAndFeel::crayonOchre,  606);
    drawHdrBtn(closeBtn, "<- Torna al Canvas",   MiMOLookAndFeel::crayonCherry, 601);

    // Nodo Group Input a sinistra
    juce::Rectangle<float> groupIn(modal.getX() + 24.0f, modal.getY() + 150.0f, 175.0f, 130.0f);
    MiMOLookAndFeel::drawSketchBox(g, groupIn, 602, MiMOLookAndFeel::crayonOchre, 0.48f, juce::Colours::transparentBlack, 2.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("INGRESSO NODO", groupIn.reduced(10, 8).removeFromTop(20).toNearestInt(), juce::Justification::centredLeft);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText("- Audio / Trigger In\n- [*] Macro Esposte\n- Modulazioni CV", groupIn.reduced(10, 32).toNearestInt(), juce::Justification::topLeft);

    // Palette Laterale Destra dei Micro-Componenti DSP (Fase 9.1 & 9.2)
    const float palW = 240.0f;
    const juce::Rectangle<float> palBox(modal.getRight() - palW - 16.0f, modal.getY() + 62.0f, palW, modal.getHeight() - 78.0f);
    MiMOLookAndFeel::drawSketchBox(g, palBox, 610, MiMOLookAndFeel::paperCard, 0.85f, juce::Colours::transparentBlack, 1.8f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText("LIBRERIA MICRO-DSP", static_cast<int>(palBox.getX() + 10), static_cast<int>(palBox.getY() + 8), static_cast<int>(palW - 20), 18, juce::Justification::centredLeft);
    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(9.5f, juce::Font::plain));
    g.drawText("Clicca per inserire nel Sub-Canvas:", static_cast<int>(palBox.getX() + 10), static_cast<int>(palBox.getY() + 24), static_cast<int>(palW - 20), 14, juce::Justification::centredLeft);

    const auto paletteBlocks = PresetCatalog::getMicroDspPaletteBlocks();
    float py = palBox.getY() + 44.0f;
    for (size_t i = 0; i < paletteBlocks.size(); ++i)
    {
        const auto& pb = paletteBlocks[i];
        juce::Rectangle<float> card(palBox.getX() + 8.0f, py, palW - 16.0f, 38.0f);
        MiMOLookAndFeel::drawSketchBox(g, card, 620 + static_cast<int>(i), pb.colour, 0.45f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("+ " + pb.label, static_cast<int>(card.getX() + 8), static_cast<int>(card.getY() + 4), static_cast<int>(card.getWidth() - 16), 15, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(9.0f, juce::Font::plain));
        g.drawText(pb.faustCode, static_cast<int>(card.getX() + 8), static_cast<int>(card.getY() + 20), static_cast<int>(card.getWidth() - 16), 13, juce::Justification::centredLeft);
        py += 44.0f;
    }

    // Nodo Group Output prima della palette
    juce::Rectangle<float> groupOut(palBox.getX() - 165.0f, modal.getY() + 165.0f, 148.0f, 95.0f);
    MiMOLookAndFeel::drawSketchBox(g, groupOut, 603, MiMOLookAndFeel::crayonSage, 0.48f, juce::Colours::transparentBlack, 2.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("USCITA NODO", groupOut.reduced(10, 8).removeFromTop(20).toNearestInt(), juce::Justification::centredLeft);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText("- Audio Out Stereo", groupOut.reduced(10, 32).toNearestInt(), juce::Justification::topLeft);

    // Linee di collegamento catena DSP interna (Input -> Blocchi -> Output)
    juce::Point<float> prevPt(groupIn.getRight(), groupIn.getCentreY());
    for (const auto& b : node.innerBlocks)
    {
        const float bw = std::max(210.0f, static_cast<float>(b.params.size()) * 95.0f + 30.0f);
        const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 195.0f);
        g.setColour(node.crayonColour.withAlpha(0.75f));
        g.drawLine(prevPt.x, prevPt.y, bRect.getX(), bRect.getCentreY(), 2.6f);
        prevPt = { bRect.getRight(), bRect.getCentreY() };
    }
    g.setColour(MiMOLookAndFeel::crayonSage.withAlpha(0.75f));
    g.drawLine(prevPt.x, prevPt.y, groupOut.getX(), groupOut.getCentreY(), 2.6f);

    // Disegna i blocchi Faust interni
    for (const auto& b : node.innerBlocks)
    {
        const float bw = std::max(210.0f, static_cast<float>(b.params.size()) * 95.0f + 30.0f);
        const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 195.0f);
        const juce::Colour blkCol = (b.colour != juce::Colours::transparentBlack) ? b.colour : node.crayonColour;

        MiMOLookAndFeel::drawSketchBox(g, bRect, b.id.hashCode(), blkCol, 0.38f, juce::Colours::transparentBlack, 1.8f);

        // Header blocco + Tasto [X] rimozione blocco
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(13.5f, juce::Font::bold));
        g.drawText(b.label, static_cast<int>(bRect.getX() + 12), static_cast<int>(bRect.getY() + 8), static_cast<int>(bw - 40), 18, juce::Justification::centredLeft);
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawText(b.faustCode, static_cast<int>(bRect.getX() + 12), static_cast<int>(bRect.getY() + 25), static_cast<int>(bw - 40), 14, juce::Justification::centredLeft);

        if (node.innerBlocks.size() > 1)
        {
            juce::Rectangle<float> delBlk(bRect.getRight() - 24.0f, bRect.getY() + 8.0f, 18.0f, 18.0f);
            MiMOLookAndFeel::drawSketchBox(g, delBlk, b.id.hashCode() + 9, MiMOLookAndFeel::crayonCherry, 0.45f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("X", delBlk.toNearestInt(), juce::Justification::centred);
        }

        // Manopole dei parametri interni
        const float slotW = (bw - 20.0f) / static_cast<float>(std::max(1, static_cast<int>(b.params.size())));
        for (size_t pi = 0; pi < b.params.size(); ++pi)
        {
            const auto& p = b.params[pi];
            const juce::Rectangle<float> kb(bRect.getX() + 10.0f + static_cast<float>(pi) * slotW,
                                            bRect.getY() + 46.0f, slotW, 88.0f);

            MiMOLookAndFeel::drawCrayonKnob(
                g, kb, p.getNormalized(), blkCol,
                p.label, p.getFormattedValue(),
                (node.id + b.id + p.key).hashCode()
            );

            // Pulsante per esporre/nascondere il knob sul canvas padre
            const juce::Rectangle<float> expToggle(kb.getX() + 6.0f, kb.getBottom() + 2.0f, kb.getWidth() - 12.0f, 20.0f);
            MiMOLookAndFeel::drawSketchBox(g, expToggle, 700 + static_cast<int>(pi),
                                           p.isExposed ? MiMOLookAndFeel::crayonSage : MiMOLookAndFeel::paperBg,
                                           p.isExposed ? 0.70f : 0.40f, juce::Colours::transparentBlack, 1.2f);
            g.setColour(MiMOLookAndFeel::fountainInk);
            g.setFont(juce::Font(10.0f, p.isExposed ? juce::Font::bold : juce::Font::plain));
            g.drawText(p.isExposed ? "[*] Esposto" : "[ ] Nascosto", expToggle.toNearestInt(), juce::Justification::centred);
        }
    }
}

void CanvasRenderer::paintMarqueeSelection(juce::Graphics& g, MainComponent& comp)
{
    juce::ignoreUnused(g, comp);
}

bool CanvasRenderer::handleNestedModalMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    if (comp.expandedNodeId.isEmpty())
        return false;

    const auto modal = comp.getLocalBounds().toFloat().reduced(36.0f, 30.0f);
    const juce::Rectangle<float> saveBtn(modal.getRight() - 620.0f, modal.getY() + 14.0f, 126.0f, 34.0f);
    const juce::Rectangle<float> copyBtn(modal.getRight() - 486.0f, modal.getY() + 14.0f, 134.0f, 34.0f);
    const juce::Rectangle<float> resetBtn(modal.getRight() - 344.0f, modal.getY() + 14.0f, 152.0f, 34.0f);
    const juce::Rectangle<float> closeBtn(modal.getRight() - 184.0f, modal.getY() + 14.0f, 166.0f, 34.0f);

    if (closeBtn.contains(pt) || !modal.contains(pt))
    {
        comp.expandedNodeId.clear();
        comp.repaint();
        return true;
    }

    for (auto& n : comp.nodes)
    {
        if (n.id != comp.expandedNodeId)
            continue;

        auto syncExposedParamsToDirect = [](CanvasNode& node) {
            if (node.type == NodeType::InstrumentNode)
            {
                std::vector<KnobParam> exposed;
                for (const auto& blk : node.innerBlocks)
                    for (const auto& prm : blk.params)
                        if (prm.isExposed)
                            exposed.push_back(prm);
                if (!exposed.empty())
                    node.directParams = exposed;
            }
        };

        // Fase 9.3: Salva Preset
        if (saveBtn.contains(pt))
        {
            comp.pushUndoSnapshot();
            n.originalBlocks = n.innerBlocks;
            syncExposedParamsToDirect(n);
            for (auto& cat : comp.effectCatalog)
                if (n.id.startsWithIgnoreCase(cat.id)) cat.templateBlocks = n.innerBlocks;
            for (auto& cat : comp.instrumentCatalog)
                if (n.id.startsWithIgnoreCase(cat.id)) cat.templateBlocks = n.innerBlocks;
            comp.repaint();
            return true;
        }

        // Fase 9.3: Salva Copia Custom nella Sidebar
        if (copyBtn.contains(pt))
        {
            comp.pushUndoSnapshot();
            if (!n.label.contains("(Custom)"))
                n.label += " (Custom)";
            n.originalBlocks = n.innerBlocks;
            syncExposedParamsToDirect(n);

            CatalogItem customItem;
            customItem.id = (n.type == NodeType::NestedEffect ? "fx-custom-" : "ins-custom-") + juce::String(comp.fxCounter++);
            customItem.category = "Preset Utente";
            customItem.name = n.label;
            customItem.engine = "Faust Custom";
            customItem.hint = "Architettura interna personalizzata (" + juce::String(n.innerBlocks.size()) + " blocchi)";
            customItem.colour = n.crayonColour;
            customItem.isEffect = (n.type == NodeType::NestedEffect);
            customItem.templateBlocks = n.innerBlocks;

            if (customItem.isEffect)
                comp.effectCatalog.push_back(customItem);
            else
                comp.instrumentCatalog.push_back(customItem);

            comp.repaint();
            return true;
        }

        // Fase 9.3: Ripristina Originale di Fabbrica
        if (resetBtn.contains(pt))
        {
            if (!n.originalBlocks.empty())
            {
                comp.pushUndoSnapshot();
                n.innerBlocks = n.originalBlocks;
                syncExposedParamsToDirect(n);
                comp.repaint();
            }
            return true;
        }

        // Fase 9.2: Click sulla Libreria Micro-DSP a destra per aggiungere un nuovo blocco nel Sub-Canvas
        const float palW = 240.0f;
        const juce::Rectangle<float> palBox(modal.getRight() - palW - 16.0f, modal.getY() + 62.0f, palW, modal.getHeight() - 78.0f);
        if (palBox.contains(pt))
        {
            const auto paletteBlocks = PresetCatalog::getMicroDspPaletteBlocks();
            float py = palBox.getY() + 44.0f;
            for (size_t i = 0; i < paletteBlocks.size(); ++i)
            {
                juce::Rectangle<float> card(palBox.getX() + 8.0f, py, palW - 16.0f, 38.0f);
                if (card.contains(pt))
                {
                    comp.pushUndoSnapshot();
                    InnerFaustBlock newBlk = paletteBlocks[i];
                    newBlk.id = "b" + juce::String(static_cast<int>(n.innerBlocks.size()) + 1) + "_" + juce::String(comp.fxCounter++);
                    const float offsetIdx = static_cast<float>(n.innerBlocks.size() % 3);
                    newBlk.pos = { 240.0f + offsetIdx * 235.0f, 120.0f + static_cast<float>(n.innerBlocks.size() / 3) * 195.0f };
                    n.innerBlocks.push_back(newBlk);
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
                py += 44.0f;
            }
            return true;
        }

        for (size_t bi = 0; bi < n.innerBlocks.size(); ++bi)
        {
            auto& b = n.innerBlocks[bi];
            const float bw = std::max(210.0f, static_cast<float>(b.params.size()) * 95.0f + 30.0f);
            const juce::Rectangle<float> bRect(modal.getX() + b.pos.x, modal.getY() + b.pos.y, bw, 195.0f);

            // Tasto [X] elimina micro-blocco
            if (n.innerBlocks.size() > 1)
            {
                juce::Rectangle<float> delBlk(bRect.getRight() - 24.0f, bRect.getY() + 8.0f, 18.0f, 18.0f);
                if (delBlk.contains(pt))
                {
                    comp.pushUndoSnapshot();
                    n.innerBlocks.erase(n.innerBlocks.begin() + static_cast<std::ptrdiff_t>(bi));
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
            }

            const float slotW = (bw - 20.0f) / static_cast<float>(std::max(1, static_cast<int>(b.params.size())));

            for (size_t pi = 0; pi < b.params.size(); ++pi)
            {
                auto& p = b.params[pi];
                juce::Rectangle<float> kb(bRect.getX() + 10.0f + static_cast<float>(pi) * slotW,
                                          bRect.getY() + 46.0f, slotW, 88.0f);
                juce::Rectangle<float> expToggle(kb.getX() + 6.0f, kb.getBottom() + 2.0f, kb.getWidth() - 12.0f, 20.0f);

                if (expToggle.contains(pt))
                {
                    p.isExposed = !p.isExposed;
                    syncExposedParamsToDirect(n);
                    comp.repaint();
                    return true;
                }
                if (kb.contains(pt))
                {
                    comp.dragMode = MainComponent::DragMode::TurnInnerKnob;
                    comp.draggedNodeId = n.id;
                    comp.draggedBlockId = b.id;
                    comp.draggedParamKey = p.key;
                    comp.dragStartMouse = pt;
                    comp.dragStartKnobNorm = p.getNormalized();
                    return true;
                }
            }

            if (bRect.contains(pt))
            {
                comp.dragMode = MainComponent::DragMode::MoveInnerBlock;
                comp.draggedNodeId = n.id;
                comp.draggedBlockId = b.id;
                comp.dragStartMouse = pt;
                comp.dragStartOffset = b.pos;
                return true;
            }
        }
    }
    return true;
}

} // namespace mimo
