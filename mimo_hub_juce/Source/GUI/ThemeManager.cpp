#include "ThemeManager.h"
#include "ThemeAssetPack.h"
#include "CanvasGraph.h"
#include <cmath>

namespace mimo
{

namespace
{
juce::Colour parseHexColour(const juce::var& v, juce::Colour fallback)
{
    if (!v.isString())
        return fallback;
    juce::String s = v.toString().trim();
    if (s.startsWithChar('#'))
        s = s.substring(1);
    else if (s.startsWithIgnoreCase("0x"))
        s = s.substring(2);

    if (s.length() == 6)
        s = "ff" + s;
    if (s.length() != 8)
        return fallback;

    const uint32_t argb = static_cast<uint32_t>(s.getHexValue32());
    return juce::Colour(argb);
}

void loadPaletteFromVar(const juce::var& obj, ThemePalette& pal)
{
    if (!obj.isObject())
        return;

    auto readCol = [&](const char* key, juce::Colour& target)
    {
        if (obj.hasProperty(key))
            target = parseHexColour(obj[key], target);
    };

    readCol("paperBg",       pal.paperBg);
    readCol("paperCard",     pal.paperCard);
    readCol("polaroidWhite", pal.polaroidWhite);
    readCol("fountainInk",   pal.fountainInk);
    readCol("inkMuted",      pal.inkMuted);
    readCol("borderSubtle",  pal.borderSubtle);
    readCol("alarmRed",      pal.alarmRed);
    readCol("focusRing",     pal.focusRing);

    readCol("crayonCherry",  pal.crayonCherry);
    readCol("crayonOchre",   pal.crayonOchre);
    readCol("crayonSage",    pal.crayonSage);
    readCol("crayonCyan",    pal.crayonCyan);
    readCol("crayonLilac",   pal.crayonLilac);
    readCol("crayonPeach",   pal.crayonPeach);
    readCol("crayonMint",    pal.crayonMint);

    const auto famObj = obj["families"];
    if (famObj.isObject())
    {
        if (famObj.hasProperty("input"))      pal.familyInput      = parseHexColour(famObj["input"],      pal.familyInput);
        if (famObj.hasProperty("instrument")) pal.familyInstrument = parseHexColour(famObj["instrument"], pal.familyInstrument);
        if (famObj.hasProperty("effect"))     pal.familyEffect     = parseHexColour(famObj["effect"],     pal.familyEffect);
        if (famObj.hasProperty("tempo"))      pal.familyTempo      = parseHexColour(famObj["tempo"],      pal.familyTempo);
        if (famObj.hasProperty("mix"))        pal.familyMix        = parseHexColour(famObj["mix"],        pal.familyMix);
        if (famObj.hasProperty("visual"))     pal.familyVisual     = parseHexColour(famObj["visual"],     pal.familyVisual);
    }
}
} // namespace

juce::Colour ThemePalette::getFamilyColour(ModuleFamily fam) const noexcept
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return familyInput;
        case ModuleFamily::Instrument:  return familyInstrument;
        case ModuleFamily::Effect:      return familyEffect;
        case ModuleFamily::TempoBuddy:  return familyTempo;
        case ModuleFamily::MixOutput:   return familyMix;
        case ModuleFamily::VisualLight: return familyVisual;
        default:                        return familyInput;
    }
}

void ThemePalette::setFamilyColour(ModuleFamily fam, juce::Colour col) noexcept
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: familyInput      = col; break;
        case ModuleFamily::Instrument:  familyInstrument = col; break;
        case ModuleFamily::Effect:      familyEffect     = col; break;
        case ModuleFamily::TempoBuddy:  familyTempo      = col; break;
        case ModuleFamily::MixOutput:   familyMix        = col; break;
        case ModuleFamily::VisualLight: familyVisual     = col; break;
    }
}

ThemeManager& ThemeManager::instance()
{
    static ThemeManager mgr;
    return mgr;
}

