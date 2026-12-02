#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace mimo::data
{

struct AutomationPoint
{
    double beatPos = 0.0;
    float value = 0.5f; // normalized 0..1
};

struct AutomationLane
{
    juce::String nodeId;
    juce::String paramKey;
    juce::String label;
    juce::Colour colour { 0xFF38BDF8 };
    bool bypassed = false;
    std::vector<AutomationPoint> points;
};

/**
 * AutomationManager (Fase V4.9.2)
 * Motore per automazioni "Dipinte & Gestuali" (Motion Recording su manopole, fader, MIDI e Webcam 3D):
 * - Registrazione live con decimation a 1/16 beat (0.0625)
 * - Valutazione continua con interpolazione Catmull-Rom anti-gradino
 * - Disegno a mano libera nella corsia visuale con bypass per singolo parametro
 */
class AutomationManager
{
public:
    bool autoRecordEnabled = false;
    int selectedLaneIdx = -1;
    std::vector<AutomationLane> lanes;

    void recordPoint(const juce::String& nodeId,
                     const juce::String& paramKey,
                     const juce::String& label,
                     juce::Colour colour,
                     double beatPos,
                     float normVal);

    float evaluateLane(const AutomationLane& lane, double beatPos) const noexcept;
    void paintFreehand(int laneIdx, double beatPos, float normVal);
    void toggleBypass(int laneIdx);
    void clearLane(int laneIdx);
    void removeLane(int laneIdx);

    int findLaneIndex(const juce::String& nodeId, const juce::String& paramKey) const noexcept;
    double getMaxBeatLength() const noexcept;

    juce::var toVar() const;
    void fromVar(const juce::var& v);
};

} // namespace mimo::data
