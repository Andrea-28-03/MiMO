#pragma once

#include <juce_graphics/juce_graphics.h>
#include <array>
#include <cmath>
#include <cstdint>

namespace mimo
{

struct LightStats
{
    float meanY = 120.0f;
    float stdY  = 45.0f;
    float meanR = 120.0f;
    float meanG = 120.0f;
    float meanB = 120.0f;
    bool initialized = false;
};

struct LightLutResult
{
    std::array<uint8_t, 256> lutR {};
    std::array<uint8_t, 256> lutG {};
    std::array<uint8_t, 256> lutB {};
    bool active = false;
    float effGamma = 1.0f;
    float effContrast = 0.0f;
    float effWb = 0.0f;
    juce::String status { "Auto: Luce OK" };
};

inline LightStats measureLightStats(const juce::Image& img)
{
    LightStats st;
    if (!img.isValid())
        return st;

    const int w = img.getWidth();
    const int h = img.getHeight();
    if (w <= 0 || h <= 0)
        return st;

    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readOnly);
    double sumY = 0.0, sumY2 = 0.0;
    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
    int cnt = 0;

    const int stepX = std::max(1, w / 64);
    const int stepY = std::max(1, h / 36);
    for (int y = 0; y < h; y += stepY)
    {
        for (int x = 0; x < w; x += stepX)
        {
            const juce::Colour c = bd.getPixelColour(x, y);
            const float r = static_cast<float>(c.getRed());
            const float g = static_cast<float>(c.getGreen());
            const float b = static_cast<float>(c.getBlue());
            const float luma = 0.299f * r + 0.587f * g + 0.114f * b;
            sumR += r;
            sumG += g;
            sumB += b;
            sumY += luma;
            sumY2 += luma * luma;
            cnt++;
        }
    }

    if (cnt > 0)
    {
        const double inv = 1.0 / static_cast<double>(cnt);
        st.meanR = static_cast<float>(sumR * inv);
        st.meanG = static_cast<float>(sumG * inv);
        st.meanB = static_cast<float>(sumB * inv);
        st.meanY = static_cast<float>(sumY * inv);
        const double var = std::max(0.0, sumY2 * inv - static_cast<double>(st.meanY) * st.meanY);
        st.stdY = static_cast<float>(std::sqrt(var));
        st.initialized = true;
    }
    return st;
}

inline void updateLightStatsEma(LightStats& ema, const LightStats& sample, float alpha = 0.12f) noexcept
{
    if (!sample.initialized)
        return;
    if (!ema.initialized)
    {
        ema = sample;
        return;
    }
    const float k = 1.0f - alpha;
    ema.meanY = ema.meanY * k + sample.meanY * alpha;
    ema.stdY  = ema.stdY  * k + sample.stdY  * alpha;
    ema.meanR = ema.meanR * k + sample.meanR * alpha;
    ema.meanG = ema.meanG * k + sample.meanG * alpha;
    ema.meanB = ema.meanB * k + sample.meanB * alpha;
}

