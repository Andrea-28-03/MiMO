#include "ManifestoPosterView.h"
#include "ManifestoCrayonRenderer.h"
#include "MiMOMascotChat.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include "OnboardingController.h"
#include "BadgeShowcaseOverlay.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{

struct PosterCopy
{
    const char* fileName;
    const char* bannerTitle;
    const char* subTitle;
    const char* chatBody;
    const char* singleCta;
};

static const PosterCopy kPosters[4] = {
    {
        "poster_1_nome_mimo.png",
        "M \xc2\xb7 I \xc2\xb7 M \xc2\xb7 O",
        "Mio e Modulo",
        "Come il mimo parla col movimento senza parole, MiMO \xc3\xa8 il tuo strumento modulare.|Lo componi pezzo dopo pezzo, collegando cavi e nodi a modo tuo!",
        "Inizia a creare \xe2\x86\x92"
    },
    {
        "poster_2_stella_polare.png",
        "PRIMO SUONO SBLOCCATO!",
        "La Stella Polare di MiMO",
        "Hai collegato Modulo, Strumento ed Effetto dentro MiMO Core!|Passa il mouse sulle 5 stelline sopra al poster per scoprire i valori di MiMO.",
        "Esplora Ritmo & Band \xe2\x86\x92"
    },
    {
        "poster_3_astratto_concreto.png",
        "RITMO VIVO SBLOCCATO!",
        "Astratto \xe2\x86\x92 Concreto",
        "Hai dato polso al tuo groove dal vivo!|Via i menu freddi: riportiamo gesti fisici, materia e cavi veri nella musica.",
        "Esplora Corpo & Voce \xe2\x86\x92"
    },
    {
        "poster_4_interazione.png",
        "ESPRESSIONE SBLOCCATA!",
        "La tua Interazione",
        "Hai modulato il suono con il movimento naturale!|Non esiste un solo modo giusto per suonare: parti dal tuo gesto e sperimenta.",
        "Esplora Timeline & Live \xe2\x86\x92"
    }
};

struct PoleInfo { const char* label; const char* desc; uint32_t col; };
static const PoleInfo kPoles[5] = {
    { "Tangibile",   "Riportare il suono nelle mani, nei gesti fisici e nella materia.", 0xFFD99B26u },
    { "Dialogo",     "Conversazione viva tra il tuo corpo e lo strumento.", 0xFF0284C7u },
    { "Personale",   "Costruito su misura per il tuo modo unico di sentire.", 0xFFE05A47u },
    { "Interattivo", "Ogni gesto genera una risposta chiara e immediata.", 0xFF7C3AEDu },
    { "Democratico", "Aperto, modulare e condiviso per chiunque voglia creare.", 0xFF15803Du }
};

float easeOutCubicLocal(float t) noexcept
{
    const float u = 1.0f - juce::jlimit(0.0f, 1.0f, t);
    return 1.0f - u * u * u;
}

juce::File findManifestoAsset(const juce::String& fileName)
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File candidates[] = {
        exeDir.getChildFile("Resources").getChildFile("Manifesto").getChildFile(fileName),
        exeDir.getParentDirectory().getChildFile("Resources").getChildFile("Manifesto").getChildFile(fileName),
        cwd.getChildFile("Resources").getChildFile("Manifesto").getChildFile(fileName),
        cwd.getChildFile("mimo_hub_juce").getChildFile("Resources").getChildFile("Manifesto").getChildFile(fileName),
        juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/Manifesto/" + fileName)
    };
    for (const auto& f : candidates)
        if (f.existsAsFile())
            return f;
    return {};
}

std::vector<juce::Colour> sampleDominantPalette(const juce::Image& img, int posterIdx)
{
    std::vector<juce::Colour> fallback;
    switch (posterIdx)
    {
        case 0: fallback = { juce::Colour(0xFFE05A47), juce::Colour(0xFFF4B942), juce::Colour(0xFF0EA5E9), juce::Colour(0xFFEA7461) }; break;
        case 1: fallback = { juce::Colour(0xFF1D4ED8), juce::Colour(0xFFFACC15), juce::Colour(0xFF22C55E), juce::Colour(0xFFE05A47) }; break;
        case 2: fallback = { juce::Colour(0xFF2563EB), juce::Colour(0xFF84CC16), juce::Colour(0xFFEF4444), juce::Colour(0xFFFACC15) }; break;
        default: fallback = { juce::Colour(0xFF2563EB), juce::Colour(0xFFFACC15), juce::Colour(0xFF8B5CF6), juce::Colour(0xFFE05A47) }; break;
    }
    if (!img.isValid()) return fallback;

    std::vector<juce::Colour> candidates;
    const int stepX = juce::jmax(1, img.getWidth() / 22), stepY = juce::jmax(1, img.getHeight() / 22);
    for (int y = stepY / 2; y < img.getHeight() && candidates.size() < 6; y += stepY)
    {
        for (int x = stepX / 2; x < img.getWidth() && candidates.size() < 6; x += stepX)
        {
            const auto col = img.getPixelAt(x, y);
            const float sat = col.getSaturation(), brt = col.getBrightness();
            if (col.getAlpha() < 180 || sat < 0.28f || brt < 0.16f || brt > 0.96f) continue;
            bool tooClose = false;
            for (const auto& ex : candidates)
            {
                const float dh = std::abs(ex.getHue() - col.getHue());
                if (std::min(dh, 1.0f - dh) < 0.08f && std::abs(ex.getBrightness() - brt) < 0.22f) { tooClose = true; break; }
            }
            if (!tooClose) candidates.push_back(col);
        }
    }
    return candidates.size() >= 2 ? candidates : fallback;
}

