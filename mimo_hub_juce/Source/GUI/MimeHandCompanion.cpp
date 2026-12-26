#include "MimeHandCompanion.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <cmath>
#include <vector>

namespace mimo
{

namespace
{

const char* kPoseFilenames[7] = {
    "hand_point.png",
    "hand_open.png",
    "hand_grab.png",
    "hand_tap.png",
    "hand_ok.png",
    "hand_shrug.png",
    "hand_wave.png"
};

juce::File getStyleFile()
{
    const auto localAppData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    // Su Windows userApplicationDataDirectory e' Roaming; allineato a %LOCALAPPDATA%\MiMOHub quando presente
    const auto envLocal = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    const juce::File base = envLocal.isNotEmpty()
        ? juce::File(envLocal).getChildFile("MiMOHub")
        : localAppData.getChildFile("MiMOHub");
    base.createDirectory();
    return base.getChildFile("mime_hand_style.json");
}

juce::File findMimeHandAsset(const char* fileName)
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    juce::Array<juce::File> candidates;
    if (localAppData.isNotEmpty())
        candidates.add(juce::File(localAppData).getChildFile("MiMOHub/Resources/MimeHand").getChildFile(fileName));
    candidates.add(exeDir.getChildFile("Resources/MimeHand").getChildFile(fileName));
    candidates.add(exeDir.getParentDirectory().getChildFile("Resources/MimeHand").getChildFile(fileName));
    candidates.add(cwd.getChildFile("Resources/MimeHand").getChildFile(fileName));
    candidates.add(cwd.getChildFile("mimo_hub_juce/Resources/MimeHand").getChildFile(fileName));
    candidates.add(juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/MimeHand/" + juce::String(fileName)));
    for (const auto& f : candidates)
        if (f.existsAsFile())
            return f;
    return {};
}

juce::Path makeFingerCapsule(juce::Point<float> base, juce::Point<float> tip, float r)
{
    juce::Path p;
    juce::Point<float> d = tip - base;
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 0.25f)
        return p;
    const juce::Point<float> dir = d / len;
    const juce::Point<float> n(-dir.y * r, dir.x * r);
    p.startNewSubPath(base + n);
    p.lineTo(tip + n * 0.88f);
    p.quadraticTo(tip + dir * (r * 1.12f), tip - n * 0.88f);
    p.lineTo(base - n);
    p.closeSubPath();
    return p;
}

// 3-pass painter: elimina al 100% i glitch di winding nelle giunzioni tra palmo e dita!
void drawGlovePartsClean(juce::Graphics& g,
                         const std::vector<juce::Path>& parts,
                         juce::Point<float> palmCenter,
                         float s,
                         const MimeHandStyleParams& st,
                         float alpha)
{
    const float hw = st.palmWidth * 0.5f * s;
    const float hh = st.palmHeight * 0.5f * s;

    // Pass 1: Ombra morbida sotto l'intero guanto
    g.setColour(juce::Colours::black.withAlpha(0.24f * alpha));
    const auto shadowTx = juce::AffineTransform::translation(2.2f * s, 4.0f * s);
    for (const auto& p : parts)
        g.fillPath(p, shadowTx);

    // Pass 2: Contorno inchiostro esterno unito (sotto i riempimenti interni)
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.92f * alpha));
    const juce::PathStrokeType outerStroke(st.strokeWidth * 2.15f * s,
                                           juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded);
    for (const auto& p : parts)
        g.strokePath(p, outerStroke);

    // Pass 3: Riempimento avorio caldo 3D per ogni parte separata (copre tutte le linee interne)
    juce::ColourGradient grad(juce::Colour(0xFFFFFDF8).withAlpha(alpha),
                              palmCenter.x - hw * 0.8f, palmCenter.y - hh * 1.2f,
                              juce::Colour(0xFFE7E2D4).withAlpha(alpha),
                              palmCenter.x + hw * 0.9f, palmCenter.y + hh * 1.1f, false);
    g.setGradientFill(grad);
    for (const auto& p : parts)
        g.fillPath(p);

    // Cuciture classiche sul dorso + polsino del mimo
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.55f * alpha));
    const float stitchSpread = hw * 0.34f;
    for (int i = -1; i <= 1; ++i)
    {
        const float dx = static_cast<float>(i) * stitchSpread;
        g.drawLine(palmCenter.x + dx * 0.72f, palmCenter.y + hh * 0.55f,
                   palmCenter.x + dx, palmCenter.y - hh * 0.10f, 1.15f * s);
    }

    const float cw = st.cuffWidth * s;
    const float ch = st.cuffHeight * s;
    const juce::Rectangle<float> cuff(palmCenter.x - cw * 0.5f, palmCenter.y + hh - ch * 0.15f, cw, ch);
    g.setColour(MiMOLookAndFeel::fountainInk.withAlpha(0.90f * alpha));
    g.fillRoundedRectangle(cuff, (ch * 0.42f));
    g.setColour(juce::Colour(0xFFFDFBF5).withAlpha(0.70f * alpha));
    g.drawLine(cuff.getX() + 3.5f * s, cuff.getCentreY(), cuff.getRight() - 3.5f * s, cuff.getCentreY(), 1.05f * s);
}

} // namespace

