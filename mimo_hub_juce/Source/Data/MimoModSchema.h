#pragma once

#include <juce_core/juce_core.h>
#include "../GUI/ThemeManager.h"
#include <mutex>
#include <optional>
#include <vector>

namespace mimo::data
{

enum class MimoEngineKind
{
    NativeCpp = 0,
    Vst3ClapBridge,
    LuaScript,
    CmajorDsp,
    IsfGlslShader
};

enum class ParamTier
{
    Basic = 0,
    Expert
};

enum class ParamCurve
{
    Linear = 0,
    Exp,
    Log,
    Stepped
};

enum class ControlWidgetKind
{
    Knob = 0,
    Slider,
    Toggle,
    Dropdown,
    LcdNumeric,
    Waveform,
    DrumPad,
    VuMeter,
    GroupBox
};

struct MimoPortSpec
{
    juce::String id;
    juce::String kind = "audio"; // audio, midi, trigger, sync, mod, visual
    juce::String label;
    bool isOutput = false;
    mimo::PinShapeType shapeType = mimo::PinShapeType::AudioCircle;
};

struct MimoParamSpec
{
    juce::String key;
    juce::String label;
    ParamTier tier = ParamTier::Basic;
    ControlWidgetKind control = ControlWidgetKind::Knob;
    float minVal = 0.0f;
    float maxVal = 1.0f;
    float defaultVal = 0.5f;
    juce::String unit;
    ParamCurve curve = ParamCurve::Linear;
    bool modulatable = true;
    juce::String description;
    juce::StringArray options; // Per controlli Dropdown
};

struct MimoLayoutWidget
{
    juce::String id;
    juce::String paramKey;
    ControlWidgetKind control = ControlWidgetKind::Knob;
    juce::String label;
    int x = 16; // Griglia 8px (relativo a body card)
    int y = 48;
    int w = 64;
    int h = 80;
};

struct MimoModLayout
{
    int widthUnits = 2;  // 1U..4U
    int heightUnits = 2; // 1U..4U
    int gridStepPx = 8;
    std::vector<MimoLayoutWidget> widgets;
};

struct MimoModManifest
{
    juce::String schemaVersion = "4.0";
    juce::String id;
    juce::String name;
    mimo::ModuleFamily family = mimo::ModuleFamily::Instrument;
    MimoEngineKind engine = MimoEngineKind::NativeCpp;
    juce::String entry;
    juce::String summary;
    std::vector<MimoPortSpec> inputs;
    std::vector<MimoPortSpec> outputs;
    std::vector<MimoParamSpec> parameters;
    juce::StringArray rockpiMacros; // Max 8 (console_macros / rockpi_macros)
    MimoModLayout layout;
    juce::File sourceDir;
    bool isValid = false;
    juce::StringArray validationWarnings;

    bool hasExpertParameters() const noexcept;
    const MimoParamSpec* findParameter(const juce::String& key) const noexcept;
};

// =============================================================================
// MimoModParser: Parsing, Validazione & Serializzazione (.mimomod)
// =============================================================================
class MimoModParser
{
public:
    static MimoModManifest loadFromDirectory(const juce::File& modDir);
    static void autoGenerateLayout(MimoModManifest& manifest);
    static void validateAndSanitize(MimoModManifest& manifest);

    static juce::String toManifestJson(const MimoModManifest& manifest);
    static juce::String toLayoutJson(const MimoModLayout& layout);

    static MimoEngineKind parseEngineKind(const juce::String& s) noexcept;
    static juce::String engineKindToString(MimoEngineKind k);
    static ParamTier parseParamTier(const juce::String& s) noexcept;
    static juce::String paramTierToString(ParamTier t);
    static ParamCurve parseParamCurve(const juce::String& s) noexcept;
    static juce::String paramCurveToString(ParamCurve c);
    static ControlWidgetKind parseControlKind(const juce::String& s) noexcept;
    static juce::String controlKindToString(ControlWidgetKind w);
    static int snapToGrid8(int v) noexcept;
};

// =============================================================================
// MimoModRegistry: Registro Globale Moduli Data-Driven (.mimomod)
// =============================================================================
class MimoModRegistry
{
public:
    static MimoModRegistry& instance();

    void rescan();
    void registerManifest(MimoModManifest manifest);
    std::optional<MimoModManifest> findById(const juce::String& modId) const;
    std::vector<MimoModManifest> getAllManifests() const;
    bool contains(const juce::String& modId) const;

private:
    MimoModRegistry();
    std::vector<juce::File> discoverModuleDirs() const;

    mutable std::mutex mutex;
    std::vector<MimoModManifest> manifests;
};

} // namespace mimo::data