void ensurePosterLoaded(ManifestoPosterState& st, int idx)
{
    if (idx < 0 || idx >= 4 || st.posterLoaded[static_cast<size_t>(idx)]) return;
    st.posterLoaded[static_cast<size_t>(idx)] = true;
    const auto f = findManifestoAsset(kPosters[idx].fileName);
    if (f.existsAsFile())
    {
        juce::Image loaded = juce::ImageFileFormat::loadFrom(f);
        if (loaded.isValid() && (loaded.getWidth() > 1000 || loaded.getHeight() > 1000))
        {
            const float sc = 1000.0f / static_cast<float>(juce::jmax(loaded.getWidth(), loaded.getHeight()));
            loaded = loaded.rescaled(juce::jmax(1, juce::roundToInt(loaded.getWidth() * sc)),
                                     juce::jmax(1, juce::roundToInt(loaded.getHeight() * sc)),
                                     juce::Graphics::mediumResamplingQuality);
        }
        if (loaded.isValid()) st.posterImages[static_cast<size_t>(idx)] = loaded;
    }
    st.posterPalettes[static_cast<size_t>(idx)] = sampleDominantPalette(st.posterImages[static_cast<size_t>(idx)], idx);
}

void ensureDisplayPosterCached(ManifestoPosterState& st, int idx, int targetW, int targetH)
{
    if (targetW < 16 || targetH < 16 || idx < 0 || idx >= 4) return;
    const auto& src = st.posterImages[static_cast<size_t>(idx)];
    if (!src.isValid()) return;
    if (st.cachedPosterDisplay.isValid() && st.cachedPosterIdx == idx &&
        std::abs(st.cachedDispW - targetW) <= 4 && std::abs(st.cachedDispH - targetH) <= 4)
        return;

    const float sc = juce::jmin(static_cast<float>(targetW) / static_cast<float>(src.getWidth()),
                                static_cast<float>(targetH) / static_cast<float>(src.getHeight()));
    st.cachedPosterDisplay = src.rescaled(juce::jmax(16, juce::roundToInt(src.getWidth() * sc)),
                                          juce::jmax(16, juce::roundToInt(src.getHeight() * sc)),
                                          juce::Graphics::highResamplingQuality);
    st.cachedPosterIdx = idx;
    st.cachedDispW = targetW;
    st.cachedDispH = targetH;
}

void generateRandomSnakeStroke(CrayonStrokeCue& s, juce::Random& rng, float fw, float fh,
                               const std::vector<juce::Colour>& pal, int styleIdx, float initDelay)
{
    s.style = static_cast<CrayonStyle>(styleIdx % 4);
    const bool horizBias = rng.nextBool();
    if (horizBias)
    {
        const bool leftToRight = rng.nextBool();
        const float yA = rng.nextFloat() * fh;
        const float yB = juce::jlimit(20.0f, fh - 20.0f, yA + (rng.nextFloat() - 0.5f) * fh * 0.65f);
        s.p0 = { leftToRight ? -30.0f : fw + 30.0f, yA };
        s.p3 = { leftToRight ? fw + 30.0f : -30.0f, yB };
        s.p1 = { fw * (0.20f + rng.nextFloat() * 0.28f), yA + (rng.nextFloat() - 0.5f) * 260.0f };
        s.p2 = { fw * (0.52f + rng.nextFloat() * 0.28f), yB + (rng.nextFloat() - 0.5f) * 260.0f };
    }
    else
    {
        const bool topToBot = rng.nextBool();
        const float xA = rng.nextFloat() * fw;
        const float xB = juce::jlimit(20.0f, fw - 20.0f, xA + (rng.nextFloat() - 0.5f) * fw * 0.65f);
        s.p0 = { xA, topToBot ? -30.0f : fh + 30.0f };
        s.p3 = { xB, topToBot ? fh + 30.0f : -30.0f };
        s.p1 = { xA + (rng.nextFloat() - 0.5f) * 260.0f, fh * (0.20f + rng.nextFloat() * 0.28f) };
        s.p2 = { xB + (rng.nextFloat() - 0.5f) * 260.0f, fh * (0.52f + rng.nextFloat() * 0.28f) };
    }

    s.width = (s.style == CrayonStyle::FineSketch)
                  ? (9.0f + rng.nextFloat() * 5.0f)
                  : (14.0f + rng.nextFloat() * 11.0f);
    s.delay = initDelay;
    s.duration = 0.90f + rng.nextFloat() * 0.65f;
    s.headT = 0.0f;
    s.drawnT = 0.0f;
    s.colour = pal[static_cast<size_t>(rng.nextInt(static_cast<int>(pal.size())))];
    s.baseOpacity = 0.48f + rng.nextFloat() * 0.26f;
    s.seed = rng.nextInt(99999);
}

