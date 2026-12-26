#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ThemeManager.h"
#include <vector>

namespace mimo
{

class MiMOLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MiMOLookAndFeel();
    ~MiMOLookAndFeel() override = default;

    // =========================================================================
    // Tavolozza Ufficiale "Sketchbook & Crayon Naif" (Theme Engine Fase A)
    // =========================================================================
    static bool isDarkMode;
    static bool isComicStyle;
    static void setDarkMode(bool dark);
    static void applyActiveTheme();

    static juce::Colour paperBg;      // Sfondo carta
    static juce::Colour paperCard;    // Cartoncino contenitori
    static juce::Colour polaroidWhite;// Cornice Polaroid
    static juce::Colour fountainInk;  // Inchiostro testo e bordi
    static juce::Colour inkMuted;     // Inchiostro secondario
    static juce::Colour borderSubtle; // Bordo discreto
    static juce::Colour alarmRed;     // Riservato esclusivamente ad allarmi / clipping
    static juce::Colour focusRing;    // Anello focus tastiera (:focus-visible)

    // Metriche semantiche da theme.json
    static float cardCornerRadius;
    static float cardStrokeWidth;

    // Pastelli a Cera (Crayon Naif)
    static juce::Colour crayonCherry; // Rosso ciliegia
    static juce::Colour crayonOchre;  // Giallo ocra
    static juce::Colour crayonSage;   // Verde salvia
    static juce::Colour crayonCyan;   // Blu ciano
    static juce::Colour crayonLilac;  // Lilla
    static juce::Colour crayonPeach;  // Pesca
    static juce::Colour crayonMint;   // Menta

    // 6 Famiglie Funzionali Ortogonali V4
    static juce::Colour familyInput;
    static juce::Colour familyInstrument;
    static juce::Colour familyEffect;
    static juce::Colour familyTempo;
    static juce::Colour familyMix;
    static juce::Colour familyVisual;
    static juce::Colour familyColour(ModuleFamily fam) noexcept;

    // =========================================================================
    // Primitive di Disegno "Sketchbook & Crayon Naif" (Ottimizzate ad Alte Prestazioni)
    // =========================================================================
    static float seededFloat(int seed, int index);

    static juce::Path createRoughLine(juce::Point<float> p1, juce::Point<float> p2,
                                      int seed, float amp = 1.4f, float overshoot = 1.8f);

    static juce::Path createSketchRect(juce::Rectangle<float> bounds, int seed, float amp = 1.4f);

    static juce::Path createSketchEllipse(juce::Point<float> centre, float rx, float ry,
                                          int seed, float amp = 1.0f);

    static juce::Path createComicCardPath(juce::Rectangle<float> bounds, float radius = 15.0f, float bow = 3.4f);

    static const juce::Image& getPaperGrainTile(bool darkMode);
    static void fillPaperGrain(juce::Graphics& g, const juce::Path& path, float alpha = 0.16f);
    static void fillPaperGrainRect(juce::Graphics& g, juce::Rectangle<float> r, float cornerRadius, float alpha = 0.15f);
    static void clearRenderCaches();
    static void drawCachedComicPanel(juce::Graphics& g, juce::Rectangle<float> bounds, float radius,
                                     juce::Colour tint, float tintAlpha, juce::Colour borderOverride,
                                     float borderWidth, float elevation);
    static juce::Colour comicInkColour() noexcept { return isDarkMode ? juce::Colour(0xFF0C0F16) : juce::Colour(0xFF191716); }
    static juce::Colour comicShadowColour() noexcept { return isDarkMode ? juce::Colour(0xFF080B11) : juce::Colour(0xFF211C16); }

    static juce::Path createScribbleFill(juce::Rectangle<float> bounds, int seed, float gap = 8.0f);

    static void drawPaperTexture(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Image& cachedTexture);

    static void drawSketchBox(juce::Graphics& g, juce::Rectangle<float> bounds, int seed,
                              juce::Colour crayonFill = juce::Colours::transparentBlack,
                              float fillOpacity = 0.55f,
                              juce::Colour glowColour = juce::Colours::transparentBlack,
                              float strokeWidth = 1.8f,
                              bool dashed = false,
                              juce::Colour basePaper = paperCard);

    // Regola V4: Card Neutra + Barra/Header Segnale di Famiglia (desaturata se in Bypass)
    static void drawNeutralFamilyCard(juce::Graphics& g, juce::Rectangle<float> bounds, int seed,
                                      ModuleFamily family, juce::Colour accentOverride,
                                      bool isBypassed, bool isSelected, juce::Colour glowColour);

    static void drawCrayonHighlight(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    juce::Colour colour, int seed);

    using PinShapeType = mimo::PinShapeType;

    static void drawPinJack(juce::Graphics& g, juce::Point<float> pos, float radius,
                            PinShapeType shapeType, juce::Colour colour,
                            bool isHovered = false, bool isSelected = false,
                            bool isValidDropTarget = false, bool isFiringPulse = false);

    static juce::Path createInkCablePath(juce::Point<float> start, juce::Point<float> end,
                                         const std::vector<juce::Point<float>>& freehandNorm,
                                         int seed, int boilTick, float amp = 2.2f,
                                         juce::Point<float> startNormal = { 0.0f, 0.0f },
                                         juce::Point<float> endNormal = { 0.0f, 0.0f });

    static void drawInkCable(juce::Graphics& g, juce::Point<float> start, juce::Point<float> end,
                             const std::vector<juce::Point<float>>& freehandNorm,
                             int seed, int boilTick, bool isModulation,
                             juce::Colour modColour, bool isHighlighted = false,
                             bool isExposeCable = false,
                             juce::Point<float> startNormal = { 0.0f, 0.0f },
                             juce::Point<float> endNormal = { 0.0f, 0.0f },
                             bool isTrigger = false,
                             float pulseAlpha = 0.0f);

    static void drawCrayonKnob(juce::Graphics& g, juce::Rectangle<float> bounds,
                               float normValue, juce::Colour crayonColour,
                               const juce::String& label, const juce::String& valueText,
                               int seed, bool isModulated = false,
                               juce::Colour modColour = crayonOchre);

    static void drawCrayonToggleButton(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       bool isOn, juce::Colour crayonColour,
                                       const juce::String& label, int seed,
                                       bool isModulated = false,
                                       juce::Colour modColour = crayonOchre);

    static void drawCrayonFader(juce::Graphics& g, juce::Rectangle<float> bounds,
                                float normValue, juce::Colour crayonColour,
                                const juce::String& label, const juce::String& valueText,
                                int seed, bool isModulated = false,
                                juce::Colour modColour = crayonOchre);

    static void drawModWheel(juce::Graphics& g, juce::Rectangle<float> bounds,
                             float normValue, juce::Colour accentColour,
                             const juce::String& label, const juce::String& valueText,
                             bool isModulated = false,
                             juce::Colour modColour = crayonOchre);

    // Icone tracciate a mano libera
    static void drawCameraIcon(juce::Graphics& g, juce::Rectangle<float> bounds);
    static void drawStudioIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent);
    static void drawTimelineIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent);
    static void drawLiveIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent);
    static void drawCommunityIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent);
    static void drawDesignIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour accent);

    // Override standard JUCE LookAndFeel
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;
};

} // namespace mimo