ThemeManager::ThemeManager()
{
    activeTheme = makeBuiltinDefaultTheme();
    loadDefaultTheme();
}

ThemeDefinition ThemeManager::makeBuiltinDefaultTheme()
{
    ThemeDefinition def;
    def.id      = "default_sketchbook";
    def.name    = "Sketchbook & Studio (Default)";
    def.author  = "MiMO Studio";
    def.license = "MIT";

    // Light Mode ("Sketchbook / Cotton Paper" + 6 Famiglie V4)
    def.light.paperBg       = juce::Colour(0xfff3ecdc);
    def.light.paperCard     = juce::Colour(0xfff9f4e8);
    def.light.polaroidWhite = juce::Colour(0xfffcfaf2);
    def.light.fountainInk   = juce::Colour(0xff1f1a17);
    def.light.inkMuted      = juce::Colour(0xff6e6359);
    def.light.borderSubtle  = juce::Colour(0xffd8cfc0);
    def.light.alarmRed      = juce::Colour(0xffdc2626);
    def.light.focusRing     = juce::Colour(0xff1d4ed8);

    def.light.crayonCherry  = juce::Colour(0xffe76f6f);
    def.light.crayonOchre   = juce::Colour(0xffe9b949);
    def.light.crayonSage    = juce::Colour(0xff8fb996);
    def.light.crayonCyan    = juce::Colour(0xff5fb7d4);
    def.light.crayonLilac   = juce::Colour(0xffb39ddb);
    def.light.crayonPeach   = juce::Colour(0xfff4a261);
    def.light.crayonMint    = juce::Colour(0xff9fd8c4);

    def.light.familyInput      = juce::Colour(0xff0ea5e9);
    def.light.familyInstrument = juce::Colour(0xffe05a47);
    def.light.familyEffect     = juce::Colour(0xff8b5cf6);
    def.light.familyTempo      = juce::Colour(0xffd99b26);
    def.light.familyMix        = juce::Colour(0xff2e9e6b);
    def.light.familyVisual     = juce::Colour(0xffec4899);

    // Dark Mode ("Blueprint / Charcoal Studio" + 6 Famiglie V4)
    def.dark.paperBg       = juce::Colour(0xff16181d);
    def.dark.paperCard     = juce::Colour(0xff222631);
    def.dark.polaroidWhite = juce::Colour(0xff2d323e);
    def.dark.fountainInk   = juce::Colour(0xffedf1f7);
    def.dark.inkMuted      = juce::Colour(0xff9aa6b8);
    def.dark.borderSubtle  = juce::Colour(0xff323949);
    def.dark.alarmRed      = juce::Colour(0xffef4444);
    def.dark.focusRing     = juce::Colour(0xff93c5fd);

    def.dark.crayonCherry  = juce::Colour(0xffff7575);
    def.dark.crayonOchre   = juce::Colour(0xfff5cb58);
    def.dark.crayonSage    = juce::Colour(0xff7de493);
    def.dark.crayonCyan    = juce::Colour(0xff68bbf8);
    def.dark.crayonLilac   = juce::Colour(0xffcca8f9);
    def.dark.crayonPeach   = juce::Colour(0xffff9f64);
    def.dark.crayonMint    = juce::Colour(0xff60d892);

    def.dark.familyInput      = juce::Colour(0xff38bdf8);
    def.dark.familyInstrument = juce::Colour(0xfff27464);
    def.dark.familyEffect     = juce::Colour(0xffa78bfa);
    def.dark.familyTempo      = juce::Colour(0xfff4b942);
    def.dark.familyMix        = juce::Colour(0xff4ade80);
    def.dark.familyVisual     = juce::Colour(0xfff472b6);

    validateAndSanitize(def);
    return def;
}