struct PosterSceneLayout
{
    juce::Rectangle<float> titleArea, posterSheet, chatBubble, mascotRect;
    juce::Rectangle<float> closeBtn, nextBtn, redrawBtn, prevBtn, dotRects[4];
};

PosterSceneLayout computeSceneLayout(int w, int h, bool singleMode) noexcept
{
    PosterSceneLayout L;
    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);

    L.titleArea = { 24.0f, 14.0f, juce::jmax(300.0f, fw - 48.0f), 76.0f };

    // Poster sempre centrato orizzontalmente sulla scrivania
    const float sheetH = juce::jmin(535.0f, fh - 120.0f);
    const float sheetW = juce::jmin(416.0f, sheetH * 0.72f);
    const float sheetX = (fw - sheetW) * 0.5f;
    const float sheetY = L.titleArea.getBottom() + (fh - L.titleArea.getBottom() - sheetH) * 0.44f;
    L.posterSheet = { sheetX, sheetY, sheetW, sheetH };

    const float mascotW = 108.0f;
    const float mascotH = 152.0f;
    const float availRight = fw - (sheetX + sheetW) - mascotW - 42.0f;
    const float chatW = juce::jlimit(270.0f, 412.0f, availRight);
    const float chatH = 196.0f;

    L.mascotRect = { fw - mascotW - 18.0f, fh - mascotH - 18.0f, mascotW, mascotH };
    L.chatBubble = { L.mascotRect.getX() - chatW - 14.0f, fh - chatH - 22.0f, chatW, chatH };

    L.closeBtn  = { L.chatBubble.getRight() - 32.0f, L.chatBubble.getY() + 10.0f, 24.0f, 24.0f };
    L.redrawBtn = { L.chatBubble.getX() + 18.0f, L.chatBubble.getBottom() - 38.0f, 68.0f, 26.0f };
    L.nextBtn   = { L.chatBubble.getRight() - 184.0f, L.chatBubble.getBottom() - 40.0f, 168.0f, 30.0f };

    if (!singleMode)
    {
        L.prevBtn = { L.chatBubble.getX() + 16.0f, L.chatBubble.getBottom() - 38.0f, 36.0f, 26.0f };
        for (int i = 0; i < 4; ++i)
            L.dotRects[i] = { L.chatBubble.getX() + 58.0f + static_cast<float>(i) * 14.0f,
                              L.chatBubble.getBottom() - 30.0f, 10.0f, 12.0f };
    }

    return L;
}

juce::Point<float> computePoleStarPoint(const ManifestoPosterState& st,
                                        const juce::Rectangle<float>& posterSheet,
                                        int poleIdx) noexcept
{
    static constexpr float kStarUV[5][2] = {
        { 0.560f, 0.128f }, // Tangibile
        { 0.488f, 0.175f }, // Dialogo
        { 0.822f, 0.145f }, // Personale
        { 0.702f, 0.248f }, // Interattivo
        { 0.378f, 0.188f }  // Democratico
    };
    const int idx = juce::jlimit(0, 4, poleIdx);
    const float enterEased = easeOutCubicLocal(st.enterProgress);
    const float scale = 0.95f + 0.05f * enterEased;
    const float shiftX = st.parallaxX * 10.0f;
    const float shiftY = st.parallaxY * 8.0f;
    const float rotRad = st.parallaxX * 0.012f;
    const auto sBounds = posterSheet.translated(shiftX, shiftY);
    const auto artRect = sBounds.reduced(11.0f);

    float imgW = artRect.getWidth();
    float imgH = artRect.getHeight();
    const auto& src = st.posterImages[1];
    if (src.isValid() && src.getWidth() > 0 && src.getHeight() > 0)
    {
        const float sc = juce::jmin(artRect.getWidth() / static_cast<float>(src.getWidth()),
                                    artRect.getHeight() / static_cast<float>(src.getHeight()));
        imgW = static_cast<float>(src.getWidth()) * sc;
        imgH = static_cast<float>(src.getHeight()) * sc;
    }

    const float px = (artRect.getCentreX() - imgW * 0.5f) + kStarUV[idx][0] * imgW;
    const float py = (artRect.getCentreY() - imgH * 0.5f) + kStarUV[idx][1] * imgH;
    juce::Point<float> pt(px, py);
    const auto xform = juce::AffineTransform::scale(scale, scale, sBounds.getCentreX(), sBounds.getCentreY())
                           .rotated(rotRad, sBounds.getCentreX(), sBounds.getCentreY());
    pt.applyTransform(xform);
    return pt;
}

