#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include "../../NodeAudioProcessor.h"
#include <atomic>
#include <cmath>

namespace mimo::dsp
{

// ============================================================================
// BuddyMathNode ("buddy-math")
// Modulo Matematico CV in stile Blender (Math Node) per MiMO Hub.
// Permette elaborazioni aritmetiche e logiche su segnali CV con display LCD,
// due ingressi A e B (o operando manuale B se non collegato), e selettore rapido
// delle modalita (Add, Multiply, Divide, Subtract, Invert, Clamp, Min, Max, Abs).
// Real-time safe: atomici per parametri, zero allocazioni in memoria dinamica.
// ============================================================================
class BuddyMathNode : public mimo::audio::NodeAudioProcessor
{
public:
    enum class Operation : int
    {
        Add = 0,         // A + B
        Subtract = 1,    // A - B
        Multiply = 2,    // A * B
        Divide = 3,      // A / B (con protezione da divisione per zero)
        Invert = 4,      // 1.0 - A (Inversione Unipolare)
        BipolarInvert = 5,// -A (Inversione Bipolare)
        Min = 6,         // min(A, B)
        Max = 7,         // max(A, B)
        Clamp = 8,       // clamp(A, 0.0, 1.0)
        Absolute = 9     // abs(A)
    };

    BuddyMathNode()
    {
        valA.store(0.0f);
        valB.store(1.0f);
        op.store(static_cast<int>(Operation::Add));
        resultCv.store(0.0f);
    }

    void reset(double /*sampleRate*/) noexcept override
    {
        recalculate();
    }

    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override
    {
        // Modulo CV puramente matematico: calcolo lock-free su richiesta o su setParameter
    }

    void setOperation(Operation newOp) noexcept
    {
        op.store(static_cast<int>(newOp));
        recalculate();
    }

    Operation getOperation() const noexcept
    {
        return static_cast<Operation>(op.load());
    }

    static const char* getOperationName(Operation o) noexcept
    {
        switch (o)
        {
            case Operation::Add:           return "Add (+)";
            case Operation::Subtract:      return "Sub (-)";
            case Operation::Multiply:      return "Mul (*)";
            case Operation::Divide:        return "Div (/)";
            case Operation::Invert:        return "Invert (1-x)";
            case Operation::BipolarInvert: return "Negate (-x)";
            case Operation::Min:           return "Min (A,B)";
            case Operation::Max:           return "Max (A,B)";
            case Operation::Clamp:         return "Clamp (0..1)";
            case Operation::Absolute:      return "Abs |x|";
            default:                       return "Math";
        }
    }

    static const char* getOperationSymbol(Operation o) noexcept
    {
        switch (o)
        {
            case Operation::Add:           return "+";
            case Operation::Subtract:      return "-";
            case Operation::Multiply:      return "x";
            case Operation::Divide:        return "/";
            case Operation::Invert:        return "INV";
            case Operation::BipolarInvert: return "-X";
            case Operation::Min:           return "MIN";
            case Operation::Max:           return "MAX";
            case Operation::Clamp:         return "CLM";
            case Operation::Absolute:      return "ABS";
            default:                       return "=";
        }
    }

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        const float v = juce::jlimit(0.0f, 1.0f, normalizedValue);
        if (paramKey == "op" || paramKey == "mode" || paramKey == "operation")
        {
            const int oIdx = juce::jlimit(0, 9, juce::roundToInt(normalizedValue));
            op.store(oIdx);
            recalculate();
        }
        else if (paramKey == "a" || paramKey == "val_a" || paramKey == "mod:a" || paramKey == "mod:in" || paramKey == "in")
        {
            valA.store(v);
            recalculate();
        }
        else if (paramKey == "b" || paramKey == "val_b" || paramKey == "mod:b")
        {
            valB.store(v);
            recalculate();
        }
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return resultCv.load();
    }