inline LightLutResult buildLightLut(const LightStats& st,
                                    bool autoMode,
                                    float gamma,
                                    float contrastShadow,
                                    float wbNeutralize)
{
    LightLutResult res;
    for (int i = 0; i < 256; ++i)
    {
        res.lutR[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
        res.lutG[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
        res.lutB[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
    }

    float effGamma = juce::jlimit(0.40f, 2.40f, gamma);
    float effContrast = juce::jlimit(0.0f, 1.0f, contrastShadow);
    float effWb = juce::jlimit(0.0f, 1.0f, wbNeutralize);

    if (autoMode)
    {
        effGamma = 1.0f;
        effContrast = 0.0f;
        effWb = 0.0f;
        if (st.meanY >= 92.0f && st.meanY <= 195.0f && st.stdY >= 32.0f)
        {
            res.active = false;
            res.status = "Auto: Luce OK";
            return res;
        }
        res.status = "Auto: Luce OK";
        if (st.meanY < 92.0f)
        {
            effGamma = juce::jlimit(1.0f, 2.25f, 1.0f + (92.0f - st.meanY) / 38.0f);
            effContrast = juce::jlimit(0.15f, 0.75f, (92.0f - st.meanY) / 95.0f);
            res.status = "Auto: Buio (Boost)";
        }
        else if (st.meanY > 195.0f)
        {
            effGamma = juce::jlimit(0.55f, 1.0f, 1.0f - (st.meanY - 195.0f) / 120.0f);
            res.status = "Auto: Sovraesp.";
        }
        if (st.stdY < 32.0f)
        {
            effContrast = std::max(effContrast, juce::jlimit(0.20f, 0.55f, (32.0f - st.stdY) / 36.0f));
            if (res.status == "Auto: Luce OK")
                res.status = "Auto: Controluce";
        }
    }
    else
    {
        if (std::abs(effGamma - 1.0f) < 0.025f && effContrast < 0.02f && effWb < 0.02f)
        {
            res.active = false;
            res.status = "Manuale (Neutro)";
            return res;
        }
        res.status = "Manuale (Attivo)";
    }

    res.effGamma = effGamma;
    res.effContrast = effContrast;
    res.effWb = effWb;
    res.active = true;

    // 1. Gain Bilanciamento Bianco (Gray-World) interpolato da effWb
    float gainR = 1.0f, gainG = 1.0f, gainB = 1.0f;
    if (effWb >= 0.02f)
    {
        const float mR = std::max(1.0f, st.meanR);
        const float mG = std::max(1.0f, st.meanG);
        const float mB = std::max(1.0f, st.meanB);
        const float avg = (mR + mG + mB) / 3.0f;
        const float gR = juce::jlimit(0.55f, 1.85f, avg / mR);
        const float gG = juce::jlimit(0.55f, 1.85f, avg / mG);
        const float gB = juce::jlimit(0.55f, 1.85f, avg / mB);
        gainR = 1.0f + (gR - 1.0f) * effWb;
        gainG = 1.0f + (gG - 1.0f) * effWb;
        gainB = 1.0f + (gB - 1.0f) * effWb;
    }

    const float invG = 1.0f / std::max(0.1f, effGamma);
    const float expGain = (effGamma > 1.0f) ? std::pow(2.4f, effGamma - 1.0f) : 1.0f;

    auto mapChannel = [&](float inNorm, float gain) -> uint8_t
    {
        // 1. White balance gain
        float v = juce::jlimit(0.0f, 1.0f, inNorm * gain);
        // 2. Esposizione lineare + rolloff morbido alte luci (zero crush dei neri!)
        if (effGamma > 1.025f)
        {
            const float lin = v * expGain;
            v = lin / (1.0f + 0.35f * std::max(0.0f, lin - 0.55f));
            v = std::pow(juce::jlimit(0.0f, 1.0f, v), invG);
        }
        else if (effGamma < 0.975f)
        {
            v = std::pow(v, invG);
        }
        // 3. Apertura Ombre pura (solleva solo i toni scuri/medi, non scurisce mai!)
        if (effContrast >= 0.02f)
        {
            const float invV = 1.0f - v;
            v = juce::jlimit(0.0f, 1.0f, v + effContrast * 0.65f * invV * invV * std::sqrt(std::max(0.0f, v)));
        }
        return static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(v * 255.0f)));
    };

    for (int i = 0; i < 256; ++i)
    {
        const float norm = static_cast<float>(i) * (1.0f / 255.0f);
        res.lutR[static_cast<size_t>(i)] = mapChannel(norm, gainR);
        res.lutG[static_cast<size_t>(i)] = mapChannel(norm, gainG);
        res.lutB[static_cast<size_t>(i)] = mapChannel(norm, gainB);
    }

    return res;
}

inline void applyLightLutInPlace(juce::Image& img, const LightLutResult& lut)
{
    if (!lut.active || !img.isValid())
        return;

    const int w = img.getWidth();
    const int h = img.getHeight();
    if (w <= 0 || h <= 0)
        return;

    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    const auto fmt = img.getFormat();
    if (fmt == juce::Image::ARGB)
    {
        for (int y = 0; y < h; ++y)
        {
            auto* row = reinterpret_cast<juce::PixelARGB*>(bd.getLinePointer(y));
            for (int x = 0; x < w; ++x)
            {
                auto& px = row[x];
                px.setARGB(px.getAlpha(),
                           lut.lutR[px.getRed()],
                           lut.lutG[px.getGreen()],
                           lut.lutB[px.getBlue()]);
            }
        }
        return;
    }
    if (fmt == juce::Image::RGB)
    {
        const int ps = bd.pixelStride;
        for (int y = 0; y < h; ++y)
        {
            uint8_t* row = bd.getLinePointer(y);
            for (int x = 0; x < w; ++x)
            {
                auto* px = reinterpret_cast<juce::PixelRGB*>(row + x * ps);
                px->setARGB(255,
                            lut.lutR[px->getRed()],
                            lut.lutG[px->getGreen()],
                            lut.lutB[px->getBlue()]);
            }
        }
        return;
    }
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const juce::Colour c = bd.getPixelColour(x, y);
            bd.setPixelColour(x, y, juce::Colour(
                lut.lutR[c.getRed()],
                lut.lutG[c.getGreen()],
                lut.lutB[c.getBlue()]));
        }
    }
}

} // namespace mimo