void drawTwinklingPoleStars(juce::Graphics& g,
                            const ManifestoPosterState& st,
                            const juce::Rectangle<float>& posterSheet,
                            int w, int h)
{
    if (st.currentPoster != 1)
        return;

    const int activePole = (st.hoveredPoleIdx >= 0) ? st.hoveredPoleIdx : st.pinnedPoleIdx;
    juce::Point<float> starPts[5];

    for (int i = 0; i < 5; ++i)
    {
        const float bobY = std::sin(st.animTime * 2.5f + static_cast<float>(i) * 1.35f) * 1.4f;
        const float wobbleRot = std::sin(st.animTime * 2.1f + static_cast<float>(i) * 0.9f) * 0.14f;
        const float pulse = 0.5f + 0.5f * std::sin(st.animTime * 3.8f + static_cast<float>(i) * 1.7f);
        const bool isActive = (activePole == i);
        const auto pt = computePoleStarPoint(st, posterSheet, i) + juce::Point<float>(0.0f, bobY);
        starPts[i] = pt;

        const juce::Colour pCol(kPoles[i].col);
        const float outerR = isActive ? (7.8f + pulse * 0.8f) : (5.2f + pulse * 0.85f);
        const float innerR = outerR * (isActive ? 0.40f : 0.36f);

        g.setColour(pCol.withAlpha(isActive ? 0.30f : (0.08f + 0.07f * pulse)));
        const float haloR = outerR * (isActive ? 2.10f : 1.65f);
        g.fillEllipse(pt.x - haloR, pt.y - haloR, haloR * 2.0f, haloR * 2.0f);

        juce::Path star;
        for (int k = 0; k < 10; ++k)
        {
            const float rad = ((k % 2) == 0) ? outerR : innerR;
            const float ang = wobbleRot + static_cast<float>(k) * (juce::MathConstants<float>::pi / 5.0f) - juce::MathConstants<float>::halfPi;
            const juce::Point<float> sp(pt.x + std::cos(ang) * rad, pt.y + std::sin(ang) * rad);
            if (k == 0) star.startNewSubPath(sp);
            else star.lineTo(sp);
        }
        star.closeSubPath();

        g.setColour(isActive ? juce::Colour(0xFFFFF7C2).withAlpha(0.98f)
                             : juce::Colour(0xFFFFE57F).withAlpha(0.82f));
        g.fillPath(star);
        g.setColour(juce::Colour(0xFF161920).withAlpha(isActive ? 0.95f : 0.72f));
        g.strokePath(star, juce::PathStrokeType(isActive ? 1.5f : 1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (activePole >= 0 && activePole < 5)
    {
        const auto& sp = kPoles[activePole];
        const juce::Colour pCol(sp.col);
        const auto starPt = starPts[activePole];
        const float tipW = 286.0f;
        const float tipH = 104.0f;
        const bool placeRight = (starPt.x + tipW + 24.0f < static_cast<float>(w));
        const float bx = placeRight ? (starPt.x + 18.0f) : juce::jmax(16.0f, starPt.x - tipW - 18.0f);
        const float by = juce::jlimit(88.0f, static_cast<float>(h) - tipH - 18.0f, starPt.y - tipH * 0.45f);
        const juce::Rectangle<float> tipBox(bx, by, tipW, tipH);

        MiMOMascotChat::paintSpeechBubble(g, tipBox, starPt, pCol, true, 0.98f);
        MiMOMascotChat::drawComicBubbleText(g, tipBox.reduced(16.0f, 12.0f),
                                            juce::String::fromUTF8(sp.label),
                                            juce::String::fromUTF8(sp.desc),
                                            1000.0f, false, 0, 1,
                                            juce::Colour(0xFFFFE57F),
                                            juce::Colours::white, st.animTime);
    }
}

std::vector<juce::String> getPosterSpeechChunks(const PosterSceneLayout& L, int posterIdx)
{
    const auto& copy = kPosters[juce::jlimit(0, 3, posterIdx)];
    return MiMOMascotChat::splitSpeechChunksToFit(
        juce::String::fromUTF8(copy.chatBody),
        "MiMO  " + juce::String::fromUTF8("\xc2\xb7 ") + juce::String::fromUTF8(copy.subTitle),
        L.chatBubble.getWidth() - 48.0f, L.chatBubble.getHeight() - 56.0f);
}

void drawMiMOChatOverlay(juce::Graphics& g,
                         const PosterSceneLayout& L,
                         const ManifestoPosterState& st,
                         juce::Colour accent,
                         float enterEased)
{
    const float bob = std::sin(st.animTime * 2.8f) * 3.5f;
    MiMOMascotChat::paintMascot(g, true, L.mascotRect, bob, enterEased);

    const juce::Point<float> tailTip(L.mascotRect.getX() + 10.0f, L.mascotRect.getY() + 56.0f + bob);
    MiMOMascotChat::paintSpeechBubble(g, L.chatBubble, tailTip, accent, true, enterEased);

    const auto& copy = kPosters[st.currentPoster];
    const auto chunks = getPosterSpeechChunks(L, st.currentPoster);
    const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
    const bool hasMore = (cIdx + 1 < static_cast<int>(chunks.size()));

    g.setColour(juce::Colours::white.withAlpha(L.closeBtn.contains(st.lastMouse) ? 0.95f : 0.55f));
    g.setFont(juce::Font("Segoe UI", 14.0f, juce::Font::bold));
    g.drawText("X", L.closeBtn.toNearestInt(), juce::Justification::centred);

    const juce::Rectangle<float> textArea(L.chatBubble.getX() + 18.0f, L.chatBubble.getY() + 14.0f,
                                          L.chatBubble.getWidth() - 48.0f, L.chatBubble.getHeight() - 56.0f);
    MiMOMascotChat::drawComicBubbleText(g, textArea,
                                        "MiMO  " + juce::String::fromUTF8("\xc2\xb7 ") + juce::String::fromUTF8(copy.subTitle),
                                        chunks[static_cast<size_t>(cIdx)],
                                        st.chatRevealChars, hasMore, cIdx, static_cast<int>(chunks.size()),
                                        juce::Colour(0xFFFFD166), juce::Colour(0xFFF9FAFB), st.animTime);

    if (st.singlePosterMode)
    {
        g.setColour(juce::Colours::white.withAlpha(L.redrawBtn.contains(st.lastMouse) ? 0.95f : 0.62f));
        g.setFont(juce::Font("Segoe UI", 11.5f, juce::Font::bold));
        g.drawText("Ridisegna", L.redrawBtn.toNearestInt(), juce::Justification::centredLeft);
    }
    else
    {
        if (st.currentPoster > 0)
        {
            g.setColour(juce::Colours::white.withAlpha(L.prevBtn.contains(st.lastMouse) ? 0.95f : 0.65f));
            g.setFont(juce::Font("Segoe UI", 14.0f, juce::Font::bold));
            g.drawText(juce::String::fromUTF8("\xe2\x86\x90"), L.prevBtn.toNearestInt(), juce::Justification::centred);
        }
        for (int i = 0; i < 4; ++i)
        {
            const bool act = (i == st.currentPoster);
            g.setColour(act ? juce::Colour(0xFFFFD166) : juce::Colours::white.withAlpha(0.40f));
            g.fillEllipse(L.dotRects[i].getX(), L.dotRects[i].getY(), act ? 8.0f : 5.5f, act ? 8.0f : 5.5f);
        }
    }

    const bool hovNext = L.nextBtn.contains(st.lastMouse);
    const juce::String cta = st.singlePosterMode
        ? juce::String::fromUTF8(copy.singleCta)
        : (st.currentPoster == 3 ? juce::String::fromUTF8("Inizia \xe2\x86\x92")
                                 : juce::String::fromUTF8("Avanti \xe2\x86\x92"));
    g.setColour(juce::Colour(0xFF0E1420).withAlpha(hovNext ? 0.85f : 0.65f));
    g.fillRoundedRectangle(L.nextBtn, 8.0f);
    g.setColour(juce::Colour(0xFFFFD166).withAlpha(hovNext ? 1.0f : 0.78f));
    g.drawRoundedRectangle(L.nextBtn, 8.0f, 1.5f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font("Segoe UI", 12.5f, juce::Font::bold));
    g.drawText(cta, L.nextBtn.toNearestInt(), juce::Justification::centred);
}

} // namespace

void ManifestoPosterView::open(MainComponent& comp, bool startOnboardingAfter, int startPosterIdx,
                               bool singleMode, int targetChapterOnClose)
{
    auto& st = comp.manifestoPoster;
    st.isOpen = true;
    st.singlePosterMode = singleMode;
    st.startOnboardingOnFinish = startOnboardingAfter;
    st.onCloseStartChapter = startOnboardingAfter ? targetChapterOnClose : -1;
    st.currentPoster = juce::jlimit(0, 3, startPosterIdx);
    st.hoveredPoleIdx = -1;
    st.pinnedPoleIdx = -1;
    st.selectedPoleIdx = 0;
    st.chatChunkIdx = 0;
    st.chatRevealChars = 0.0f;
    st.cachedPosterDisplay = {};
    st.cachedPosterIdx = -1;
    ManifestoCrayonRenderer::ensurePaperTooth(st);
    ensurePosterLoaded(st, st.currentPoster);
    triggerFreshCrayonStrokes(comp);
    comp.repaint();
}

void ManifestoPosterView::close(MainComponent& comp, bool triggerOnboardingIfRequested)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return;

    const bool reachedAll = (!st.singlePosterMode) || (st.currentPoster >= 3);
    const int nextChapter = (st.startOnboardingOnFinish && triggerOnboardingIfRequested) ? st.onCloseStartChapter : -1;
    st.isOpen = false;
    st.activeStrokes.clear();

    comp.badgeStore.setManifestoViewed(true);
    if (reachedAll || (!triggerOnboardingIfRequested && st.currentPoster >= 3))
    {
        if (comp.badgeStore.unlockBadge(mimo::data::BadgeId::Manifesto, "manifesto"))
            BadgeShowcaseOverlay::triggerUnlockCelebration(comp, mimo::data::BadgeId::Manifesto);
    }

    if (nextChapter >= 0 && nextChapter < 4)
        OnboardingController::startOrResumeChapter(comp, static_cast<OnboardingChapter>(nextChapter), false);

    comp.repaint();
}

void ManifestoPosterView::goToPoster(MainComponent& comp, int idx)
{
    auto& st = comp.manifestoPoster;
    st.currentPoster = juce::jlimit(0, 3, idx);
    st.hoveredPoleIdx = -1;
    st.pinnedPoleIdx = -1;
    st.chatChunkIdx = 0;
    st.chatRevealChars = 0.0f;
    st.cachedPosterDisplay = {};
    st.cachedPosterIdx = -1;
    ManifestoCrayonRenderer::ensurePaperTooth(st);
    ensurePosterLoaded(st, st.currentPoster);
    triggerFreshCrayonStrokes(comp);
    if (st.currentPoster == 3)
    {
        comp.badgeStore.setManifestoViewed(true);
        if (comp.badgeStore.unlockBadge(mimo::data::BadgeId::Manifesto, "manifesto"))
            BadgeShowcaseOverlay::triggerUnlockCelebration(comp, mimo::data::BadgeId::Manifesto);
    }
    comp.repaint();
}

void ManifestoPosterView::triggerFreshCrayonStrokes(MainComponent& comp)
{
    auto& st = comp.manifestoPoster;
    st.animTime = 0.0f;
    st.enterProgress = 0.0f;
    st.chatChunkIdx = 0;
    st.chatRevealChars = 0.0f;
    st.activeStrokes.clear();

    const int w = juce::jmax(800, comp.getWidth());
    const int h = juce::jmax(600, comp.getHeight());
    ManifestoCrayonRenderer::ensurePaperTooth(st);
    ManifestoCrayonRenderer::ensureCrayonLayerSized(st, w, h);
    st.crayonLayer.clear(st.crayonLayer.getBounds());

    const auto& pal = st.posterPalettes[static_cast<size_t>(st.currentPoster)];
    if (pal.empty())
        return;

    juce::Random rng(juce::Time::getHighResolutionTicks() ^ static_cast<juce::int64>(st.currentPoster * 7919 + 31));
    for (int i = 0; i < 6; ++i)
    {
        CrayonStrokeCue s;
        generateRandomSnakeStroke(s, rng, static_cast<float>(w), static_cast<float>(h), pal, i, static_cast<float>(i) * 0.12f);
        st.activeStrokes.push_back(s);
    }
}

bool ManifestoPosterView::tick(MainComponent& comp, float dt)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return false;

    const int w = juce::jmax(800, comp.getWidth());
    const int h = juce::jmax(600, comp.getHeight());
    ManifestoCrayonRenderer::ensurePaperTooth(st);
    ManifestoCrayonRenderer::ensureCrayonLayerSized(st, w, h);

    const float fw = static_cast<float>(w);
    const float fh = static_cast<float>(h);
    const float targetPx = (st.lastMouse.x >= 0.0f) ? juce::jlimit(-1.0f, 1.0f, (st.lastMouse.x / fw) * 2.0f - 1.0f) : 0.0f;
    const float targetPy = (st.lastMouse.y >= 0.0f) ? juce::jlimit(-1.0f, 1.0f, (st.lastMouse.y / fh) * 2.0f - 1.0f) : 0.0f;
    const float k = 1.0f - std::exp(-9.0f * dt);
    st.parallaxX += (targetPx - st.parallaxX) * k;
    st.parallaxY += (targetPy - st.parallaxY) * k;

    st.animTime += dt;
    st.enterProgress = juce::jlimit(0.0f, 1.0f, st.animTime / 0.28f);

    const auto posterL = computeSceneLayout(w, h, st.singlePosterMode);
    const auto chunks = getPosterSpeechChunks(posterL, st.currentPoster);
    const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
    const float maxLen = static_cast<float>(chunks[static_cast<size_t>(cIdx)].length());
    st.chatRevealChars = juce::jmin(maxLen, st.chatRevealChars + dt * 78.0f);

    // Dissolvenza continua stile Snake: la coda scompare mentre la testa continua a muoversi all'infinito
    ManifestoCrayonRenderer::fadeCrayonLayer(st, 2);

    const auto& pal = st.posterPalettes[static_cast<size_t>(st.currentPoster)];
    juce::Random rng(juce::Time::getHighResolutionTicks() ^ static_cast<juce::int64>(st.activeStrokes.size() + 13));

    for (size_t i = 0; i < st.activeStrokes.size(); ++i)
    {
        auto& s = st.activeStrokes[i];
        if (s.delay > 0.0f)
        {
            s.delay -= dt;
            continue;
        }
        s.headT += dt / juce::jmax(0.25f, s.duration);
        const float clampedHead = juce::jmin(1.0f, s.headT);
        if (clampedHead > s.drawnT + 0.002f)
        {
            ManifestoCrayonRenderer::rasterizeCrayonSegment(st, s, s.drawnT, clampedHead);
            s.drawnT = clampedHead;
        }
        if (s.headT >= 1.15f && !pal.empty())
            generateRandomSnakeStroke(s, rng, fw, fh, pal, static_cast<int>(i) + rng.nextInt(4), 0.02f);
    }

    return true;
}