MimeHandStyleParams& MimeHandCompanion::getStyleParams()
{
    static MimeHandStyleParams params;
    static bool loaded = false;
    if (!loaded)
    {
        loaded = true;
        params = MimeHandStyleParams::makeSlimDefault();
        const auto f = getStyleFile();
        if (f.existsAsFile())
        {
            const auto parsed = juce::JSON::parse(f);
            if (auto* obj = parsed.getDynamicObject())
            {
                auto readVal = [&](const char* k, float def) -> float {
                    return obj->hasProperty(k) ? static_cast<float>(obj->getProperty(k)) : def;
                };
                params.palmWidth         = juce::jlimit(14.0f, 34.0f, readVal("palmWidth", params.palmWidth));
                params.palmHeight        = juce::jlimit(14.0f, 32.0f, readVal("palmHeight", params.palmHeight));
                params.palmCorner        = juce::jlimit(4.0f, 14.0f,  readVal("palmCorner", params.palmCorner));
                params.fingerThickness   = juce::jlimit(2.0f, 5.5f,   readVal("fingerThickness", params.fingerThickness));
                params.fingerLengthScale = juce::jlimit(0.65f, 1.45f, readVal("fingerLengthScale", params.fingerLengthScale));
                params.thumbScale        = juce::jlimit(0.65f, 1.45f, readVal("thumbScale", params.thumbScale));
                params.cuffWidth         = juce::jlimit(12.0f, 32.0f, readVal("cuffWidth", params.cuffWidth));
                params.cuffHeight        = juce::jlimit(4.0f, 11.0f,  readVal("cuffHeight", params.cuffHeight));
                params.strokeWidth       = juce::jlimit(0.9f, 3.2f,   readVal("strokeWidth", params.strokeWidth));
                params.overallScale      = juce::jlimit(0.65f, 1.60f, readVal("overallScale", params.overallScale));
            }
        }
    }
    return params;
}

bool MimeHandCompanion::saveStyleParams(const MimeHandStyleParams& p)
{
    getStyleParams() = p;
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("palmWidth", p.palmWidth);
    obj->setProperty("palmHeight", p.palmHeight);
    obj->setProperty("palmCorner", p.palmCorner);
    obj->setProperty("fingerThickness", p.fingerThickness);
    obj->setProperty("fingerLengthScale", p.fingerLengthScale);
    obj->setProperty("thumbScale", p.thumbScale);
    obj->setProperty("cuffWidth", p.cuffWidth);
    obj->setProperty("cuffHeight", p.cuffHeight);
    obj->setProperty("strokeWidth", p.strokeWidth);
    obj->setProperty("overallScale", p.overallScale);
    const juce::var v(obj.release());
    return getStyleFile().replaceWithText(juce::JSON::toString(v, false));
}

void MimeHandCompanion::resetStyleToSlim()
{
    saveStyleParams(MimeHandStyleParams::makeSlimDefault());
}

void MimeHandCompanion::resetStyleToClassic()
{
    saveStyleParams(MimeHandStyleParams::makeClassicOriginal());
}