ThemeDefinition ThemeManager::makeBuiltinComicTheme()
{
    ThemeDefinition def;
    def.id      = "mimo_comic_sketch";
    def.name    = "Fumetto MiMO";
    def.author  = "MiMO Studio";
    def.license = "MIT";

    def.metrics.cardCornerRadius = 15.0f;
    def.metrics.strokeWidth      = 2.4f;
    def.metrics.gridStepPx       = 8;
    def.metrics.baseFontSize     = 13.0f;
    def.metrics.comicStyle       = true;

    // Light Mode ("Carta Cotone 300g & Pastelli" + inchiostro fumetto scuro)
    def.light.paperBg       = juce::Colour(0xfff2e9d8);
    def.light.paperCard     = juce::Colour(0xfffffbf2);
    def.light.polaroidWhite = juce::Colour(0xffffffff);
    def.light.fountainInk   = juce::Colour(0xff191716);
    def.light.inkMuted      = juce::Colour(0xff5a5248);
    def.light.borderSubtle  = juce::Colour(0xff191716);
    def.light.alarmRed      = juce::Colour(0xffd9383a);
    def.light.focusRing     = juce::Colour(0xff125a9e);

    def.light.crayonCherry  = juce::Colour(0xffe25950);
    def.light.crayonOchre   = juce::Colour(0xffd99518);
    def.light.crayonSage    = juce::Colour(0xff229d69);
    def.light.crayonCyan    = juce::Colour(0xff1678be);
    def.light.crayonLilac   = juce::Colour(0xff7b4cdd);
    def.light.crayonPeach   = juce::Colour(0xffea7d4a);
    def.light.crayonMint    = juce::Colour(0xff38b889);

    def.light.familyInput      = juce::Colour(0xff1678be);
    def.light.familyInstrument = juce::Colour(0xffe25950);
    def.light.familyEffect     = juce::Colour(0xff7b4cdd);
    def.light.familyTempo      = juce::Colour(0xffd99518);
    def.light.familyMix        = juce::Colour(0xff229d69);
    def.light.familyVisual     = juce::Colour(0xffcc457c);

    // Dark Mode ("Lavagna & Cartoncino Fumetto" sollevato per far risaltare contorni e ombre dure)
    def.dark.paperBg       = juce::Colour(0xff1b2230);
    def.dark.paperCard     = juce::Colour(0xff27344a);
    def.dark.polaroidWhite = juce::Colour(0xff31415c);
    def.dark.fountainInk   = juce::Colour(0xfffffbf2);
    def.dark.inkMuted      = juce::Colour(0xffc2cedf);
    def.dark.borderSubtle  = juce::Colour(0xff0d1017);
    def.dark.alarmRed      = juce::Colour(0xffff5a5f);
    def.dark.focusRing     = juce::Colour(0xff38bdf8);

    def.dark.crayonCherry  = juce::Colour(0xfff47a72);
    def.dark.crayonOchre   = juce::Colour(0xffffca54);
    def.dark.crayonSage    = juce::Colour(0xff42ce90);
    def.dark.crayonCyan    = juce::Colour(0xff38b6e8);
    def.dark.crayonLilac   = juce::Colour(0xffa682f5);
    def.dark.crayonPeach   = juce::Colour(0xffff9b6a);
    def.dark.crayonMint    = juce::Colour(0xff42ce90);

    def.dark.familyInput      = juce::Colour(0xff38b6e8);
    def.dark.familyInstrument = juce::Colour(0xfff47a72);
    def.dark.familyEffect     = juce::Colour(0xffa682f5);
    def.dark.familyTempo      = juce::Colour(0xffffca54);
    def.dark.familyMix        = juce::Colour(0xff42ce90);
    def.dark.familyVisual     = juce::Colour(0xfff06da2);

    validateAndSanitize(def);
    return def;
}