void ManifestoPosterView::paint(juce::Graphics& g, MainComponent& comp)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return;

    ManifestoCrayonRenderer::ensurePaperTooth(st);
    ensurePosterLoaded(st, st.currentPoster);

    const int w = comp.getWidth();
    const int h = comp.getHeight();
    const auto L = computeSceneLayout(w, h, st.singlePosterMode);
    const float enterEased = easeOutCubicLocal(st.enterProgress);

    // 1. Scrivania scura calda senza riquadri o pannelli di finestra
    g.setColour(juce::Colour(0xFF0E1017).withAlpha(0.84f * juce::jlimit(0.25f, 1.0f, enterEased + 0.35f)));
    g.fillRect(0, 0, w, h);

    // 2. Serpenti infiniti a pastello a cera
    if (st.crayonLayer.isValid())
    {
        g.setOpacity(0.96f);
        g.drawImage(st.crayonLayer, 0, 0, w, h, 0, 0, st.crayonLayerW, st.crayonLayerH);
        g.setOpacity(1.0f);
    }

    const auto& pal = st.posterPalettes[static_cast<size_t>(st.currentPoster)];
    const juce::Colour accent = pal.empty() ? MiMOLookAndFeel::familyTempo : pal.front();
    st.lastLayoutBounds = L.posterSheet.getUnion(L.chatBubble);

    // 2b. Titolo a pastelli a cera scritto in alto sopra tutto
    const auto& copy = kPosters[st.currentPoster];
    MiMOMascotChat::drawCrayonBannerTitle(g, L.titleArea, juce::String::fromUTF8(copy.bannerTitle),
                                          juce::String::fromUTF8(copy.subTitle), accent,
                                          juce::jlimit(0.0f, 1.0f, st.animTime / 0.45f));

    // 3. Poster fisico 3D puro (parallasse, ombra a 3 strati, cartoncino, scotch o puntina)
    {
        juce::Graphics::ScopedSaveState pState(g);
        const float scale = 0.95f + 0.05f * enterEased;
        const float shiftX = st.parallaxX * 10.0f;
        const float shiftY = st.parallaxY * 8.0f;
        const float rotRad = st.parallaxX * 0.012f;
        const auto sBounds = L.posterSheet.translated(shiftX, shiftY);

        g.addTransform(juce::AffineTransform::scale(scale, scale, sBounds.getCentreX(), sBounds.getCentreY())
                           .rotated(rotRad, sBounds.getCentreX(), sBounds.getCentreY()));

        const float shOffX = -st.parallaxX * 17.0f + 7.0f;
        const float shOffY = -st.parallaxY * 15.0f + 16.0f;
        g.setColour(juce::Colours::black.withAlpha(0.12f));
        g.fillRoundedRectangle(sBounds.translated(shOffX * 1.45f, shOffY * 1.45f).expanded(7.0f), 6.0f);
        g.setColour(juce::Colours::black.withAlpha(0.18f));
        g.fillRoundedRectangle(sBounds.translated(shOffX, shOffY).expanded(3.0f), 4.0f);
        g.setColour(juce::Colours::black.withAlpha(0.24f));
        g.fillRoundedRectangle(sBounds.translated(shOffX * 0.5f, shOffY * 0.5f), 2.5f);

        g.setColour(juce::Colour(0xFFFAF6EE));
        g.fillRoundedRectangle(sBounds, 3.0f);
        g.setColour(juce::Colour(0x402A241A));
        g.drawRoundedRectangle(sBounds, 3.0f, 1.3f);

        const auto artRect = sBounds.reduced(11.0f);
        ensureDisplayPosterCached(st, st.currentPoster, static_cast<int>(artRect.getWidth()), static_cast<int>(artRect.getHeight()));
        if (st.cachedPosterDisplay.isValid())
        {
            const int dx = static_cast<int>(artRect.getCentreX() - static_cast<float>(st.cachedPosterDisplay.getWidth()) * 0.5f);
            const int dy = static_cast<int>(artRect.getCentreY() - static_cast<float>(st.cachedPosterDisplay.getHeight()) * 0.5f);
            g.setOpacity(enterEased);
            g.drawImageAt(st.cachedPosterDisplay, dx, dy);
            g.setOpacity(1.0f);
        }

        juce::ColourGradient paperSheen(juce::Colours::white.withAlpha(0.14f),
                                        sBounds.getX() + (0.5f + 0.4f * st.parallaxX) * sBounds.getWidth(),
                                        sBounds.getY() + (0.25f + 0.3f * st.parallaxY) * sBounds.getHeight(),
                                        juce::Colours::black.withAlpha(0.06f),
                                        sBounds.getRight(), sBounds.getBottom(), false);
        g.setGradientFill(paperSheen);
        g.fillRoundedRectangle(sBounds, 3.0f);

        const juce::Point<float> fastenerPt(sBounds.getCentreX(), sBounds.getY() + 2.0f);
        if (st.currentPoster == 0 || st.currentPoster == 2)
            ManifestoCrayonRenderer::drawPhysicalTape(g, fastenerPt, st.currentPoster);
        else
            ManifestoCrayonRenderer::drawPhysicalPushpin(g, fastenerPt + juce::Point<float>(0.0f, 10.0f), accent);
    }

    // 4. MiMO in basso a destra + stelline cliccabili sopra la Stella Polare
    g.setOpacity(enterEased);
    drawMiMOChatOverlay(g, L, st, accent, enterEased);
    drawTwinklingPoleStars(g, st, L.posterSheet, w, h);
    g.setOpacity(1.0f);
}