void MimeHandCompanion::paintMimeGlove(juce::Graphics& g,
                                       MimeHandState& state,
                                       MimePose pose,
                                       juce::Point<float> tipPos,
                                       float scale,
                                       float rotationRad,
                                       float alpha)
{
    const int idx = juce::jlimit(0, 6, static_cast<int>(pose));
    if (!state.customLoaded[static_cast<size_t>(idx)])
    {
        state.customLoaded[static_cast<size_t>(idx)] = true;
        const auto asset = findMimeHandAsset(kPoseFilenames[idx]);
        if (asset.existsAsFile())
            state.customPngs[static_cast<size_t>(idx)] = juce::ImageFileFormat::loadFrom(asset);
    }

    const auto& st = getStyleParams();
    const float s = scale * st.overallScale;

    juce::Graphics::ScopedSaveState gs(g);
    g.addTransform(juce::AffineTransform::rotation(rotationRad, tipPos.x, tipPos.y));

    if (state.customPngs[static_cast<size_t>(idx)].isValid())
    {
        const auto& img = state.customPngs[static_cast<size_t>(idx)];
        const float sz = 52.0f * s;
        const juce::Rectangle<float> r(tipPos.x - sz * 0.5f, tipPos.y - sz * 0.18f, sz, sz);
        g.setOpacity(alpha);
        g.drawImageWithin(img, static_cast<int>(r.getX()), static_cast<int>(r.getY()),
                          static_cast<int>(r.getWidth()), static_cast<int>(r.getHeight()),
                          juce::RectanglePlacement::centred, false);
        g.setOpacity(1.0f);
        return;
    }

    const float hw = st.palmWidth * 0.5f * s;
    const float hh = st.palmHeight * 0.5f * s;
    const float fr = st.fingerThickness * s;
    const float fl = st.fingerLengthScale;
    const float ts = st.thumbScale;

    const juce::Point<float> palm = tipPos + juce::Point<float>(0.0f, 18.0f * s);
    std::vector<juce::Path> parts;
    parts.reserve(7);

    juce::Path palmPath;
    palmPath.addRoundedRectangle(palm.x - hw, palm.y - hh, hw * 2.0f, hh * 2.0f,
                                 juce::jmin(st.palmCorner * s, std::min(hw, hh) * 0.92f));
    parts.push_back(palmPath);

    switch (pose)
    {
        case MimePose::Pointing:
        case MimePose::Tapping:
        {
            const float push = (pose == MimePose::Tapping) ? 3.2f * s : 0.0f;
            const juce::Point<float> indexBase(palm.x - hw * 0.42f, palm.y - hh * 0.55f);
            const juce::Point<float> indexTip = indexBase + (tipPos + juce::Point<float>(0.0f, push) - indexBase) * (0.85f + 0.15f * fl);
            parts.push_back(makeFingerCapsule(indexBase, indexTip, fr * 1.06f));

            // Pollice snello piegato + 3 dita raccolte (nessun buco!)
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.78f, hh * 0.10f),
                                              palm + juce::Point<float>(-hw * 1.18f * ts, -hh * 0.45f * ts), fr * 0.95f * ts));
            for (int f = 0; f < 3; ++f)
            {
                const float fx = (-0.02f + static_cast<float>(f) * 0.34f) * hw * 2.0f;
                juce::Path knuckle;
                knuckle.addRoundedRectangle(palm.x + fx - fr * 0.75f, palm.y - hh - fr * 0.55f, fr * 1.7f, fr * 2.0f, fr * 0.7f);
                parts.push_back(knuckle);
            }
            break;
        }
        case MimePose::OpenHand:
        case MimePose::Waving:
        case MimePose::Shrug:
        {
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.75f, hh * 0.14f),
                                              palm + juce::Point<float>((-hw - 6.5f * s) * ts, (-hh * 0.78f) * ts), fr * 0.95f * ts));
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.58f, -hh * 0.62f),
                                              palm + juce::Point<float>(-hw * 0.84f, -hh - 12.5f * s * fl), fr * 0.95f));
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.15f, -hh * 0.72f),
                                              palm + juce::Point<float>(-hw * 0.18f, -hh - 14.8f * s * fl), fr));
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(hw * 0.30f, -hh * 0.66f),
                                              palm + juce::Point<float>(hw * 0.48f, -hh - 12.8f * s * fl), fr * 0.94f));
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(hw * 0.70f, -hh * 0.48f),
                                              palm + juce::Point<float>(hw * 1.06f, -hh - 8.5f * s * fl), fr * 0.88f));
            break;
        }
        case MimePose::Grabbing:
        {
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.78f, hh * 0.08f),
                                              palm + juce::Point<float>(-hw * 0.32f * ts, -hh * 0.62f * ts), fr * 0.96f * ts));
            for (int f = 0; f < 4; ++f)
            {
                const float fx = (-0.62f + static_cast<float>(f) * 0.41f) * hw;
                parts.push_back(makeFingerCapsule(palm + juce::Point<float>(fx, -hh * 0.55f),
                                                  palm + juce::Point<float>(fx, -hh - 3.6f * s * fl), fr * 0.94f));
            }
            break;
        }
        case MimePose::ThumbsUp:
        {
            parts.push_back(makeFingerCapsule(palm + juce::Point<float>(-hw * 0.42f, -hh * 0.45f),
                                              tipPos + juce::Point<float>(0.0f, -2.0f * s * ts), fr * 1.08f * ts));
            for (int f = 0; f < 4; ++f)
            {
                const float fy = (-0.42f + static_cast<float>(f) * 0.36f) * hh;
                juce::Path curl;
                curl.addRoundedRectangle(palm.x + hw * 0.18f, palm.y + fy, hw * 0.95f, fr * 1.45f, fr * 0.7f);
                parts.push_back(curl);
            }
            break;
        }
    }

    drawGlovePartsClean(g, parts, palm, s, st, alpha);
}