std::vector<juce::File> ThemeManager::discoverThemeFiles() const
{
    std::vector<juce::File> results;
    std::vector<juce::File> searchDirs;

    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd    = juce::File::getCurrentWorkingDirectory();
    const auto docs   = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MiMO/Themes");

    searchDirs.push_back(exeDir.getChildFile("Resources/themes"));
    searchDirs.push_back(cwd.getChildFile("Resources/themes"));
    searchDirs.push_back(cwd.getChildFile("mimo_hub_juce/Resources/themes"));
    searchDirs.push_back(exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("Resources/themes"));
    searchDirs.push_back(docs);

    juce::StringArray seenPaths;
    for (const auto& dir : searchDirs)
    {
        if (!dir.isDirectory())
            continue;
        for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.json"))
        {
            const auto norm = f.getFullPathName().toLowerCase();
            if (!seenPaths.contains(norm))
            {
                seenPaths.add(norm);
                results.push_back(f);
            }
        }
    }
    return results;
}

bool ThemeManager::loadDefaultTheme()
{
    ThemeAssetPack::instance().clear();
    const auto files = discoverThemeFiles();
    for (const auto& f : files)
    {
        if (f.getFileNameWithoutExtension().equalsIgnoreCase("default_sketchbook"))
            return loadThemeFromFile(f);
    }

    const std::lock_guard<std::mutex> lock(mutex);
    activeTheme = makeBuiltinDefaultTheme();
    return true;
}

bool ThemeManager::loadThemeFromFile(const juce::File& jsonFile)
{
    if (!jsonFile.existsAsFile())
        return false;

    const auto parsed = juce::JSON::parse(jsonFile.loadFileAsString());
    if (!parsed.isObject())
        return false;

    ThemeDefinition def = makeBuiltinDefaultTheme();
    if (parsed.hasProperty("id"))      def.id      = parsed["id"].toString().trim();
    if (parsed.hasProperty("name"))    def.name    = parsed["name"].toString().trim();
    if (parsed.hasProperty("author"))  def.author  = parsed["author"].toString().trim();
    if (parsed.hasProperty("license")) def.license = parsed["license"].toString().trim();

    if (def.id.isEmpty())   def.id   = jsonFile.getFileNameWithoutExtension();
    if (def.name.isEmpty()) def.name = def.id;

    const auto mObj = parsed["metrics"];
    if (mObj.isObject())
    {
        if (mObj.hasProperty("cardCornerRadius")) def.metrics.cardCornerRadius = juce::jlimit(2.0f, 16.0f, static_cast<float>(mObj["cardCornerRadius"]));
        if (mObj.hasProperty("strokeWidth"))      def.metrics.strokeWidth      = juce::jlimit(1.0f, 4.0f,  static_cast<float>(mObj["strokeWidth"]));
        if (mObj.hasProperty("gridStepPx"))       def.metrics.gridStepPx       = juce::jlimit(4,    16,    static_cast<int>(mObj["gridStepPx"]));
        if (mObj.hasProperty("baseFontSize"))     def.metrics.baseFontSize     = juce::jlimit(11.0f, 18.0f, static_cast<float>(mObj["baseFontSize"]));
        if (mObj.hasProperty("comicStyle"))       def.metrics.comicStyle       = static_cast<bool>(mObj["comicStyle"]);
    }

    loadPaletteFromVar(parsed["light"], def.light);
    loadPaletteFromVar(parsed["dark"],  def.dark);
    validateAndSanitize(def);

    ThemeAssetPack::instance().loadFromThemeJson(parsed, jsonFile.getParentDirectory());

    const std::lock_guard<std::mutex> lock(mutex);
    activeTheme = std::move(def);
    return true;
}

