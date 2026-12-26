#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <mutex>
#include <vector>

namespace mimo
{

struct CanvasNode;

// =============================================================================
// 6 Famiglie Funzionali Ortogonali MiMO V4
// =============================================================================
enum class ModuleFamily
{
    InputSensor = 0, // Blu Elettrico / Ciano: mondo fisico che entra
    Instrument,      // Corallo / Rosso Caldo: chi genera il suono (+ Sampler)
    Effect,          // Viola / Indaco: chi trasforma il suono
    TempoBuddy,      // Ocra / Ambra: chi dirige ritmo, tempo e armonia
    MixOutput,       // Verde Salvia / Smeraldo: dove si unisce ed esce il suono
    VisualLight      // Magenta / Rosa Neon: ciò che illumina e si proietta
};

// Forme geometriche inviolabili dei Pin (accessibilità daltonici & temi custom)
enum class PinShapeType
{
    AudioCircle = 0,  // Cerchio: Flusso segnale audio stereo (e link inst:*)
    TriggerDiamond,   // Rombo: Impulso percussivo / trigger colpo
    ModulationTri,    // Triangolo: Control Voltage per manopole / parametri
    SyncSquare,       // Quadrato: Sincronizzazione Tempo / BPM / Steps / Chord
    MidiPentagon,     // Pentagono: Eventi Note MIDI (Note On/Off, Velocity, Accordi)
    VisualHexagon     // Esagono: Segnali Video / Shader ISF / DMX / WLED (V4)
};

struct ThemePalette
{
    // Superfici & Testi
    juce::Colour paperBg       { 0xff16181d };
    juce::Colour paperCard     { 0xff222631 };
    juce::Colour polaroidWhite { 0xff2d323e };
    juce::Colour fountainInk   { 0xffedf1f7 };
    juce::Colour inkMuted      { 0xff9aa6b8 };
    juce::Colour borderSubtle  { 0xff323949 };
    juce::Colour alarmRed      { 0xffdc2626 };
    juce::Colour focusRing     { 0xff93c5fd };

    // Pastelli Crayon
    juce::Colour crayonCherry  { 0xffff7575 };
    juce::Colour crayonOchre   { 0xfff5cb58 };
    juce::Colour crayonSage    { 0xff7de493 };
    juce::Colour crayonCyan    { 0xff68bbf8 };
    juce::Colour crayonLilac   { 0xffcca8f9 };
    juce::Colour crayonPeach   { 0xffff9f64 };
    juce::Colour crayonMint    { 0xff60d892 };

    // 6 Tinte Famiglia Ortogonali
    juce::Colour familyInput      { 0xff38bdf8 };
    juce::Colour familyInstrument { 0xfff27464 };
    juce::Colour familyEffect     { 0xffa78bfa };
    juce::Colour familyTempo      { 0xfff4b942 };
    juce::Colour familyMix        { 0xff4ade80 };
    juce::Colour familyVisual     { 0xfff472b6 };

    juce::Colour getFamilyColour(ModuleFamily fam) const noexcept;
    void setFamilyColour(ModuleFamily fam, juce::Colour col) noexcept;
};

struct ThemeMetrics
{
    float cardCornerRadius = 6.0f;
    float strokeWidth      = 1.8f;
    int   gridStepPx       = 8;
    float baseFontSize     = 13.0f;
    bool  comicStyle       = false;
};

struct ThemeDefinition
{
    juce::String id      = "default_sketchbook";
    juce::String name    = "Sketchbook & Studio (Default)";
    juce::String author  = "MiMO Studio";
    juce::String license = "MIT";
    ThemeMetrics metrics;
    ThemePalette light;
    ThemePalette dark;
    juce::StringArray validationWarnings;
};

// =============================================================================
// ThemeManager: Gestore Temi Fase A (theme.json + Guard-Rail WCAG 2.2 AA)
// =============================================================================
class ThemeManager
{
public:
    static ThemeManager& instance();

    // Caricamento e scoperta temi JSON
    bool loadDefaultTheme();
    bool loadThemeFromFile(const juce::File& jsonFile);
    bool loadThemeByIdOrName(const juce::String& idOrName);
    std::vector<juce::File> discoverThemeFiles() const;
    juce::StringArray getAvailableThemeNames() const;
    juce::String getActiveThemeId() const;
    juce::String getActiveThemeName() const;

    const ThemePalette& getActivePalette(bool darkMode) const noexcept;
    const ThemeMetrics& getMetrics() const noexcept;
    bool isComicStyleActive() const noexcept { return activeTheme.metrics.comicStyle; }
    juce::Colour getFamilyColour(ModuleFamily fam, bool darkMode) const noexcept;
    juce::StringArray getValidationWarnings() const;

    // Guard-Rail Accessibilità & Contrasto WCAG 2.2 AA
    static float computeRelativeLuminance(juce::Colour c) noexcept;
    static float computeContrastRatio(juce::Colour a, juce::Colour b) noexcept;
    static juce::Colour ensureTextContrast(juce::Colour fg, juce::Colour bg, float minRatio = 4.5f) noexcept;
    static float colourDistanceRgb(juce::Colour a, juce::Colour b) noexcept;

    // Classificazione & Metadati delle 6 Famiglie
    static ModuleFamily classifyNodeFamily(const CanvasNode& node) noexcept;
    static ModuleFamily parseFamilyString(const juce::String& s) noexcept;
    static juce::String familyToString(ModuleFamily fam);
    static juce::String getFamilyLabel(ModuleFamily fam);
    static juce::String getFamilyBadge(ModuleFamily fam);
    static juce::String getFamilyRole(ModuleFamily fam);
    static juce::String getFamilyExamples(ModuleFamily fam);

    // Guard-Rail Inviolabile Forme Pin
    static PinShapeType getCanonicalPinShape(const juce::String& pinId) noexcept;
    static juce::String getPinShapeLabel(PinShapeType shape);

    static ThemeDefinition makeBuiltinDefaultTheme();
    static ThemeDefinition makeBuiltinComicTheme();

private:
    ThemeManager();
    static void validateAndSanitize(ThemeDefinition& def);
    static void sanitizePalette(ThemePalette& pal, const ThemePalette& fallback, bool isDark, juce::StringArray& warnings);

    mutable std::mutex mutex;
    ThemeDefinition activeTheme;
};

} // namespace mimo
