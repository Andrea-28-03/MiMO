#include "CanvasGraphEditor.h"
#include "CanvasLayoutSolver.h"
#include "TrackCardGroupUi.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

void CanvasGraphEditor::toggleDrumInCanvas(MainComponent& comp)
{
    if (comp.isDrumInCanvas())
    {
        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
            [](const CanvasCable& c) { return c.sourceNodeId == "hw-drum" || c.targetNodeId == "hw-drum"; }), comp.cables.end());
        comp.nodes.erase(std::remove_if(comp.nodes.begin(), comp.nodes.end(),
            [](const CanvasNode& n) { return n.id == "hw-drum"; }), comp.nodes.end());
        if (comp.selectedNodeId == "hw-drum")
            comp.selectedNodeId.clear();
    }
    else
    {
        CanvasNode drum;
        drum.id = "hw-drum";
        drum.type = NodeType::HardwareModule;
        drum.label = "Modulo Percussioni Piezo";
        drum.subtitle = "1-5 Sensori Tattili Indipendenti";
        drum.portBadge = "P1";
        drum.pos = { -280.0f, 175.0f };
        drum.size = { 265.0f, 196.0f };
        drum.crayonColour = juce::Colour(0xFF0284C7);
        drum.modOutputs = {
            { "vel", "Velocity Dinamica", MiMOLookAndFeel::crayonCherry }
        };
        static const char* defaultPadNames[] = { "Kick", "Snare", "Hi-Hat", "Tom" };
        drum.outputGroups.clear();
        for (int i = 0; i < 4; ++i)
        {
            NodeOutputGroup grp;
            grp.id = "piezo_pad_" + juce::String(i + 1);
            grp.name = "Pad " + juce::String(i + 1) + " (" + defaultPadNames[i] + ")";
            grp.isExpanded = false;
            grp.items = {
                { "mod:piezo_vel_" + juce::String(i + 1), juce::CharPointer_UTF8("Velocità Dinamica"), MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
                { "audio:piezo_raw_" + juce::String(i + 1), "Audio RAW", MiMOLookAndFeel::crayonSage, false, "(audio puro piezo)" }
            };
            drum.outputGroups.push_back(grp);
        }
        drum.size.y = CanvasGeometry::getNodeCalculatedHeight(drum);
        const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LeftInput, drum.size);
        drum.pos = slot;
        drum.targetPos = slot;
        comp.nodes.push_back(drum);

        comp.cables.push_back({ "c-drum-pi", "hw-drum", "audio:out", "rockpi", "audio:p1", false, MiMOLookAndFeel::fountainInk, {} });
        CanvasLayoutSolver::resolveOverlapsSmoothly(comp, "hw-drum");
    }

    comp.updateHardwareDeviceStates();
    comp.syncAudioRoutes();
    comp.repaint();
}

void CanvasGraphEditor::toggleMicInCanvas(MainComponent& comp)
{
    comp.micDropdownOpen = false;
    if (comp.isMicInCanvas())
    {
        comp.stopRealMicrophone();
        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
            [](const CanvasCable& c) { return c.sourceNodeId == "hw-mic" || c.targetNodeId == "hw-mic"; }), comp.cables.end());
        comp.nodes.erase(std::remove_if(comp.nodes.begin(), comp.nodes.end(),
            [](const CanvasNode& n) { return n.id == "hw-mic" || n.isIntegratedMic; }), comp.nodes.end());
        if (comp.selectedNodeId == "hw-mic")
            comp.selectedNodeId.clear();
    }
    else
    {
        CanvasNode micNode;
        micNode.id = "hw-mic";
        micNode.type = NodeType::HardwareModule;
        micNode.isIntegratedMic = true;
        micNode.label = "Microfono Live & Pitch";
        micNode.portBadge = "MIC";
        micNode.subtitle = "Trigger, Pitch CV & Envelope";
        micNode.pos = { -560.0f, 175.0f };
        micNode.size = { 260.0f, 260.0f };
        micNode.crayonColour = juce::Colour(0xFF06B6D4);
        micNode.modOutputs = {
            { "pitch", "Pitch CV (Voce)",       MiMOLookAndFeel::crayonCyan },
            { "env",   "Dynamic Env Follower",  MiMOLookAndFeel::crayonPeach },
            { "gate",  "Gate Voce (On/Off)",    MiMOLookAndFeel::crayonMint }
        };
        const auto slot = CanvasLayoutSolver::findFreeWorldSlot(comp, SemanticZone::LeftInput, micNode.size);
        micNode.pos = slot;
        micNode.targetPos = slot;
        comp.nodes.push_back(micNode);
        CanvasLayoutSolver::resolveOverlapsSmoothly(comp, "hw-mic");
        comp.startRealMicrophone();
    }

    comp.updateHardwareDeviceStates();
    comp.syncAudioRoutes();
    comp.repaint();
}