void MimeHandCompanion::paintChoreography(juce::Graphics& g,
                                          MainComponent& /*comp*/,
                                          MimeHandState& state,
                                          juce::Point<float> fromScreen,
                                          juce::Point<float> toScreen,
                                          bool isDragChoreo,
                                          bool isPlayTap,
                                          bool isShrugOrWave,
                                          juce::Colour accent,
                                          float cuePhase,
                                          float haloPhase)
{
    if (isShrugOrWave)
    {
        const float bob = std::sin(haloPhase * 1.4f) * 5.0f;
        const float rock = std::sin(haloPhase * 1.8f) * 0.16f;
        paintMimeGlove(g, state, MimePose::Shrug, toScreen + juce::Point<float>(0.0f, bob), 1.05f, rock, 0.96f);
        return;
    }

    if (isDragChoreo && fromScreen.getDistanceFrom(toScreen) > 30.0f)
    {
        const juce::Point<float> ctrl = (fromScreen + toScreen) * 0.5f + juce::Point<float>(0.0f, -54.0f);
        juce::Path arc, dashed;
        arc.startNewSubPath(fromScreen);
        arc.quadraticTo(ctrl, toScreen);
        const float dashes[2] = { 6.0f, 6.0f };
        juce::PathStrokeType(2.0f).createDashedStroke(dashed, arc, dashes, 2);
        g.setColour(accent.withAlpha(0.50f));
        g.fillPath(dashed);

        MimePose pose = MimePose::OpenHand;
        float tMove = 0.0f, handScale = 1.02f, rot = -0.14f, alpha = 1.0f;
        bool carryingGhost = false;

        if (cuePhase < 0.16f)
        {
            pose = MimePose::OpenHand;
            handScale = 1.08f - 0.08f * (cuePhase / 0.16f);
        }
        else if (cuePhase < 0.82f)
        {
            pose = MimePose::Grabbing;
            const float raw = (cuePhase - 0.16f) / 0.66f;
            tMove = raw * raw * (3.0f - 2.0f * raw);
            carryingGhost = true;
            rot = -0.18f + 0.12f * tMove;
        }
        else
        {
            pose = MimePose::OpenHand;
            tMove = 1.0f;
            const float rel = (cuePhase - 0.82f) / 0.18f;
            handScale = 1.0f + 0.08f * rel;
            alpha = 1.0f - rel * 0.65f;
            const float ringR = 12.0f + rel * 24.0f;
            g.setColour(accent.withAlpha((1.0f - rel) * 0.55f));
            g.drawEllipse(toScreen.x - ringR, toScreen.y - ringR, ringR * 2.0f, ringR * 2.0f, 2.2f);
        }

        const float u = 1.0f - tMove;
        const juce::Point<float> curPos(
            u * u * fromScreen.x + 2.0f * u * tMove * ctrl.x + tMove * tMove * toScreen.x,
            u * u * fromScreen.y + 2.0f * u * tMove * ctrl.y + tMove * tMove * toScreen.y);

        if (carryingGhost)
        {
            const juce::Rectangle<float> ghostCard(curPos.x - 30.0f, curPos.y + 10.0f, 60.0f, 34.0f);
            g.setColour(accent.withAlpha(0.28f));
            g.fillRoundedRectangle(ghostCard, 6.0f);
            g.setColour(accent.withAlpha(0.85f));
            g.drawRoundedRectangle(ghostCard, 6.0f, 1.5f);
        }

        paintMimeGlove(g, state, pose, curPos, handScale, rot, alpha);
        return;
    }

    if (isPlayTap)
    {
        const float tap = std::abs(std::sin(haloPhase * 2.2f));
        const MimePose pose = (tap > 0.62f) ? MimePose::Tapping : MimePose::Pointing;
        const juce::Point<float> p = toScreen + juce::Point<float>(0.0f, -8.0f + tap * 8.0f);
        if (tap > 0.72f)
        {
            const float r = 8.0f + (tap - 0.72f) * 45.0f;
            g.setColour(accent.withAlpha(0.45f));
            g.drawEllipse(toScreen.x - r, toScreen.y - r, r * 2.0f, r * 2.0f, 1.8f);
        }
        paintMimeGlove(g, state, pose, p, 1.0f, -0.10f, 0.96f);
        return;
    }

    const float bob = std::sin(haloPhase * 1.8f) * 6.0f;
    paintMimeGlove(g, state, MimePose::Pointing, toScreen + juce::Point<float>(0.0f, bob - 6.0f), 1.0f, -0.12f, 0.95f);
}

} // namespace mimo
