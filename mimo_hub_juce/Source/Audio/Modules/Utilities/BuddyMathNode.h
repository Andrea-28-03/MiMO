#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mimo::dsp
{

// ============================================================================
// BuddyMathNode ("buddy-math")
// Blender-style dynamic Math Node per segnali CV in MiMO Hub:
// - 16 operazioni raggruppate (Aritmetica, Curve/Forma, Confronto/Range)
// - Numero dinamico di ingressi (1, 2 o 3 pin mod:a / mod:b / mod:c)
// - Clamp opzionale [0..1]
// ============================================================================
class BuddyMathNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class Operation : int
    {
        Add = 0,          // A + B
        Subtract = 1,     // A - B
        Multiply = 2,     // A * B
        Divide = 3,       // A / B
        MultiplyAdd = 4,  // A * B + C  (3 ingressi)
        Power = 5,        // pow(max(0, A), B * 4)
        Modulo = 6,       // fmod(A, B)
        Sine = 7,         // 0.5 + 0.5 * sin(A * 2pi)  (1 ingresso)
        Invert = 8,       // 1.0 - A                   (1 ingresso)
        Absolute = 9,     // abs(A * 2 - 1)            (1 ingresso)
        Minimum = 10,     // min(A, B)
        Maximum = 11,     // max(A, B)
        SmoothMin = 12,   // smoothmin(A, B, C)        (3 ingressi)
        GreaterThan = 13, // (A > B) ? 1 : 0
        LessThan = 14,    // (A < B) ? 1 : 0
        MapRange = 15     // B + A * (C - B)           (3 ingressi: Val, Min, Max)
    };

    static constexpr int kNumOperations = 16;

    BuddyMathNode()
    {
        recalculate();
    }

    void reset(double /*sampleRate*/) noexcept override { recalculate(); }
    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

    static int getInputArity(int opIdx) noexcept
    {
        switch (static_cast<Operation>(juce::jlimit(0, kNumOperations - 1, opIdx)))
        {
            case Operation::Sine:
            case Operation::Invert:
            case Operation::Absolute:
                return 1;
            case Operation::MultiplyAdd:
            case Operation::SmoothMin:
            case Operation::MapRange:
                return 3;
            default:
                return 2;
        }
    }

    static const char* getOperationName(int opIdx) noexcept
    {
        switch (static_cast<Operation>(juce::jlimit(0, kNumOperations - 1, opIdx)))
        {
            case Operation::Add:         return "Add";
            case Operation::Subtract:    return "Subtract";
            case Operation::Multiply:    return "Multiply";
            case Operation::Divide:      return "Divide";
            case Operation::MultiplyAdd: return "Multiply Add";
            case Operation::Power:       return "Power";
            case Operation::Modulo:      return "Modulo";
            case Operation::Sine:        return "Sine Wave";
            case Operation::Invert:      return "Invert (1-x)";
            case Operation::Absolute:    return "Ping-Pong Abs";
            case Operation::Minimum:     return "Minimum";
            case Operation::Maximum:     return "Maximum";
            case Operation::SmoothMin:   return "Smooth Min";
            case Operation::GreaterThan: return "Greater Than";
            case Operation::LessThan:    return "Less Than";
            case Operation::MapRange:    return "Map Range";
            default:                     return "Math";
        }
    }

    static const char* getOperationSymbol(int opIdx) noexcept
    {
        switch (static_cast<Operation>(juce::jlimit(0, kNumOperations - 1, opIdx)))
        {
            case Operation::Add:         return "+";
            case Operation::Subtract:    return "-";
            case Operation::Multiply:    return "x";
            case Operation::Divide:      return "/";
            case Operation::MultiplyAdd: return "*+";
            case Operation::Power:       return "^";
            case Operation::Modulo:      return "%";
            case Operation::Sine:        return "SIN";
            case Operation::Invert:      return "1-x";
            case Operation::Absolute:    return "|x|";
            case Operation::Minimum:     return "MIN";
            case Operation::Maximum:     return "MAX";
            case Operation::SmoothMin:   return "SMIN";
            case Operation::GreaterThan: return ">";
            case Operation::LessThan:    return "<";
            case Operation::MapRange:    return "MAP";
            default:                     return "=";
        }
    }

    static const char* getInputLabel(int opIdx, int slot) noexcept
    {
        const auto op = static_cast<Operation>(juce::jlimit(0, kNumOperations - 1, opIdx));
        if (op == Operation::MultiplyAdd)
        {
            if (slot == 0) return "Value";
            if (slot == 1) return "Multiplier";
            return "Addend";
        }
        if (op == Operation::Power)
            return (slot == 0) ? "Base" : "Exponent";
        if (op == Operation::GreaterThan || op == Operation::LessThan)
            return (slot == 0) ? "Value" : "Threshold";
        if (op == Operation::SmoothMin)
        {
            if (slot == 0) return "Value A";
            if (slot == 1) return "Value B";
            return "Smooth";
        }
        if (op == Operation::MapRange)
        {
            if (slot == 0) return "Value";
            if (slot == 1) return "To Min";
            return "To Max";
        }
        if (slot == 0) return "Value A";
        if (slot == 1) return "Value B";
        return "Value C";
    }

    void setOperation(int opIdx) noexcept
    {
        op.store(juce::jlimit(0, kNumOperations - 1, opIdx));
        recalculate();
    }

    int getOperationIdx() const noexcept { return op.load(); }
    bool isClamped() const noexcept { return clampOutput.load(); }
    void setClamp(bool c) noexcept { clampOutput.store(c); recalculate(); }

    void setParameter(const juce::String& paramKey, float value) override
    {
        if (paramKey == "op" || paramKey == "mode" || paramKey == "operation")
        {
            // UI sends integer 0..15 directly
            op.store(juce::jlimit(0, kNumOperations - 1, juce::roundToInt(value)));
            recalculate();
        }
        else if (paramKey == "clamp")
        {
            clampOutput.store(value >= 0.5f);
            recalculate();
        }
        else if (paramKey == "a" || paramKey == "val_a" || paramKey == "mod:a" || paramKey == "mod:in" || paramKey == "in")
        {
            valA.store(juce::jlimit(0.0f, 1.0f, value));
            recalculate();
        }
        else if (paramKey == "b" || paramKey == "val_b" || paramKey == "mod:b")
        {
            valB.store(juce::jlimit(0.0f, 1.0f, value));
            recalculate();
        }
        else if (paramKey == "c" || paramKey == "val_c" || paramKey == "mod:c")
        {
            valC.store(juce::jlimit(0.0f, 1.0f, value));
            recalculate();
        }
    }

    float getModulationValue(const juce::String& pinId) const noexcept override
    {
        if (pinId == "mod:a") return valA.load();
        if (pinId == "mod:b") return valB.load();
        if (pinId == "mod:c") return valC.load();
        return resultCv.load();
    }

    float getValA() const noexcept { return valA.load(); }
    float getValB() const noexcept { return valB.load(); }
    float getValC() const noexcept { return valC.load(); }
    float getResult() const noexcept { return resultCv.load(); }

private:
    void recalculate() noexcept
    {
        const float a = valA.load();
        const float b = valB.load();
        const float c = valC.load();
        const auto curOp = static_cast<Operation>(op.load());
        float res = 0.0f;

        switch (curOp)
        {
            case Operation::Add:         res = a + b; break;
            case Operation::Subtract:    res = a - b; break;
            case Operation::Multiply:    res = a * b; break;
            case Operation::Divide:      res = (std::abs(b) > 0.001f) ? (a / b) : 0.0f; break;
            case Operation::MultiplyAdd: res = a * b + c; break;
            case Operation::Power:       res = std::pow(std::max(0.0f, a), b * 4.0f); break;
            case Operation::Modulo:      res = (b > 0.001f) ? std::fmod(a, b) : 0.0f; break;
            case Operation::Sine:        res = 0.5f + 0.5f * std::sin(a * 6.2831853f); break;
            case Operation::Invert:      res = 1.0f - a; break;
            case Operation::Absolute:    res = std::abs(a * 2.0f - 1.0f); break;
            case Operation::Minimum:     res = std::min(a, b); break;
            case Operation::Maximum:     res = std::max(a, b); break;
            case Operation::SmoothMin:
            {
                const float k = std::max(0.001f, c);
                const float h = juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * (b - a) / k);
                res = juce::jmap(h, b, a) - k * h * (1.0f - h);
                break;
            }
            case Operation::GreaterThan: res = (a > b) ? 1.0f : 0.0f; break;
            case Operation::LessThan:    res = (a < b) ? 1.0f : 0.0f; break;
            case Operation::MapRange:    res = b + a * (c - b); break;
            default:                     res = a; break;
        }

        if (clampOutput.load())
            res = juce::jlimit(0.0f, 1.0f, res);
        else
            res = juce::jlimit(-2.0f, 2.0f, res);

        resultCv.store(res);
    }

    std::atomic<float> valA { 0.5f };
    std::atomic<float> valB { 0.5f };
    std::atomic<float> valC { 0.0f };
    std::atomic<int> op { 0 };
    std::atomic<bool> clampOutput { true };
    std::atomic<float> resultCv { 1.0f };
};