bool ThemeManager::loadThemeByIdOrName(const juce::String& idOrName)
{
    const auto q = idOrName.trim();
    if (q.isEmpty() || q.equalsIgnoreCase("default_sketchbook") ||
        q.equalsIgnoreCase("Studio Classico") || q.equalsIgnoreCase("Sketchbook & Studio (Default)"))
        return loadDefaultTheme();

    if (q.equalsIgnoreCase("mimo_comic_sketch") || q.equalsIgnoreCase("Fumetto MiMO"))
    {
        ThemeAssetPack::instance().clear();
        const std::lock_guard<std::mutex> lock(mutex);
        activeTheme = makeBuiltinComicTheme();
        return true;
    }

    for (const auto& f : discoverThemeFiles())
    {
        if (f.getFileNameWithoutExtension().equalsIgnoreCase(q))
            return loadThemeFromFile(f);

        const auto parsed = juce::JSON::parse(f.loadFileAsString());
        if (parsed.isObject())
        {
            if (parsed["id"].toString().equalsIgnoreCase(q) || parsed["name"].toString().equalsIgnoreCase(q))
                return loadThemeFromFile(f);
        }
    }
    return false;
}

juce::StringArray ThemeManager::getAvailableThemeNames() const
{
    juce::StringArray names;
    names.add("Sketchbook & Studio (Default)");
    names.add("Fumetto MiMO");
    for (const auto& f : discoverThemeFiles())
    {
        const auto parsed = juce::JSON::parse(f.loadFileAsString());
        if (parsed.isObject() && parsed["name"].toString().isNotEmpty())
            names.addIfNotAlreadyThere(parsed["name"].toString());
        else
            names.addIfNotAlreadyThere(f.getFileNameWithoutExtension());
    }
    return names;
}

juce::String ThemeManager::getActiveThemeId() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return activeTheme.id;
}

juce::String ThemeManager::getActiveThemeName() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return activeTheme.name;
}

const ThemePalette& ThemeManager::getActivePalette(bool darkMode) const noexcept
{
    return darkMode ? activeTheme.dark : activeTheme.light;
}

const ThemeMetrics& ThemeManager::getMetrics() const noexcept
{
    return activeTheme.metrics;
}

juce::Colour ThemeManager::getFamilyColour(ModuleFamily fam, bool darkMode) const noexcept
{
    return getActivePalette(darkMode).getFamilyColour(fam);
}

juce::StringArray ThemeManager::getValidationWarnings() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return activeTheme.validationWarnings;
}