std::vector<NodeOutputGroup> CanvasGraphEditor::buildVisionOutputGroups(const juce::String& rawId)
{
    const juce::String moduleId = (rawId == "hw-webcam") ? juce::String("hw-eye") : rawId;

    if (moduleId == "hw-brows")
    {
        NodeOutputGroup dx;
        dx.id = "brows_dx";
        dx.name = "Sopracciglia DX";
        dx.isExpanded = true;
        dx.items = {
            { "mod:brow_dx_lift",      "Alzata DX",            MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
            { "mod:brow_dx_furrow",    "Aggrottamento DX",     MiMOLookAndFeel::crayonLilac,  false, "(verso manopola)" },
            { "trigger:brow_dx_raise", "Trigger Alza DX",      juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" },
            { "trigger:brow_dx_furrow","Trigger Aggrotta DX",  juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup sx;
        sx.id = "brows_sx";
        sx.name = "Sopracciglia SX";
        sx.isExpanded = true;
        sx.items = {
            { "mod:brow_sx_lift",      "Alzata SX",            MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:brow_sx_furrow",    "Aggrottamento SX",     MiMOLookAndFeel::crayonLilac,  false, "(verso manopola)" },
            { "trigger:brow_sx_raise", "Trigger Alza SX",      juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" },
            { "trigger:brow_sx_furrow","Trigger Aggrotta SX",  juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup sync;
        sync.id = "brows_sync";
        sync.name = "Asse & Sincronia";
        sync.isExpanded = false;
        sync.items = {
            { "mod:brows_tilt",   "Tilt DX / SX",       MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "trigger:brows_both","Trigger Entrambe",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" }
        };
        return { dx, sx, sync };
    }

    if (moduleId == "hw-eyes")
    {
        NodeOutputGroup dx;
        dx.id = "eyes_dx";
        dx.name = "Occhio Destro (DX)";
        dx.isExpanded = true;
        dx.items = {
            { "mod:eye_dx_open",    "Apertura DX",      MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:eye_dx_blink",   "Chiusura / Blink", MiMOLookAndFeel::crayonSage,  false, "(verso manopola)" },
            { "trigger:eye_dx_blink","Trigger Blink DX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup sx;
        sx.id = "eyes_sx";
        sx.name = "Occhio Sinistro (SX)";
        sx.isExpanded = true;
        sx.items = {
            { "mod:eye_sx_open",    "Apertura SX",      MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:eye_sx_blink",   "Chiusura / Blink", MiMOLookAndFeel::crayonSage,  false, "(verso manopola)" },
            { "trigger:eye_sx_blink","Trigger Blink SX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup gaze;
        gaze.id = "eyes_gaze";
        gaze.name = "Sguardo & Stupore";
        gaze.isExpanded = false;
        gaze.items = {
            { "mod:gaze_x",             "Sguardo Orizz. X",      MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
            { "mod:gaze_y",             "Sguardo Vert. Y",       MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:eyes_wide",          "Occhi Spalancati",      MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
            { "trigger:eyes_double_blink","Trigger Doppio Blink",juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" }
        };
        return { dx, sx, gaze };
    }

    if (moduleId == "hw-smile")
    {
        NodeOutputGroup mainGrp;
        mainGrp.id = "smile_main";
        mainGrp.name = "Sorriso & Bocca";
        mainGrp.isExpanded = true;
        mainGrp.items = {
            { "mod:smile_amount", "Intensita' Sorriso", MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" },
            { "mod:smile_width",  "Larghezza Sorriso",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:mouth_open",   "Apertura Bocca",     MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
            { "trigger:smile_snap","Trigger Sorriso",   juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" },
            { "trigger:mouth_pop", "Trigger Pop Bocca", juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup sidesGrp;
        sidesGrp.id = "smile_sides";
        sidesGrp.name = "Sorriso DX / SX";
        sidesGrp.isExpanded = false;
        sidesGrp.items = {
            { "mod:smile_dx", "Sorriso DX", MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:smile_sx", "Sorriso SX", MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
        };
        return { mainGrp, sidesGrp };
    }

    if (moduleId == "hw-mustache")
    {
        NodeOutputGroup curlGrp;
        curlGrp.id = "baffi_curl";
        curlGrp.name = "Arriccio & Guizzo Baffi";
        curlGrp.isExpanded = true;
        curlGrp.items = {
            { "mod:baffi_curl",   "Arriccio Baffi",       MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:baffi_wiggle", "Micro-Guizzo Baffi",   MiMOLookAndFeel::crayonSage,  false, "(verso manopola)" },
            { "trigger:baffi_twitch","Trigger Guizzo Baffi",juce::Colour(0xFFFF7A18),   true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup sidesGrp;
        sidesGrp.id = "baffi_sides";
        sidesGrp.name = "Baffi DX / SX";
        sidesGrp.isExpanded = true;
        sidesGrp.items = {
            { "mod:baffi_dx",       "Arriccio DX",       MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:baffi_sx",       "Arriccio SX",       MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "trigger:baffi_dx_snap","Trigger Guizzo DX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:baffi_sx_snap","Trigger Guizzo SX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" }
        };
        return { curlGrp, sidesGrp };
    }

    if (moduleId == "hw-body")
    {
        NodeOutputGroup core;
        core.id = "body_core";
        core.name = "Baricentro, Testa & Busto";
        core.isExpanded = true;
        core.items = {
            { "mod:body_x",     "Posizione Corpo X",   MiMOLookAndFeel::crayonMint,   false, "(verso manopola)" },
            { "mod:body_y",     "Altezza / Salto Y",   MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
            { "mod:body_z",     "Distanza / Scala Z",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
            { "mod:head_x",     "Testa Orizz. X",      MiMOLookAndFeel::crayonLilac,  false, "(verso manopola)" },
            { "mod:head_y",     "Testa Vert. Y",       MiMOLookAndFeel::crayonLilac,  false, "(verso manopola)" },
            { "mod:torso_lean", "Inclinazione Busto",  MiMOLookAndFeel::crayonSage,   false, "(verso manopola)" }
        };

        NodeOutputGroup armDx;
        armDx.id = "body_arm_dx";
        armDx.name = "Braccio Destro (DX)";
        armDx.isExpanded = true;
        armDx.items = {
            { "mod:arm_dx_x",     "Polso DX Orizz. X",   MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:arm_dx_y",     "Polso DX Altezza Y",  MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:elbow_dx_x",   "Gomito DX X",         MiMOLookAndFeel::crayonSage,  false, "(verso manopola)" },
            { "mod:elbow_dx_y",   "Gomito DX Y",         MiMOLookAndFeel::crayonSage,  false, "(verso manopola)" },
            { "mod:arm_dx_bend",  "Piegamento Gomito DX",MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:arm_dx_raise", "Alzata Braccio DX",   MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" }
        };

        NodeOutputGroup armSx;
        armSx.id = "body_arm_sx";
        armSx.name = "Braccio Sinistro (SX)";
        armSx.isExpanded = false;
        armSx.items = {
            { "mod:arm_sx_x",     "Polso SX Orizz. X",   MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:arm_sx_y",     "Polso SX Altezza Y",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:elbow_sx_x",   "Gomito SX X",         MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:elbow_sx_y",   "Gomito SX Y",         MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:arm_sx_bend",  "Piegamento Gomito SX",MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:arm_sx_raise", "Alzata Braccio SX",   MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
        };

        NodeOutputGroup legDx;
        legDx.id = "body_leg_dx";
        legDx.name = "Gamba Destra (DX)";
        legDx.isExpanded = false;
        legDx.items = {
            { "mod:hip_dx_y",   "Anca DX Y",           MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:knee_dx_x",  "Ginocchio DX X",      MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:knee_dx_y",  "Ginocchio DX Y",      MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:ankle_dx_x", "Piede / Caviglia DX X",MiMOLookAndFeel::crayonMint, false, "(verso manopola)" },
            { "mod:ankle_dx_y", "Piede / Caviglia DX Y",MiMOLookAndFeel::crayonMint, false, "(verso manopola)" }
        };

        NodeOutputGroup legSx;
        legSx.id = "body_leg_sx";
        legSx.name = "Gamba Sinistra (SX)";
        legSx.isExpanded = false;
        legSx.items = {
            { "mod:hip_sx_y",   "Anca SX Y",           MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:knee_sx_x",  "Ginocchio SX X",      MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:knee_sx_y",  "Ginocchio SX Y",      MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:ankle_sx_x", "Piede / Caviglia SX X",MiMOLookAndFeel::crayonOchre,false, "(verso manopola)" },
            { "mod:ankle_sx_y", "Piede / Caviglia SX Y",MiMOLookAndFeel::crayonOchre,false, "(verso manopola)" }
        };

        return { core, armDx, armSx, legDx, legSx };
    }

    if (moduleId == "hw-gest-hands")
    {
        NodeOutputGroup dxG;
        dxG.id = "gh_dx";
        dxG.name = "Pose Mano Destra (DX)";
        dxG.isExpanded = true;
        dxG.items = {
            { "trigger:g_dx_fist",       "Pugno Chiuso DX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_open",       "Mano Aperta DX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_thumb_up",   "Pollice Su DX",     juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_thumb_down", "Pollice Giu' DX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_victory",    "Vittoria / Pace DX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_point",      "Indice Puntato DX", juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_gun",        "Pistola / L DX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_shaka",      "Shaka / Surf DX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_rock",       "Rock / Corna DX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_ok",         "OK / Anello DX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "mod:g_dx_conf",           "Presenza Mano DX",  MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" }
        };

        NodeOutputGroup sxG;
        sxG.id = "gh_sx";
        sxG.name = "Pose Mano Sinistra (SX)";
        sxG.isExpanded = false;
        sxG.items = {
            { "trigger:g_sx_fist",       "Pugno Chiuso SX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_open",       "Mano Aperta SX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_thumb_up",   "Pollice Su SX",     juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_thumb_down", "Pollice Giu' SX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_victory",    "Vittoria / Pace SX",juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_point",      "Indice Puntato SX", juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_gun",        "Pistola / L SX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_shaka",      "Shaka / Surf SX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_rock",       "Rock / Corna SX",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_ok",         "OK / Anello SX",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "mod:g_sx_conf",           "Presenza Mano SX",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
        };

        NodeOutputGroup dynG;
        dynG.id = "gh_dyn";
        dynG.name = "Colpi Aria, Swipe & Battimani";
        dynG.isExpanded = true;
        dynG.items = {
            { "trigger:g_dx_finger_snap", "Schiocco Dita DX",  juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_finger_snap", "Schiocco Dita SX",  juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_snap",        "Colpo Giu' Aria DX",juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_snap",        "Colpo Giu' Aria SX",juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_swipe",       "Swipe Rapido DX",   juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_swipe",       "Swipe Rapido SX",   juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_dx_wave",        "Saluto / Onda DX",  juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_sx_wave",        "Saluto / Onda SX",  juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_clap",           "Battimani DX+SX",   juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:g_hands_up_hold",  "Mani Alzate (Hold)",juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "mod:g_hands_speed",        "Velocita' Mani",    MiMOLookAndFeel::crayonOchre,false, "(verso manopola)" },
            { "mod:g_rub_energy",         "Sfregamento Mani",  MiMOLookAndFeel::crayonMint, false, "(verso manopola)" },
            { "mod:g_air_knob_dx",        "Air Knob DX",       MiMOLookAndFeel::crayonCyan, false, "(verso manopola)" },
            { "mod:g_air_knob_sx",        "Air Knob SX",       MiMOLookAndFeel::crayonPeach,false, "(verso manopola)" }
        };

        return { dxG, sxG, dynG };
    }

    if (moduleId == "hw-gest-face")
    {
        NodeOutputGroup eyesG;
        eyesG.id = "gf_eyes";
        eyesG.name = "Occhi & Sopracciglia";
        eyesG.isExpanded = true;
        eyesG.items = {
            { "trigger:gf_wink_dx",  "Occhiolino DX (Wink)", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_wink_sx",  "Occhiolino SX (Wink)", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_surprise", "Stupore (Occhi+Sopr.)",juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_frown",    "Corruccio / Focus",    juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        NodeOutputGroup mouthG;
        mouthG.id = "gf_mouth";
        mouthG.name = "Bocca & Espressioni";
        mouthG.isExpanded = true;
        mouthG.items = {
            { "trigger:gf_smile",   "Sorriso Deciso", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_mouth_o", "Bocca O / Pop",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_kiss",    "Bacio / Pucker", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gf_smirk",   "Smorfia Baffi",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        NodeOutputGroup headG;
        headG.id = "gf_head";
        headG.name = "Testa & Cenni";
        headG.isExpanded = false;
        headG.items = {
            { "mod:gf_head_tilt",  "Tilt Testa DX / SX", MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:gf_head_yaw",   "Rotazione Yaw DX/SX",MiMOLookAndFeel::crayonLilac, false, "(verso manopola)" },
            { "mod:gf_head_pitch", "Su / Giu' Testa",    MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "trigger:gf_nod",    "Cenno Si' (Nod)",    juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:gf_shake",  "Cenno No (Shake)",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" }
        };

        return { eyesG, mouthG, headG };
    }

    if (moduleId == "hw-gest-body")
    {
        NodeOutputGroup armsG;
        armsG.id = "gb_arms";
        armsG.name = "Braccia & Pose";
        armsG.isExpanded = true;
        armsG.items = {
            { "trigger:gb_arm_dx_up",    "Braccio DX Alzato",    juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gb_arm_sx_up",    "Braccio SX Alzato",    juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gb_arms_both_up", "Entrambe Braccia Su",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gb_tpose",        "T-Pose Braccia Aperte",juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        NodeOutputGroup torsoG;
        torsoG.id = "gb_torso";
        torsoG.name = "Busto, Salto & Energia";
        torsoG.isExpanded = true;
        torsoG.items = {
            { "mod:gb_lean_x",   "Piega Busto DX / SX", MiMOLookAndFeel::crayonMint,   false, "(verso manopola)" },
            { "mod:gb_energy",   "Energia Movimento",   MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
            { "trigger:gb_jump", "Salto / Stacco",      juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" },
            { "trigger:gb_squat","Squat / Abbassam.",   juce::Colour(0xFFFF7A18),      true,  "(verso TRIG strumento)" }
        };

        NodeOutputGroup legsG;
        legsG.id = "gb_legs";
        legsG.name = "Passi & Gambe DX / SX";
        legsG.isExpanded = false;
        legsG.items = {
            { "trigger:gb_step_dx", "Passo / Ginocchio DX", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
            { "trigger:gb_step_sx", "Passo / Ginocchio SX", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
        };

        return { armsG, torsoG, legsG };
    }

    if (moduleId == "hw-gest-social")
    {
        NodeOutputGroup handsTouchG;
        handsTouchG.id = "sc_hands";
        handsTouchG.name = "Contatti Mani (2+ Persone)";
        handsTouchG.isExpanded = true;
        handsTouchG.items = {
            { "trigger:sc_high_five",   "Batti il Cinque",    juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:sc_fist_bump",   "Pugno contro Pugno", juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:sc_hands_touch", "Tocco Mani",         juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "trigger:sc_handshake",   "Mani Unite (Hold)",  juce::Colour(0xFFFF7A18),    true,  "(verso TRIG strumento)" },
            { "mod:sc_hands_dist",      "Prossimita' Mani",   MiMOLookAndFeel::crayonCyan, false, "(verso manopola)" }
        };

        NodeOutputGroup bodyTouchG;
        bodyTouchG.id = "sc_bodies";
        bodyTouchG.name = "Contatti Corpo & Vicinanza";
        bodyTouchG.isExpanded = true;
        bodyTouchG.items = {
            { "trigger:sc_shoulder_tap", "Tocco Spalla",       juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:sc_head_pat",     "Tocco Testa",        juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:sc_hug_close",    "Abbraccio / Vicini", juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "mod:sc_people_dist",      "Vicinanza Corpi",    MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:sc_people_count",     "Numero Persone",     MiMOLookAndFeel::crayonMint,  false, "(verso manopola)" }
        };

        return { handsTouchG, bodyTouchG };
    }

    if (moduleId == "hw-crowd-space")
    {
        NodeOutputGroup crGlobalG;
        crGlobalG.id = "cr_global";
        crGlobalG.name = "Pubblico & Flusso Spaziale";
        crGlobalG.isExpanded = true;
        crGlobalG.items = {
            { "trigger:cr_surge",   "Surge / Salto Folla",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_wave_lr", "Onda Folla SX -> DX",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_wave_rl", "Onda Folla DX -> SX",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "mod:cr_energy",      "Energia Pubblico",     MiMOLookAndFeel::crayonOchre, false, "(verso manopola)" },
            { "mod:cr_density",     "Densita' / Affollam.", MiMOLookAndFeel::crayonMint,  false, "(verso manopola)" },
            { "mod:cr_flow_x",      "Flusso Orizz. X",      MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:cr_flow_y",      "Flusso Vert. Y",       MiMOLookAndFeel::crayonLilac, false, "(verso manopola)" },
            { "mod:cr_sync",        "Sincronia Collettiva", MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
        };

        NodeOutputGroup crZonesG;
        crZonesG.id = "cr_zones";
        crZonesG.name = "4 Zone Spaziali (Mostra / Palco)";
        crZonesG.isExpanded = true;
        crZonesG.items = {
            { "trigger:cr_z1_enter", "Ingresso Zona 1",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z2_enter", "Ingresso Zona 2",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z3_enter", "Ingresso Zona 3",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z4_enter", "Ingresso Zona 4",  juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z1_pulse", "Impulso Zona 1",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z2_pulse", "Impulso Zona 2",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z3_pulse", "Impulso Zona 3",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "trigger:cr_z4_pulse", "Impulso Zona 4",   juce::Colour(0xFFFF7A18),     true,  "(verso TRIG strumento)" },
            { "mod:cr_z1",           "Attivita' Zona 1", MiMOLookAndFeel::crayonCyan,  false, "(verso manopola)" },
            { "mod:cr_z2",           "Attivita' Zona 2", MiMOLookAndFeel::crayonMint,  false, "(verso manopola)" },
            { "mod:cr_z3",           "Attivita' Zona 3", MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
            { "mod:cr_z4",           "Attivita' Zona 4", MiMOLookAndFeel::crayonLilac, false, "(verso manopola)" }
        };

        return { crGlobalG, crZonesG };
    }

    // Default: "hw-eye" (Modulo Mani AI)
    NodeOutputGroup grpDxRoot;
    grpDxRoot.id = "eye_dx";
    grpDxRoot.name = "Mano Destra (DX)";
    grpDxRoot.isExpanded = true;

    NodeOutputGroup grpDxPalm;
    grpDxPalm.id = "eye_dx_palm";
    grpDxPalm.name = "Palmo 3D";
    grpDxPalm.parentGroup = "eye_dx";
    grpDxPalm.isExpanded = true;
    grpDxPalm.items = {
        { "mod:dx_x",    "Posizione Orizz. X",  MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
        { "mod:dx_y",    "Altezza Vert. Y",     MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
        { "mod:dx_z",    "Distanza / Prof. Z",  MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" },
        { "mod:dx_fist", "Apertura / Pugno",    MiMOLookAndFeel::crayonSage,   false, "(verso manopola)" },
        { "mod:dx_tilt", "Inclinazione Polso",  MiMOLookAndFeel::crayonPeach,  false, "(verso manopola)" }
    };

    NodeOutputGroup grpDxFingers;
    grpDxFingers.id = "eye_dx_fingers";
    grpDxFingers.name = "Dita & Falangi";
    grpDxFingers.parentGroup = "eye_dx";
    grpDxFingers.isExpanded = false;
    grpDxFingers.items = {
        { "mod:dx_thumb", "Chiusura Pollice",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
        { "mod:dx_idx",   "Chiusura Indice",   MiMOLookAndFeel::crayonCyan,   false, "(verso manopola)" },
        { "mod:dx_mid",   "Chiusura Medio",    MiMOLookAndFeel::crayonSage,   false, "(verso manopola)" },
        { "mod:dx_rng",   "Chiusura Anulare",  MiMOLookAndFeel::crayonOchre,  false, "(verso manopola)" },
        { "mod:dx_pky",   "Chiusura Mignolo",  MiMOLookAndFeel::crayonCherry, false, "(verso manopola)" }
    };

    NodeOutputGroup grpDxPinches;
    grpDxPinches.id = "eye_dx_pinches";
    grpDxPinches.name = "Trigger Pinch";
    grpDxPinches.parentGroup = "eye_dx";
    grpDxPinches.isExpanded = false;
    grpDxPinches.items = {
        { "trigger:dx_pinch_idx", "Pinch Indice",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:dx_pinch_mid", "Pinch Medio",   juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:dx_pinch_rng", "Pinch Anulare", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:dx_pinch_pky", "Pinch Mignolo", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
    };

    NodeOutputGroup grpSxRoot;
    grpSxRoot.id = "eye_sx";
    grpSxRoot.name = "Mano Sinistra (SX)";
    grpSxRoot.isExpanded = false;

    NodeOutputGroup grpSxPalm;
    grpSxPalm.id = "eye_sx_palm";
    grpSxPalm.name = "Palmo 3D";
    grpSxPalm.parentGroup = "eye_sx";
    grpSxPalm.isExpanded = true;
    grpSxPalm.items = {
        { "mod:sx_x",    "Posizione Orizz. X",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_y",    "Altezza Vert. Y",     MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_z",    "Distanza / Prof. Z",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_fist", "Apertura / Pugno",    MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_tilt", "Inclinazione Polso",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
    };

    NodeOutputGroup grpSxFingers;
    grpSxFingers.id = "eye_sx_fingers";
    grpSxFingers.name = "Dita & Falangi";
    grpSxFingers.parentGroup = "eye_sx";
    grpSxFingers.isExpanded = false;
    grpSxFingers.items = {
        { "mod:sx_thumb", "Chiusura Pollice",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_idx",   "Chiusura Indice",   MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_mid",   "Chiusura Medio",    MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_rng",   "Chiusura Anulare",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" },
        { "mod:sx_pky",   "Chiusura Mignolo",  MiMOLookAndFeel::crayonPeach, false, "(verso manopola)" }
    };

    NodeOutputGroup grpSxPinches;
    grpSxPinches.id = "eye_sx_pinches";
    grpSxPinches.name = "Trigger Pinch";
    grpSxPinches.parentGroup = "eye_sx";
    grpSxPinches.isExpanded = false;
    grpSxPinches.items = {
        { "trigger:sx_pinch_idx", "Pinch Indice",  juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:sx_pinch_mid", "Pinch Medio",   juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:sx_pinch_rng", "Pinch Anulare", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" },
        { "trigger:sx_pinch_pky", "Pinch Mignolo", juce::Colour(0xFFFF7A18), true, "(verso TRIG strumento)" }
    };

    return {
        grpDxRoot, grpDxPalm, grpDxFingers, grpDxPinches,
        grpSxRoot, grpSxPalm, grpSxFingers, grpSxPinches
    };
}

CanvasNode CanvasGraphEditor::createVisionModuleNode(const juce::String& rawId, juce::Point<float> pos)
{
    const juce::String moduleId = (rawId == "hw-webcam") ? juce::String("hw-eye") : rawId;
    CanvasNode n;
    n.id = moduleId;
    n.type = NodeType::HardwareModule;
    n.isIntegratedCamera = (moduleId == "hw-eye");
    n.pos = pos;
    n.targetPos = pos;
    n.size = { 255.0f, 380.0f };

    if (moduleId == "hw-brows")
    {
        n.label = "Modulo Sopracciglia";
        n.subtitle = "Alzata & Aggrott. DX / SX";
        n.portBadge = "V1";
        n.crayonColour = juce::Colour(0xFF0284C7);
    }
    else if (moduleId == "hw-eyes")
    {
        n.label = "Modulo Occhi";
        n.subtitle = "Blink, Aperture & Sguardo";
        n.portBadge = "V2";
        n.crayonColour = juce::Colour(0xFF0EA5E9);
    }
    else if (moduleId == "hw-smile")
    {
        n.label = "Modulo Sorriso";
        n.subtitle = "Sorriso, Larghezza & Bocca";
        n.portBadge = "V3";
        n.crayonColour = juce::Colour(0xFF38BDF8);
    }
    else if (moduleId == "hw-mustache")
    {
        n.label = "Modulo Baffi";
        n.subtitle = "Arriccio & Micro-Guizzi";
        n.portBadge = "V4";
        n.crayonColour = juce::Colour(0xFF06B6D4);
    }
    else if (moduleId == "hw-body")
    {
        n.label = "Modulo Corpo Intero";
        n.subtitle = "Arti DX/SX, Busto & Gambe";
        n.portBadge = "V5";
        n.crayonColour = juce::Colour(0xFF0891B2);
    }
    else if (moduleId == "hw-gest-hands")
    {
        n.label = "Gesture Mani";
        n.subtitle = "Categorie Pose DX/SX ON/OFF";
        n.portBadge = "G1";
        n.crayonColour = juce::Colour(0xFF2563EB);
    }
    else if (moduleId == "hw-gest-face")
    {
        n.label = "Gesture Volto & Testa";
        n.subtitle = "Occhi, Bocca, Cenni ON/OFF";
        n.portBadge = "G2";
        n.crayonColour = juce::Colour(0xFF3B82F6);
    }
    else if (moduleId == "hw-gest-body")
    {
        n.label = "Gesture Corpo";
        n.subtitle = "Pose, Salto, Passi ON/OFF";
        n.portBadge = "G3";
        n.crayonColour = juce::Colour(0xFF1D4ED8);
    }
    else if (moduleId == "hw-gest-social")
    {
        n.label = "Gesture Social";
        n.subtitle = "Tocco Multi-Persona ON/OFF";
        n.portBadge = "G4";
        n.crayonColour = juce::Colour(0xFF60A5FA);
    }
    else if (moduleId == "hw-crowd-space")
    {
        n.label = "Crowd & Spazio";
        n.subtitle = "Pubblico & Mostre (4 Zone)";
        n.portBadge = "C1";
        n.crayonColour = juce::Colour(0xFF14B8A6);
    }
    else
    {
        n.label = "Modulo Mani";
        n.subtitle = "Tracking Mani 3D DX / SX";
        n.portBadge = "P2";
        n.crayonColour = juce::Colour(0xFF0EA5E9);
    }

    n.outputGroups = buildVisionOutputGroups(moduleId);
    n.size.y = CanvasGeometry::getNodeCalculatedHeight(n);
    return n;
}

void CanvasGraphEditor::toggleVisionModuleInCanvas(MainComponent& comp, const juce::String& rawId)
{
    const juce::String targetId = (rawId == "hw-webcam") ? juce::String("hw-eye") : rawId;
    comp.camDropdownOpen = false;
    const bool wasAnyVision = comp.isCameraInCanvas();

    auto matchesTarget = [&targetId](const CanvasNode& n)
    {
        return (targetId == "hw-eye") ? n.isHandVisionNode() : (n.id == targetId);
    };

    const bool exists = std::any_of(comp.nodes.begin(), comp.nodes.end(), matchesTarget);
    if (exists)
    {
        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
            [&targetId](const CanvasCable& c) {
                auto matchStr = [&targetId](const juce::String& nid) {
                    return nid == targetId || (targetId == "hw-eye" && nid == "hw-webcam");
                };
                return matchStr(c.sourceNodeId) || matchStr(c.targetNodeId);
            }), comp.cables.end());
        comp.nodes.erase(std::remove_if(comp.nodes.begin(), comp.nodes.end(), matchesTarget), comp.nodes.end());
        if (comp.selectedNodeId == targetId || (targetId == "hw-eye" && comp.selectedNodeId == "hw-webcam"))
            comp.selectedNodeId.clear();
    }
    else
    {
        juce::Point<float> pos { 35.0f, 175.0f };
        int idxOffset = 0;
        if (targetId == "hw-brows") idxOffset = 1;
        else if (targetId == "hw-eyes") idxOffset = 2;
        else if (targetId == "hw-smile") idxOffset = 3;
        else if (targetId == "hw-mustache") idxOffset = 4;
        else if (targetId == "hw-body") idxOffset = 5;
        else if (targetId == "hw-gest-hands") idxOffset = 6;
        else if (targetId == "hw-gest-face") idxOffset = 7;
        else if (targetId == "hw-gest-body") idxOffset = 8;
        else if (targetId == "hw-gest-social") idxOffset = 9;
        else if (targetId == "hw-crowd-space") idxOffset = 10;

        pos = { 35.0f + static_cast<float>(idxOffset % 4) * 280.0f, 175.0f + static_cast<float>(idxOffset / 4) * 240.0f };
        for (int tries = 0; tries < 6; ++tries)
        {
            bool clash = false;
            for (const auto& existing : comp.nodes)
            {
                if (existing.pos.getDistanceFrom(pos) < 60.0f)
                {
                    clash = true;
                    break;
                }
            }
            if (!clash)
                break;
            pos.y += 65.0f;
            pos.x += 25.0f;
        }

        CanvasNode visionNode = createVisionModuleNode(targetId, pos);
        comp.nodes.push_back(visionNode);

        if (targetId == "hw-eye")
        {
            const bool p2Used = std::any_of(comp.cables.begin(), comp.cables.end(),
                [](const CanvasCable& c) { return c.targetNodeId == "rockpi" && c.targetPinId == "audio:p2"; });
            if (!p2Used)
                comp.cables.push_back({ "c-eye-pi", "hw-eye", "audio:out", "rockpi", "audio:p2", false, MiMOLookAndFeel::fountainInk, {} });
            comp.syncEyeNodeOutputsWithDetailSettings();
        }
    }

    const bool nowAnyVision = comp.isCameraInCanvas();
    if (!wasAnyVision && nowAnyVision)
        comp.startRealCamera();
    else if (wasAnyVision && !nowAnyVision)
        comp.stopRealCamera();

    comp.syncVisionConfig();
    comp.updateHardwareDeviceStates();
    CanvasLayoutSolver::resolveOverlapsSmoothly(comp);
    comp.syncAudioRoutes();
    comp.repaint();
}

void CanvasGraphEditor::toggleCameraInCanvas(MainComponent& comp)
{
    toggleVisionModuleInCanvas(comp, "hw-eye");
}

void CanvasGraphEditor::insertEffectOnCable(MainComponent& comp, const CatalogItem& fx, const juce::String& cableId, juce::Point<float> worldPos)
{
    juce::ignoreUnused(worldPos);
    CanvasCable orig;
    bool foundCable = false;
    for (auto it = comp.cables.begin(); it != comp.cables.end(); ++it)
    {
        if (it->id == cableId)
        {
            orig = *it;
            comp.cables.erase(it);
            foundCable = true;
            break;
        }
    }

    if (!foundCable)
        return;

    CanvasNode* sourceNode = nullptr;
    CanvasNode* targetNode = nullptr;
    for (auto& n : comp.nodes)
    {
        if (n.id == orig.sourceNodeId) sourceNode = &n;
        if (n.id == orig.targetNodeId) targetNode = &n;
    }

    if (sourceNode == nullptr || targetNode == nullptr)
        return;

    juce::Point<float> rockPiPos { -145.0f, -150.0f };
    juce::Point<float> rockPiSize { 290.0f, 260.0f };
    for (const auto& n : comp.nodes)
    {
        if (n.id == "rockpi")
        {
            rockPiPos = n.pos;
            rockPiSize = n.size;
            break;
        }
    }

    bool isVerticalCable = false;
    if (orig.targetPinId.startsWith("audio:p") && orig.targetNodeId == "rockpi")
    {
        isVerticalCable = true;
    }
    else if ((sourceNode->type == NodeType::HardwareModule && orig.sourcePinId == "audio:out") ||
             (sourceNode->type == NodeType::NestedEffect && sourceNode->isVerticalFlow && targetNode->type != NodeType::InstrumentNode))
    {
        isVerticalCable = true;
    }
    else
    {
        const auto p1 = comp.getPinWorldPos(orig.sourceNodeId, orig.sourcePinId);
        const auto p2 = comp.getPinWorldPos(orig.targetNodeId, orig.targetPinId);
        if (std::abs(p2.y - p1.y) > std::abs(p2.x - p1.x) * 1.1f && (p1.y > rockPiPos.y || p2.y > rockPiPos.y))
            isVerticalCable = true;
    }

    juce::Point<float> insertPos;

    juce::String createdNodeId;
    if (isVerticalCable)
    {
        const float effectHeight = 165.0f;
        const float spacingY = 45.0f;
        const float shiftAmountY = effectHeight + spacingY;

        insertPos.x = sourceNode->pos.x;
        if (targetNode->id == "rockpi")
            insertPos.y = (rockPiPos.y + rockPiSize.y) + 40.0f;
        else
            insertPos.y = targetNode->pos.y + targetNode->size.y + 40.0f;

        for (auto& n : comp.nodes)
        {
            if (n.id == "rockpi")
                continue;

            if (std::abs(n.pos.x - sourceNode->pos.x) < 120.0f && n.pos.y >= insertPos.y - 10.0f)
            {
                n.targetPos.y = n.pos.y + shiftAmountY;
                n.isAnimatingPos = true;
            }
        }

        CanvasNode newNode = CanvasGraphHelper::createFxNodeFromCatalog(fx, insertPos, comp.fxCounter++, true);
        newNode.targetPos = insertPos;
        newNode.isAnimatingPos = false;
        createdNodeId = newNode.id;
        comp.nodes.push_back(newNode);

        comp.cables.push_back({ "c-" + newNode.id + "-in",  orig.sourceNodeId, orig.sourcePinId, newNode.id, "audio:in", false, MiMOLookAndFeel::fountainInk, {} });
        comp.cables.push_back({ "c-" + newNode.id + "-out", newNode.id, "audio:out", orig.targetNodeId, orig.targetPinId, false, newNode.crayonColour, {} });
    }
    else
    {
        const float spacing = 50.0f;
        const float effectWidth = 260.0f;
        const float shiftAmount = effectWidth + spacing;

        const bool isLeftSide = (targetNode->id == "rockpi" || (sourceNode->pos.x < rockPiPos.x && targetNode->pos.x <= rockPiPos.x));

        if (isLeftSide)
        {
            insertPos.x = targetNode->pos.x - spacing - effectWidth;
            insertPos.y = sourceNode->pos.y + (sourceNode->size.y - 165.0f) * 0.5f;

            for (auto& n : comp.nodes)
            {
                if (n.id == "rockpi" || n.pos.x >= rockPiPos.x)
                    continue;

                if (n.pos.x <= sourceNode->pos.x + 10.0f)
                {
                    n.targetPos.x = n.pos.x - shiftAmount;
                    n.isAnimatingPos = true;
                }
            }
        }
        else
        {
            if (sourceNode->id == "rockpi")
            {
                insertPos.x = sourceNode->pos.x + sourceNode->size.x + spacing;
                insertPos.y = -95.0f;
            }
            else
            {
                insertPos.x = sourceNode->pos.x + sourceNode->size.x + spacing;
                insertPos.y = sourceNode->pos.y;
            }

            for (auto& n : comp.nodes)
            {
                if (n.id == "rockpi" || n.pos.x <= rockPiPos.x)
                    continue;

                if (n.pos.x >= targetNode->pos.x - 10.0f)
                {
                    n.targetPos.x = n.pos.x + shiftAmount;
                    n.isAnimatingPos = true;
                }
            }
        }

        CanvasNode newNode = CanvasGraphHelper::createFxNodeFromCatalog(fx, insertPos, comp.fxCounter++, false);
        newNode.targetPos = insertPos;
        newNode.isAnimatingPos = false;
        createdNodeId = newNode.id;
        comp.nodes.push_back(newNode);

        comp.cables.push_back({ "c-" + newNode.id + "-in",  orig.sourceNodeId, orig.sourcePinId, newNode.id, "audio:in", false, MiMOLookAndFeel::fountainInk, {} });
        comp.cables.push_back({ "c-" + newNode.id + "-out", newNode.id, "audio:out", orig.targetNodeId, orig.targetPinId, false, newNode.crayonColour, {} });
    }

    if (createdNodeId.isNotEmpty())
        comp.selectSingleNode(createdNodeId);
    comp.pushUndoSnapshot();
    comp.syncAudioRoutes();
    comp.startTimerHz(60);
    comp.repaint();
}

void CanvasGraphEditor::deleteNode(MainComponent& comp, const juce::String& nodeId)
{
    if (nodeId.isEmpty() || nodeId == "rockpi" || nodeId == "master")
        return;

    auto it = std::find_if(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) { return n.id == nodeId; });
    if (it == comp.nodes.end())
        return;

    const auto nodeToDelete = *it;

    if (nodeToDelete.id == "hw-drum")
    {
        toggleDrumInCanvas(comp);
        if (comp.selectedNodeId == nodeId)
            comp.selectedNodeId.clear();
        comp.syncAudioRoutes();
        comp.repaint();
        return;
    }
    if (nodeToDelete.isIntegratedMic || nodeToDelete.id == "hw-mic")
    {
        toggleMicInCanvas(comp);
        if (comp.selectedNodeId == nodeId)
            comp.selectedNodeId.clear();
        comp.syncAudioRoutes();
        comp.repaint();
        return;
    }
    if (nodeToDelete.isAnyVisionNode())
    {
        toggleVisionModuleInCanvas(comp, nodeToDelete.id);
        if (comp.selectedNodeId == nodeId)
            comp.selectedNodeId.clear();
        comp.syncAudioRoutes();
        comp.repaint();
        return;
    }

    if (nodeToDelete.type == NodeType::NestedEffect)
    {
        juce::String prevSourceNode, prevSourcePin;
        juce::String nextTargetNode, nextTargetPin;

        for (const auto& c : comp.cables)
        {
            if (!c.isModulation)
            {
                if (c.targetNodeId == nodeId && c.targetPinId == "audio:in")
                {
                    prevSourceNode = c.sourceNodeId;
                    prevSourcePin = c.sourcePinId;
                }
                else if (c.sourceNodeId == nodeId && c.sourcePinId == "audio:out")
                {
                    nextTargetNode = c.targetNodeId;
                    nextTargetPin = c.targetPinId;
                }
            }
        }

        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
            [&](const CanvasCable& c) { return c.sourceNodeId == nodeId || c.targetNodeId == nodeId; }),
            comp.cables.end());

        if (prevSourceNode.isNotEmpty() && nextTargetNode.isNotEmpty())
        {
            juce::Colour prevColour = MiMOLookAndFeel::fountainInk;
            for (const auto& n : comp.nodes)
            {
                if (n.id == prevSourceNode && (n.type == NodeType::NestedEffect || n.type == NodeType::InstrumentNode))
                {
                    prevColour = n.crayonColour;
                    break;
                }
            }

            comp.cables.push_back({
                "c-bypass-" + juce::String(juce::Time::getMillisecondCounter()),
                prevSourceNode, prevSourcePin,
                nextTargetNode, nextTargetPin,
                false, prevColour, {}
            });
        }

        // Ripple Delete: richiudi lo spazio vuoto riavvicinando i nodi a valle
        if (nodeToDelete.isVerticalFlow)
        {
            const float shiftAmountY = nodeToDelete.size.y + 40.0f;
            for (auto& n : comp.nodes)
            {
                if (n.id != "rockpi" && n.id != nodeId && n.pos.y > nodeToDelete.pos.y)
                {
                    n.targetPos.y = n.pos.y - shiftAmountY;
                    n.isAnimatingPos = true;
                }
            }
        }
        else
        {
            const float shiftAmountX = nodeToDelete.size.x + 50.0f;
            for (auto& n : comp.nodes)
            {
                if (n.id != "rockpi" && n.id != nodeId && n.pos.x > nodeToDelete.pos.x)
                {
                    n.targetPos.x = n.pos.x - shiftAmountX;
                    n.isAnimatingPos = true;
                }
            }
        }
        comp.startTimerHz(60);
    }
    else
    {
        comp.cables.erase(std::remove_if(comp.cables.begin(), comp.cables.end(),
            [&](const CanvasCable& c) { return c.sourceNodeId == nodeId || c.targetNodeId == nodeId; }),
            comp.cables.end());
    }

    TrackCardGroupUi::removeNodeFromAllGroups(comp, nodeId);

    comp.nodes.erase(std::remove_if(comp.nodes.begin(), comp.nodes.end(),
        [&](const CanvasNode& n) { return n.id == nodeId; }),
        comp.nodes.end());

    if (comp.selectedNodeId == nodeId)
        comp.selectedNodeId.clear();

    CanvasLayoutSolver::resolveOverlapsSmoothly(comp);
    comp.syncAudioRoutes();
    comp.repaint();
}

void CanvasGraphEditor::deleteSelectedEffect(MainComponent& comp)
{
    if (comp.selectedNodeId.isNotEmpty())
        deleteNode(comp, comp.selectedNodeId);
}

void CanvasGraphEditor::assignInstrumentToHardware(MainComponent& comp, const juce::String& hwNodeId, const CatalogItem& item)
{
    CanvasNode* hwNode = nullptr;
    for (auto& n : comp.nodes)
        if (n.id == hwNodeId) { hwNode = &n; break; }
    if (hwNode == nullptr) return;

    comp.pushUndoSnapshot();

    // Trova tutti gli strumenti già collegati a questo modulo hardware
    std::vector<CanvasNode*> connectedInsts;
    for (auto& n : comp.nodes)
    {
        if (n.type == NodeType::InstrumentNode)
        {
            for (const auto& c : comp.cables)
            {
                if ((c.sourceNodeId == hwNodeId && c.targetNodeId == n.id) ||
                    (c.targetNodeId == hwNodeId && c.sourceNodeId == n.id))
                {
                    connectedInsts.push_back(&n);
                    break;
                }
            }
        }
    }

    // Posizionamento: accanto al modulo se è il primo, oppure impilato sotto al precedente
    const float spacingX = 45.0f;
    float targetX = hwNode->pos.x + hwNode->size.x + spacingX;
    float targetY = hwNode->pos.y;
    if (!connectedInsts.empty())
    {
        float maxBottomY = hwNode->pos.y;
        for (const auto* inst : connectedInsts)
        {
            targetX = inst->pos.x;
            maxBottomY = std::max(maxBottomY, inst->pos.y + inst->size.y);
        }
        targetY = maxBottomY + 18.0f;
    }
    const juce::Point<float> instPos { targetX, targetY };

    // Fai spazio ai nodi che si trovano a destra
    const float shiftWidth = 330.0f + spacingX;
    for (auto& n : comp.nodes)
    {
        if (n.id != hwNodeId && n.id != "rockpi" && n.pos.x >= instPos.x - 20.0f && std::abs(n.pos.y - targetY) < 160.0f)
        {
            n.targetPos.x = n.pos.x + shiftWidth;
            n.isAnimatingPos = true;
        }
    }

    // Istanzia lo strumento completo visibile ed editabile sul canvas
    auto instNode = CanvasGraphHelper::createInstrumentNodeFromCatalog(item, instPos, comp.fxCounter++);
    instNode.targetPos = instPos;
    instNode.isAnimatingPos = false;
    comp.nodes.push_back(instNode);

    // Assegna la presa corretta in base al numero di strumenti già collegati
    juce::String srcSocket = "inst:out";
    juce::String dstSocket = "inst:in";
    if (hwNode->id == "hw-eye" || hwNode->id == "hw-webcam" || hwNode->isIntegratedCamera ||
        hwNode->id == "hw-brows" || hwNode->id == "hw-eyes" ||
        hwNode->id == "hw-body" || hwNode->id == "hw-gest-hands")
    {
        if (connectedInsts.empty()) srcSocket = "inst:dx";
        else if (connectedInsts.size() == 1) srcSocket = "inst:sx";
        else srcSocket = "inst:out";
    }
    else if (hwNode->id == "hw-smile" || hwNode->id == "hw-mustache" ||
             hwNode->id == "hw-gest-face" || hwNode->id == "hw-gest-body" ||
             hwNode->id == "hw-gest-social" || hwNode->id == "hw-crowd-space")
    {
        srcSocket = "inst:out";
    }
    else if (hwNode->id == "hw-drum")
    {
        const int padIdx = (static_cast<int>(connectedInsts.size()) % 5) + 1;
        srcSocket = "trigger:piezo" + juce::String(padIdx);
        dstSocket = "trigger:in";
    }

    comp.cables.push_back({
        "c-trig-" + instNode.id,
        hwNode->id, srcSocket,
        instNode.id, dstSocket,
        false, dstSocket == "inst:in" ? MiMOLookAndFeel::crayonCherry : juce::Colour(0xFFFF7A18), {}, (dstSocket != "inst:in"), false
    });

    if (connectedInsts.empty())
    {
        if (hwNode->id == "hw-drum")
            comp.cables.push_back({ "c-vel-" + instNode.id, hwNode->id, "mod:vel", instNode.id, "param:direct.vol", true, MiMOLookAndFeel::crayonCherry, {} });
        else if (hwNode->isHandVisionNode())
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:dx_y", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonOchre, {} });
        else if (hwNode->id == "hw-brows")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:brow_dx_lift", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonOchre, {} });
        else if (hwNode->id == "hw-eyes")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:eye_dx_open", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonOchre, {} });
        else if (hwNode->id == "hw-smile")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:smile_amount", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonOchre, {} });
        else if (hwNode->id == "hw-mustache")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:baffi_curl", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonOchre, {} });
        else if (hwNode->id == "hw-body")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:arm_dx_y", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonMint, {} });
        else if (hwNode->id == "hw-gest-hands")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:g_hands_speed", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonCyan, {} });
        else if (hwNode->id == "hw-gest-face")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:gf_head_tilt", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonLilac, {} });
        else if (hwNode->id == "hw-gest-body")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:gb_energy", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonSage, {} });
        else if (hwNode->id == "hw-gest-social")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:sc_hands_dist", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonPeach, {} });
        else if (hwNode->id == "hw-crowd-space")
            comp.cables.push_back({ "c-mod-" + instNode.id, hwNode->id, "mod:cr_energy", instNode.id, "param:direct.cutoff", true, MiMOLookAndFeel::crayonMint, {} });
    }

    hwNode->hasInstrument = true;
    hwNode->instrumentName = item.name;
    hwNode->instrumentEngine = item.engine;
    hwNode->crayonColour = item.colour;

    comp.selectSingleNode(instNode.id);
    comp.syncAudioRoutes();
    comp.startTimerHz(60);
    comp.repaint();
}

void CanvasGraphEditor::autoConnectEffectFromLibrary(MainComponent& comp, const CatalogItem& fx)
{
    comp.pushUndoSnapshot();

    CanvasNode* selNode = nullptr;
    if (comp.selectedNodeId.isNotEmpty())
    {
        for (auto& n : comp.nodes)
        {
            if (n.id == comp.selectedNodeId)
            {
                selNode = &n;
                break;
            }
        }
    }

    if (selNode == nullptr)
    {
        for (auto it = comp.nodes.rbegin(); it != comp.nodes.rend(); ++it)
        {
            if (it->type == NodeType::NestedEffect)
            {
                selNode = &(*it);
                break;
            }
        }
    }

    if (selNode != nullptr && selNode->type != NodeType::MasterOut && selNode->type != NodeType::InstrumentNode)
    {
        juce::String outgoingCableId;
        for (const auto& c : comp.cables)
        {
            if (!c.isModulation && !c.isTrigger && c.sourceNodeId == selNode->id && c.sourcePinId == "audio:out")
            {
                outgoingCableId = c.id;
                break;
            }
        }

        if (outgoingCableId.isNotEmpty())
        {
            insertEffectOnCable(comp, fx, outgoingCableId, selNode->pos + juce::Point<float>{ 150.0f, 0.0f });
            return;
        }
        else
        {
            const float spacing = 45.0f;
            const juce::Point<float> insertPos { selNode->pos.x + selNode->size.x + spacing, selNode->pos.y };

            for (auto& n : comp.nodes)
            {
                if (n.id != selNode->id && n.id != "rockpi" && n.pos.x >= insertPos.x - 20.0f)
                {
                    n.targetPos.x = n.pos.x + 280.0f;
                    n.isAnimatingPos = true;
                }
            }

            auto newNode = CanvasGraphHelper::createFxNodeFromCatalog(fx, insertPos, comp.fxCounter++, false);
            newNode.targetPos = insertPos;
            newNode.isAnimatingPos = false;
            comp.nodes.push_back(newNode);

            comp.cables.push_back({
                "c-" + newNode.id + "-in",
                selNode->id, "audio:out",
                newNode.id, "audio:in",
                false, selNode->crayonColour, {}
            });

            for (const auto& n : comp.nodes)
            {
                if (n.type == NodeType::MasterOut)
                {
                    comp.cables.push_back({
                        "c-" + newNode.id + "-out",
                        newNode.id, "audio:out",
                        n.id, "audio:in",
                        false, newNode.crayonColour, {}
                    });
                    break;
                }
            }

            comp.selectSingleNode(newNode.id);
            comp.syncAudioRoutes();
            comp.startTimerHz(60);
            comp.repaint();
            return;
        }
    }

    const float midX = static_cast<float>(comp.getWidth()) * 0.40f;
    const float midY = static_cast<float>(comp.getHeight()) * 0.45f;
    const auto worldPos = comp.screenToWorld({ midX, midY });
    auto newNode = CanvasGraphHelper::createFxNodeFromCatalog(fx, worldPos, comp.fxCounter++, false);
    comp.nodes.push_back(newNode);
    comp.selectSingleNode(newNode.id);
    comp.syncAudioRoutes();
    comp.repaint();
}

} // namespace mimo