bool ManifestoPosterView::handleMouseDown(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return false;

    const auto L = computeSceneLayout(comp.getWidth(), comp.getHeight(), st.singlePosterMode);
    const auto cHit = L.chatBubble.getUnion(L.mascotRect);
    const auto sHit = L.posterSheet.translated(st.parallaxX * 10.0f, st.parallaxY * 8.0f);

    if (st.currentPoster == 1)
    {
        for (int i = 0; i < 5; ++i)
        {
            const auto sPt = computePoleStarPoint(st, L.posterSheet, i);
            if (pt.getDistanceFrom(sPt) <= 18.0f)
            {
                st.pinnedPoleIdx = (st.pinnedPoleIdx == i) ? -1 : i;
                st.selectedPoleIdx = i;
                comp.repaint();
                return true;
            }
        }
    }

    if (L.closeBtn.contains(pt) || (!cHit.contains(pt) && !sHit.contains(pt))) { close(comp, false); return true; }
    if (st.singlePosterMode && L.redrawBtn.contains(pt)) { triggerFreshCrayonStrokes(comp); return true; }
    if (!st.singlePosterMode && st.currentPoster > 0 && L.prevBtn.contains(pt)) { goToPoster(comp, st.currentPoster - 1); return true; }
    if (L.nextBtn.contains(pt))
    {
        if (!st.singlePosterMode && st.currentPoster < 3) goToPoster(comp, st.currentPoster + 1);
        else close(comp, true);
        return true;
    }
    if (!st.singlePosterMode)
    {
        for (int i = 0; i < 4; ++i)
            if (L.dotRects[i].expanded(4.0f).contains(pt)) { goToPoster(comp, i); return true; }
    }
    if (L.chatBubble.contains(pt))
    {
        const auto chunks = getPosterSpeechChunks(L, st.currentPoster);
        const int cIdx = juce::jlimit(0, juce::jmax(0, static_cast<int>(chunks.size()) - 1), st.chatChunkIdx);
        const float fullLen = static_cast<float>(chunks[static_cast<size_t>(cIdx)].length());
        if (st.chatRevealChars < fullLen - 0.5f)
            st.chatRevealChars = fullLen;
        else if (cIdx + 1 < static_cast<int>(chunks.size()))
        {
            st.chatChunkIdx = cIdx + 1;
            st.chatRevealChars = 0.0f;
        }
        comp.repaint();
        return true;
    }
    return true;
}