float ThemeManager::computeRelativeLuminance(juce::Colour c) noexcept
{
    auto lin = [](float srgb) noexcept -> float
    {
        return (srgb <= 0.03928f) ? (srgb / 12.92f) : std::pow((srgb + 0.055f) / 1.055f, 2.4f);
    };
    const float r = lin(c.getFloatRed());
    const float g = lin(c.getFloatGreen());
    const float b = lin(c.getFloatBlue());
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

float ThemeManager::computeContrastRatio(juce::Colour a, juce::Colour b) noexcept
{
    const float la = computeRelativeLuminance(a);
    const float lb = computeRelativeLuminance(b);
    const float l1 = std::max(la, lb);
    const float l2 = std::min(la, lb);
    return (l1 + 0.05f) / (l2 + 0.05f);
}

juce::Colour ThemeManager::ensureTextContrast(juce::Colour fg, juce::Colour bg, float minRatio) noexcept
{
    if (computeContrastRatio(fg, bg) >= minRatio)
        return fg;

    const float bgLum = computeRelativeLuminance(bg);
    const juce::Colour target = (bgLum < 0.45f) ? juce::Colours::white : juce::Colour(0xff111111);

    juce::Colour adjusted = fg;
    for (int step = 1; step <= 20; ++step)
    {
        const float t = static_cast<float>(step) / 20.0f;
        adjusted = fg.interpolatedWith(target, t);
        if (computeContrastRatio(adjusted, bg) >= minRatio)
            return adjusted;
    }
    return target;
}

float ThemeManager::colourDistanceRgb(juce::Colour a, juce::Colour b) noexcept
{
    const float dr = static_cast<float>(a.getRed())   - static_cast<float>(b.getRed());
    const float dg = static_cast<float>(a.getGreen()) - static_cast<float>(b.getGreen());
    const float db = static_cast<float>(a.getBlue())  - static_cast<float>(b.getBlue());
    return std::sqrt(dr * dr + dg * dg + db * db);
}

void ThemeManager::sanitizePalette(ThemePalette& pal, const ThemePalette& fallback, bool isDark, juce::StringArray& warnings)
{
    const juce::String modeTag = isDark ? "dark" : "light";

    // Guard-Rail 1: Le 6 famiglie devono restare chiaramente distinguibili (nessun collasso cromatico)
    static constexpr ModuleFamily kAllFamilies[6] = {
        ModuleFamily::InputSensor, ModuleFamily::Instrument, ModuleFamily::Effect,
        ModuleFamily::TempoBuddy,  ModuleFamily::MixOutput,  ModuleFamily::VisualLight
    };

    for (int i = 0; i < 6; ++i)
    {
        for (int j = i + 1; j < 6; ++j)
        {
            const juce::Colour ci = pal.getFamilyColour(kAllFamilies[i]);
            const juce::Colour cj = pal.getFamilyColour(kAllFamilies[j]);
            if (colourDistanceRgb(ci, cj) < 55.0f)
            {
                pal.setFamilyColour(kAllFamilies[j], fallback.getFamilyColour(kAllFamilies[j]));
                warnings.add("Guard-rail (" + modeTag + "): colore famiglia '"
                             + familyToString(kAllFamilies[j]) + "' troppo simile a '"
                             + familyToString(kAllFamilies[i]) + "', ripristinato.");
            }
        }
    }

    // Guard-Rail 2: Contrasto minimo testo >= 4.5:1 su paperCard e paperBg (WCAG 2.2 AA)
    const juce::Colour origInk = pal.fountainInk;
    pal.fountainInk = ensureTextContrast(pal.fountainInk, pal.paperCard, 4.5f);
    pal.fountainInk = ensureTextContrast(pal.fountainInk, pal.paperBg,   4.5f);
    if (pal.fountainInk != origInk)
        warnings.add("Guard-rail (" + modeTag + "): contrasto fountainInk regolato a >= 4.5:1.");

    pal.inkMuted = ensureTextContrast(pal.inkMuted, pal.paperCard, 3.2f);
}

void ThemeManager::validateAndSanitize(ThemeDefinition& def)
{
    def.validationWarnings.clear();
    ThemeDefinition defaults;
    // Defaults raw senza ricorsione
    defaults.light.paperBg       = juce::Colour(0xfff3ecdc);
    defaults.light.paperCard     = juce::Colour(0xfff9f4e8);
    defaults.light.familyInput      = juce::Colour(0xff0ea5e9);
    defaults.light.familyInstrument = juce::Colour(0xffe05a47);
    defaults.light.familyEffect     = juce::Colour(0xff8b5cf6);
    defaults.light.familyTempo      = juce::Colour(0xffd99b26);
    defaults.light.familyMix        = juce::Colour(0xff2e9e6b);
    defaults.light.familyVisual     = juce::Colour(0xffec4899);

    defaults.dark.paperBg       = juce::Colour(0xff16181d);
    defaults.dark.paperCard     = juce::Colour(0xff222631);
    defaults.dark.familyInput      = juce::Colour(0xff38bdf8);
    defaults.dark.familyInstrument = juce::Colour(0xfff27464);
    defaults.dark.familyEffect     = juce::Colour(0xffa78bfa);
    defaults.dark.familyTempo      = juce::Colour(0xfff4b942);
    defaults.dark.familyMix        = juce::Colour(0xff4ade80);
    defaults.dark.familyVisual     = juce::Colour(0xfff472b6);

    sanitizePalette(def.light, defaults.light, false, def.validationWarnings);
    sanitizePalette(def.dark,  defaults.dark,  true,  def.validationWarnings);
}

ModuleFamily ThemeManager::classifyNodeFamily(const CanvasNode& node) noexcept
{
    if (node.type == NodeType::MasterOut || node.type == NodeType::SongMixer
        || node.id.startsWithIgnoreCase("node-song-mixer") || node.id.startsWithIgnoreCase("node-submaster")
        || node.id.startsWithIgnoreCase("ut-looper-tape") || node.id.containsIgnoreCase("looper")
        || node.id.startsWithIgnoreCase("track-node") || node.id.startsWithIgnoreCase("mixer"))
        return ModuleFamily::MixOutput;

    if (node.id.startsWithIgnoreCase("vis-") || node.id.containsIgnoreCase("visual") || node.id.containsIgnoreCase("projector")
        || node.id.containsIgnoreCase("wled") || node.id.containsIgnoreCase("dmx"))
        return ModuleFamily::VisualLight;

    if (node.type == NodeType::HardwareModule || node.type == NodeType::RockPiCentral)
        return ModuleFamily::InputSensor;

    if (node.type == NodeType::NestedEffect)
        return ModuleFamily::Effect;

    if (CanvasGraphHelper::isUtilityNodeId(node.id))
        return ModuleFamily::TempoBuddy;

    if (node.type == NodeType::InstrumentNode)
        return ModuleFamily::Instrument;

    return ModuleFamily::InputSensor;
}

ModuleFamily ThemeManager::parseFamilyString(const juce::String& s) noexcept
{
    const auto k = s.trim().toLowerCase();
    if (k == "input" || k == "sensor" || k == "input_sensor")   return ModuleFamily::InputSensor;
    if (k == "instrument" || k == "sampler" || k == "synth")     return ModuleFamily::Instrument;
    if (k == "effect" || k == "fx")                              return ModuleFamily::Effect;
    if (k == "tempo" || k == "buddy" || k == "tempo_buddy")      return ModuleFamily::TempoBuddy;
    if (k == "mix" || k == "output" || k == "mix_output")        return ModuleFamily::MixOutput;
    if (k == "visual" || k == "light" || k == "visual_light")    return ModuleFamily::VisualLight;
    return ModuleFamily::Instrument;
}

juce::String ThemeManager::familyToString(ModuleFamily fam)
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return "input";
        case ModuleFamily::Instrument:  return "instrument";
        case ModuleFamily::Effect:      return "effect";
        case ModuleFamily::TempoBuddy:  return "tempo";
        case ModuleFamily::MixOutput:   return "mix";
        case ModuleFamily::VisualLight: return "visual";
        default:                        return "instrument";
    }
}