// ============================================================================
// BuddyInvertNode ("buddy-invert")
// ============================================================================
class BuddyInvertNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyInvertNode()
    {
        inputCv.store(0.0f);
        mode.store(0);
        resultCv.store(1.0f);
    }

    void reset(double /*sampleRate*/) noexcept override { recalc(); }
    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "mode" || paramKey == "bipolar")
        {
            mode.store(v > 0.5f ? 1 : 0);
            recalc();
        }
        else if (paramKey == "in" || paramKey == "mod:in" || paramKey == "val")
        {
            inputCv.store(v);
            recalc();
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override { return resultCv.load(); }
    bool isBipolarMode() const noexcept { return mode.load() == 1; }
    void toggleMode() noexcept { mode.store(mode.load() == 0 ? 1 : 0); recalc(); }
    float getInputVal() const noexcept { return inputCv.load(); }
    float getResult() const noexcept { return resultCv.load(); }

private:
    void recalc() noexcept
    {
        const float in = inputCv.load();
        if (mode.load() == 1)
        {
            const float bip = (in * 2.0f - 1.0f) * -1.0f;
            resultCv.store(juce::jlimit(0.0f, 1.0f, (bip + 1.0f) * 0.5f));
        }
        else
        {
            resultCv.store(juce::jlimit(0.0f, 1.0f, 1.0f - in));
        }
    }

    std::atomic<float> inputCv { 0.0f };
    std::atomic<int> mode { 0 };
    std::atomic<float> resultCv { 1.0f };
};

// ============================================================================
// BuddyNumberNode ("buddy-number" -> "Buddy Macro / Value")
// ============================================================================
class BuddyNumberNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyNumberNode() = default;
    void reset(double /*sampleRate*/) noexcept override {}
    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "val" || paramKey == "value" || paramKey == "out")
            val.store(juce::jlimit(0.0f, 1.0f, normalizedValue));
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override { return val.load(); }
    float getValue() const noexcept { return val.load(); }

private:
    std::atomic<float> val { 0.5f };
};

} // namespace mimo::dsp
