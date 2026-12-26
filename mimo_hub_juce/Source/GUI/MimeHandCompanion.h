#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mimo
{

class MainComponent;

enum class MimePose : int
{
    Pointing = 0,
    OpenHand = 1,
    Grabbing = 2,
    Tapping  = 3,
    ThumbsUp = 4,
    Shrug    = 5,
    Waving   = 6
};

struct MimeHandStyleParams
{
    float palmWidth         = 21.5f;
    float palmHeight        = 20.5f;
    float palmCorner        = 8.5f;
    float fingerThickness   = 3.25f;
    float fingerLengthScale = 1.06f;
    float thumbScale        = 0.94f;
    float cuffWidth         = 19.5f;
    float cuffHeight        = 6.2f;
    float strokeWidth       = 1.7f;
    float overallScale      = 1.0f;

    static MimeHandStyleParams makeSlimDefault() noexcept { return {}; }
    static MimeHandStyleParams makeClassicOriginal() noexcept
    {
        MimeHandStyleParams p;
        p.palmWidth         = 26.0f;
        p.palmHeight        = 22.5f;
        p.palmCorner        = 10.0f;
        p.fingerThickness   = 3.6f;
        p.fingerLengthScale = 1.0f;
        p.thumbScale        = 1.0f;
        p.cuffWidth         = 23.0f;
        p.cuffHeight        = 7.0f;
        p.strokeWidth       = 1.8f;
        p.overallScale      = 1.0f;
        return p;
    }
};

struct MimeHandState
{
    std::array<juce::Image, 7> customPngs;
    std::array<bool, 7> customLoaded { false, false, false, false, false, false, false };
};

class MimeHandCompanion
{
public:
    static MimeHandStyleParams& getStyleParams();
    static bool saveStyleParams(const MimeHandStyleParams& p);
    static void resetStyleToSlim();
    static void resetStyleToClassic();

    static void paintMimeGlove(juce::Graphics& g,
                               MimeHandState& state,
                               MimePose pose,
                               juce::Point<float> tipPos,
                               float scale,
                               float rotationRad,
                               float alpha = 1.0f);

    static void paintChoreography(juce::Graphics& g,
                                  MainComponent& comp,
                                  MimeHandState& state,
                                  juce::Point<float> fromScreen,
                                  juce::Point<float> toScreen,
                                  bool isDragChoreo,
                                  bool isPlayTap,
                                  bool isShrugOrWave,
                                  juce::Colour accent,
                                  float cuePhase,
                                  float haloPhase);
};

} // namespace mimo