juce::String ThemeManager::getFamilyLabel(ModuleFamily fam)
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return juce::String(juce::CharPointer_UTF8("Input & Sensori"));
        case ModuleFamily::Instrument:  return juce::String(juce::CharPointer_UTF8("Strumenti & Sampler"));
        case ModuleFamily::Effect:      return juce::String(juce::CharPointer_UTF8("Effetti Audio"));
        case ModuleFamily::TempoBuddy:  return juce::String(juce::CharPointer_UTF8("Tempo & Buddy"));
        case ModuleFamily::MixOutput:   return juce::String(juce::CharPointer_UTF8("Mix & Uscita"));
        case ModuleFamily::VisualLight: return juce::String(juce::CharPointer_UTF8("Visual & Luci"));
        default:                        return "Strumenti";
    }
}

juce::String ThemeManager::getFamilyBadge(ModuleFamily fam)
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return "INPUT";
        case ModuleFamily::Instrument:  return "STRUM";
        case ModuleFamily::Effect:      return "FX";
        case ModuleFamily::TempoBuddy:  return "TEMPO";
        case ModuleFamily::MixOutput:   return "MIX";
        case ModuleFamily::VisualLight: return "VISUAL";
        default:                        return "MOD";
    }
}

juce::String ThemeManager::getFamilyRole(ModuleFamily fam)
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return juce::String(juce::CharPointer_UTF8("Il mondo fisico che entra nel canvas"));
        case ModuleFamily::Instrument:  return juce::String(juce::CharPointer_UTF8("Chi genera il suono (Synth, SF2, Sampler, VST3)"));
        case ModuleFamily::Effect:      return juce::String(juce::CharPointer_UTF8("Chi trasforma il suono (Filtri, Delay, Riverberi)"));
        case ModuleFamily::TempoBuddy:  return juce::String(juce::CharPointer_UTF8("Chi dirige ritmo, tempo, accordi e modulazioni"));
        case ModuleFamily::MixOutput:   return juce::String(juce::CharPointer_UTF8("Dove si unisce, bilancia ed esce il suono"));
        case ModuleFamily::VisualLight: return juce::String(juce::CharPointer_UTF8("Ciò che illumina, proietta e sincronizza luci"));
        default:                        return {};
    }
}

