#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include "MimeHandCompanion.h"
#include <array>
#include <optional>
#include <vector>

namespace mimo
{

enum class OnboardingChapter : int
{
    Sound        = 0,
    RhythmBand   = 1,
    BodyVoice    = 2,
    TimelineLive = 3,
    Count        = 4
};

enum class OnboardingPhase : int
{
    Hidden = 0,
    Active = 1
};

struct CuratedOption
{
    juce::String catalogId;
    juce::String title;
    juce::String vibeTag;
    juce::Colour colour;
    int kind = 0; // 0 = strumento, 1 = effetto, 2 = ritmo/utility, 3 = input/sensore
};

struct OnboardingState
{
    OnboardingPhase phase = OnboardingPhase::Hidden;
    OnboardingChapter activeChapter = OnboardingChapter::Sound;
    int activeSubStep = 0;

    // 4 capitoli x max 3 micro-passi
    bool stepDone[4][3] = {
        { false, false, false },
        { false, false, false },
        { false, false, false },
        { false, false, false }
    };

    // Telemetria reale completamento
    int notesPlayed = 0;
    bool effectInserted = false;
    bool transportStarted = false;
    bool rhythmTouched = false;
    bool motionActive = false;
    bool visitedTimeline = false;
    bool visitedLive = false;
    bool sceneTriggered = false;

    // Adattamento silenzioso fuori dal tour
    bool showFullModeBanner = false;
    double bannerExpireSec = 0.0;
    bool fullModePromptDismissed = false;

    // Animazioni fluide 60 FPS
    juce::Rectangle<float> currentSpotlight;
    juce::Rectangle<float> targetSpotlight;
    bool hasSpotlight = false;
    bool spotlightInitialized = false;

    juce::Rectangle<float> cardRect;
    juce::Rectangle<float> targetCardRect;
    bool cardInitialized = false;

    float cuePhase = 0.0f;
    float haloPhase = 0.0f;
    float cardFade = 1.0f;
    float stepPulse = 0.0f;
    float sidebarShelfAnim = 0.0f;
    float idleSeconds = 0.0f;
    float textRevealChars = 0.0f;
    int chatChunkIdx = 0;
    juce::String lastPromptKey;

    // Stato connessioni reali e guida pin-to-pin
    bool moduleWiredToCore = false;
    bool instWiredToModule = false;
    bool eyeTriggerWired = false;
    bool effectWiredInAudio = false;
    bool rhythmWired = false;
    bool modWired = false;
    juce::String guideSrcNode;
    juce::String guideSrcPin;
    juce::String guideDstNode;
    juce::String guideDstPin;

    bool panAnimActive = false;
    juce::Point<float> panTarget { 0.0f, 0.0f };

    // Interazione UI Overlay & Recovery Reale
    juce::Point<float> lastMouse { -1.0f, -1.0f };
    int hoveredChoiceIdx = -1;
    int hoveredChapterPill = -1;
    bool resetTutorialArmed = false;
    int recoveryAction = 0; // 0=None, 1=RestoreMimo, 2=RestoreMixer, 3=Reconnect, 4=EnableAudio, 5=Recenter
    juce::String playfulNote;
    MimeHandState mimeHand;

    // ID nodi della sandbox creata dall'utente
    juce::String starterKbdId;
    juce::String starterInstId;
    juce::String starterEffectId;
    juce::String starterMixerId;
    juce::String starterRhythmId;
    juce::String starterDrumVoiceId;
    juce::String starterMotionId;

    // Poster progressivi gia mostrati nei vari capitoli
    std::array<bool, 4> shownChapterPosters { false, false, false, false };

    // Backup sicuro per rilancio su progetto esistente
    std::optional<GraphSnapshot> preTourBackup;
};

} // namespace mimo
