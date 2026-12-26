#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace mimo
{

class MiMOMascotChat
{
public:
    static void paintMascot(juce::Graphics& g,
                            bool useDarkArtwork,
                            juce::Rectangle<float> bounds,
                            float bobOffset = 0.0f,
                            float alpha = 1.0f);

    static void paintSpeechBubble(juce::Graphics& g,
                                  juce::Rectangle<float> bubbleRect,
                                  juce::Point<float> tailTip,
                                  juce::Colour accent,
                                  bool darkSurface,
                                  float alpha = 1.0f);

    static std::vector<juce::String> splitSpeechChunks(const juce::String& text, int maxChars = 92);

    static std::vector<juce::String> splitSpeechChunksToFit(const juce::String& text,
                                                            const juce::String& title,
                                                            float maxWidthPx,
                                                            float maxTotalHeightPx);

    static void drawComicBubbleText(juce::Graphics& g,
                                    juce::Rectangle<float> textArea,
                                    const juce::String& title,
                                    const juce::String& fullChunk,
                                    float revealChars,
                                    bool hasMoreChunks,
                                    int chunkIdx,
                                    int totalChunks,
                                    juce::Colour titleCol,
                                    juce::Colour bodyCol,
                                    float animTime);

    static void drawCrayonBannerTitle(juce::Graphics& g,
                                      juce::Rectangle<float> area,
                                      const juce::String& title,
                                      const juce::String& subtitle,
                                      juce::Colour accent,
                                      float revealProgress);
};

} // namespace mimo