juce::String ThemeManager::getFamilyExamples(ModuleFamily fam)
{
    switch (fam)
    {
        case ModuleFamily::InputSensor: return "Webcam 3D, Piezo Drum, Microfono, Tastiera/Controller MIDI";
        case ModuleFamily::Instrument:  return "Sound Bank SF2, Synth VA, Karplus Pluck, Sampler, VST3";
        case ModuleFamily::Effect:      return "ZDF SVF, Moog Ladder, MS-20, Tape Echo, FDN Reverb";
        case ModuleFamily::TempoBuddy:  return "Buddy BPM, Buddy Steps, Grids, Marbles, Sequencer, LFO";
        case ModuleFamily::MixOutput:   return "Song Part Mixer, Sub-Master, Tape Looper, Master Out";
        case ModuleFamily::VisualLight: return "Video/Shader ISF, Stage Projector Out, WLED, Art-Net DMX";
        default:                        return {};
    }
}

PinShapeType ThemeManager::getCanonicalPinShape(const juce::String& pinId) noexcept
{
    if (pinId.startsWithIgnoreCase("visual:") || pinId.startsWithIgnoreCase("dmx:") || pinId.startsWithIgnoreCase("video:"))
        return PinShapeType::VisualHexagon;
    if (pinId.startsWithIgnoreCase("sync:"))
        return PinShapeType::SyncSquare;
    if (pinId.startsWithIgnoreCase("midi:") || pinId.startsWithIgnoreCase("note:"))
        return PinShapeType::MidiPentagon;
    if (pinId.startsWithIgnoreCase("trigger:") || pinId.startsWithIgnoreCase("trig:"))
        return PinShapeType::TriggerDiamond;
    if (pinId.startsWithIgnoreCase("mod:") || pinId.startsWithIgnoreCase("cv:") || pinId.startsWithIgnoreCase("param:"))
        return PinShapeType::ModulationTri;
    return PinShapeType::AudioCircle;
}

juce::String ThemeManager::getPinShapeLabel(PinShapeType shape)
{
    switch (shape)
    {
        case PinShapeType::AudioCircle:    return juce::String(juce::CharPointer_UTF8("● Cerchio (Audio Stereo / Link)"));
        case PinShapeType::TriggerDiamond: return juce::String(juce::CharPointer_UTF8("◆ Rombo (Trigger / Impulso)"));
        case PinShapeType::ModulationTri:  return juce::String(juce::CharPointer_UTF8("▲ Triangolo (CV / Modulazione)"));
        case PinShapeType::SyncSquare:     return juce::String(juce::CharPointer_UTF8("■ Quadrato (Sync BPM / Steps / Chord)"));
        case PinShapeType::MidiPentagon:   return juce::String(juce::CharPointer_UTF8("⬟ Pentagono (Note MIDI In/Out)"));
        case PinShapeType::VisualHexagon:  return juce::String(juce::CharPointer_UTF8("⬡ Esagono (Video / ISF / DMX / WLED)"));
        default:                           return "Pin";
    }
}

} // namespace mimo