bool ManifestoPosterView::handleMouseMove(MainComponent& comp, const juce::Point<float>& pt)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return false;

    st.lastMouse = pt;
    const auto L = computeSceneLayout(comp.getWidth(), comp.getHeight(), st.singlePosterMode);

    int newHovPole = -1;
    bool interactive = L.closeBtn.contains(pt) || L.nextBtn.contains(pt) || L.chatBubble.contains(pt) ||
                       (st.singlePosterMode && L.redrawBtn.contains(pt)) ||
                       (!st.singlePosterMode && st.currentPoster > 0 && L.prevBtn.contains(pt));
    if (!st.singlePosterMode)
    {
        for (int i = 0; i < 4 && !interactive; ++i)
            if (L.dotRects[i].expanded(4.0f).contains(pt))
                interactive = true;
    }
    if (st.currentPoster == 1)
    {
        for (int i = 0; i < 5; ++i)
        {
            const auto sPt = computePoleStarPoint(st, L.posterSheet, i);
            if (pt.getDistanceFrom(sPt) <= 18.0f)
            {
                newHovPole = i;
                st.selectedPoleIdx = i;
                interactive = true;
                break;
            }
        }
    }

    st.hoveredPoleIdx = newHovPole;
    comp.setMouseCursor(interactive ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    return true;
}

bool ManifestoPosterView::handleKeyPressed(MainComponent& comp, const juce::KeyPress& key)
{
    auto& st = comp.manifestoPoster;
    if (!st.isOpen)
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        close(comp, false);
        return true;
    }
    if (!st.singlePosterMode && key == juce::KeyPress::leftKey && st.currentPoster > 0)
    {
        goToPoster(comp, st.currentPoster - 1);
        return true;
    }
    if (key == juce::KeyPress::rightKey || key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
    {
        if (!st.singlePosterMode && st.currentPoster < 3)
            goToPoster(comp, st.currentPoster + 1);
        else
            close(comp, true);
        return true;
    }
    return true;
}

} // namespace mimo