    float getValA() const noexcept { return valA.load(); }
    float getValB() const noexcept { return valB.load(); }
    float getResult() const noexcept { return resultCv.load(); }

private:
    void recalculate() noexcept
    {
        const float a = valA.load();
        const float b = valB.load();
        const auto curOp = static_cast<Operation>(op.load());
        float res = 0.0f;

        switch (curOp)
        {
            case Operation::Add:
                res = a + b;
                break;
            case Operation::Subtract:
                res = a - b;
                break;
            case Operation::Multiply:
                res = a * b;
                break;
            case Operation::Divide:
                res = (std::abs(b) > 0.0001f) ? (a / b) : 0.0f;
                break;
            case Operation::Invert:
                res = 1.0f - a;
                break;
            case Operation::BipolarInvert:
                res = -a;
                break;
            case Operation::Min:
                res = std::min(a, b);
                break;
            case Operation::Max:
                res = std::max(a, b);
                break;
            case Operation::Clamp:
                res = juce::jlimit(0.0f, 1.0f, a);
                break;
            case Operation::Absolute:
                res = std::abs(a);
                break;
            default:
                res = a;
                break;
        }

        // Morsetto entro limiti musicali/CV standard
        resultCv.store(juce::jlimit(0.0f, 1.0f, res));
    }

    std::atomic<float> valA { 0.0f };
    std::atomic<float> valB { 1.0f };
    std::atomic<int> op { 0 };
    std::atomic<float> resultCv { 0.0f };
};

// ============================================================================
// BuddyInvertNode ("buddy-invert")
// Modulo Invertitore Rapido dedicato a 1-Click per segnali di controllo e CV.
// Modalita: 0 = Unipolare (1.0 - x, utile per crossfade/apertura inversa),
//           1 = Bipolare (polarita specchiata attorno al centro).
// ============================================================================
class BuddyInvertNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyInvertNode()
    {
        inputCv.store(0.0f);
        mode.store(0); // 0 = Unipolar (1-x), 1 = Bipolar
        resultCv.store(1.0f);
    }

    void reset(double /*sampleRate*/) noexcept override
    {
        recalc();
    }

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

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return resultCv.load();
    }

    bool isBipolarMode() const noexcept { return mode.load() == 1; }
    void toggleMode() noexcept
    {
        mode.store(mode.load() == 0 ? 1 : 0);
        recalc();
    }

    float getInputVal() const noexcept { return inputCv.load(); }
    float getResult() const noexcept { return resultCv.load(); }

private:
    void recalc() noexcept
    {
        const float in = inputCv.load();
        if (mode.load() == 1) // Bipolare
        {
            // [0..1] -> [-1..+1] -> negate -> [0..1]
            const float bip = (in * 2.0f - 1.0f) * -1.0f;
            resultCv.store(juce::jlimit(0.0f, 1.0f, (bip + 1.0f) * 0.5f));
        }
        else // Unipolare
        {
            resultCv.store(juce::jlimit(0.0f, 1.0f, 1.0f - in));
        }
    }

    std::atomic<float> inputCv { 0.0f };
    std::atomic<int> mode { 0 };
    std::atomic<float> resultCv { 1.0f };
};

// ============================================================================
// BuddyNumberNode ("buddy-number")
// Generatore numerico CV di precisione lock-free (valore costante 0.0..1.0).
// ============================================================================
class BuddyNumberNode : public mimo::audio::NodeAudioProcessor
{
public:
    BuddyNumberNode() = default;

    void reset(double /*sampleRate*/) noexcept override {}
    void processBlock(float* /*left*/, float* /*right*/, int /*numSamples*/) noexcept override {}

    void setParameter(const juce::String& paramKey, float normalizedValue) override
    {
        if (paramKey == "val" || paramKey == "value" || paramKey == "number" || paramKey == "in" || paramKey == "mod:in")
            value.store(juce::jlimit(0.0f, 1.0f, normalizedValue));
    }

    float getModulationValue(const juce::String& /*pinId*/) const noexcept override
    {
        return value.load();
    }

    float getValue() const noexcept { return value.load(); }
    void setValue(float v) noexcept { value.store(juce::jlimit(0.0f, 1.0f, v)); }

private:
    std::atomic<float> value { 0.5f };
};

} // namespace mimo::dsp
