import os
import sys
import types
import unittest

WORKER_DIR = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "mimo_hub_juce", "Resources", "mediapipe")
)
if WORKER_DIR not in sys.path:
    sys.path.insert(0, WORKER_DIR)

import mediapipe_worker as mw  # noqa: E402


class _BS:
    def __init__(self, name, score):
        self.category_name = name
        self.score = score


class _PoseLM:
    def __init__(self, x, y, z=0.0, visibility=0.95):
        self.x = x
        self.y = y
        self.z = z
        self.visibility = visibility


def make_face_res(nose_x=0.50, blink_l=0.0, blink_r=0.0, smile=0.0):
    lms = [mw._SimpleLM(0.50, 0.50, 0.0) for _ in range(478)]
    lms[33] = mw._SimpleLM(0.42, 0.42, 0.0)   # right eye outer
    lms[263] = mw._SimpleLM(0.58, 0.42, 0.0)  # left eye outer
    lms[1] = mw._SimpleLM(nose_x, 0.48, 0.0)  # nose tip
    lms[10] = mw._SimpleLM(0.50, 0.28, 0.0)
    lms[152] = mw._SimpleLM(0.50, 0.68, 0.0)
    lms[61] = mw._SimpleLM(0.45, 0.58, 0.0)
    lms[291] = mw._SimpleLM(0.55, 0.58, 0.0)
    lms[2] = mw._SimpleLM(nose_x, 0.52, 0.0)

    bs = [
        _BS("eyeBlinkLeft", blink_l),
        _BS("eyeBlinkRight", blink_r),
        _BS("mouthSmileLeft", smile),
        _BS("mouthSmileRight", smile),
    ]
    return types.SimpleNamespace(face_landmarks=[lms], face_blendshapes=[bs])


def make_pose_33(center_x=0.50, hip_y=0.65, hip_vis=0.95, wrist_dx=(0.65, 0.50), wrist_sx=(0.35, 0.50)):
    lms = [_PoseLM(center_x, 0.50, 0.0, 0.95) for _ in range(33)]
    lms[0] = _PoseLM(center_x, 0.28, 0.0, 0.95)
    lms[7] = _PoseLM(center_x - 0.05, 0.28, 0.0, 0.90)
    lms[8] = _PoseLM(center_x + 0.05, 0.28, 0.0, 0.90)
    lms[11] = _PoseLM(center_x - 0.08, 0.38, 0.0, 0.95)
    lms[12] = _PoseLM(center_x + 0.08, 0.38, 0.0, 0.95)
    lms[13] = _PoseLM(center_x - 0.12, 0.46, 0.0, 0.95)
    lms[14] = _PoseLM(center_x + 0.12, 0.46, 0.0, 0.95)
    lms[15] = _PoseLM(wrist_dx[0], wrist_dx[1], 0.0, 0.95)
    lms[16] = _PoseLM(wrist_sx[0], wrist_sx[1], 0.0, 0.95)
    lms[23] = _PoseLM(center_x - 0.06, hip_y, 0.0, hip_vis)
    lms[24] = _PoseLM(center_x + 0.06, hip_y, 0.0, hip_vis)
    lms[25] = _PoseLM(center_x - 0.07, hip_y + 0.16, 0.0, hip_vis)
    lms[26] = _PoseLM(center_x + 0.07, hip_y + 0.16, 0.0, hip_vis)
    lms[27] = _PoseLM(center_x - 0.07, hip_y + 0.30, 0.0, hip_vis)
    lms[28] = _PoseLM(center_x + 0.07, hip_y + 0.30, 0.0, hip_vis)
    return lms


def make_hand_dict(cx, cy, open_palm=True):
    return {
        "handedness": "Right",
        "confidence": 0.95,
        "palm": {"x": cx, "y": cy, "z": 0.5},
        "hand_scale": 0.14,
        "aspect": 1.33,
        "finger_flex": [0.0, 0.0, 0.0, 0.0, 0.0] if open_palm else [0.8, 0.9, 0.9, 0.9, 0.9],
        "rad_ext": [1.0, 1.0, 1.0, 1.0, 1.0] if open_palm else [0.0, 0.0, 0.0, 0.0, 0.0],
        "pinches": [0.0, 0.0, 0.0, 0.0],
        "landmarks": [[cx, cy, 0.0] for _ in range(21)],
    }


class TestVisionModulesV2(unittest.TestCase):
    def test_face_ghost_hold_prevents_reset(self):
        fs = mw.FaceSmootherState()
        t = 1.0
        for _ in range(4):
            t += 0.02
            out = mw.extract_face_metrics(make_face_res(smile=0.7), True, False, t, fs)
            self.assertTrue(out["detected"])

        # Volto sparisce per 80ms (< 150ms): Ghost Hold attivo, filtri NON resettati
        t += 0.08
        held = mw.extract_face_metrics(None, True, False, t, fs)
        self.assertTrue(held["detected"])
        self.assertEqual(held["lost_frames"], 1)
        self.assertIsNotNone(fs.filters["smile_amount"].x_prev)
        self.assertFalse(any(held["triggers"].values()))

        # Oltre 150ms -> reset completo
        t += 0.12
        gone = mw.extract_face_metrics(None, True, False, t, fs)
        self.assertFalse(gone["detected"])
        self.assertIsNone(fs.filters["smile_amount"].x_prev)

    def test_face_yaw_guard_blocks_false_wink(self):
        fs = mw.FaceSmootherState()
        ge = mw.GestureEngine()
        t = 2.0
        # Testa girata molto di lato (nose_x=0.45 -> head_yaw lontano da 0.5) con falso blink occluso
        for _ in range(6):
            t += 0.016
            face_out = mw.extract_face_metrics(make_face_res(nose_x=0.44, blink_l=0.85, blink_r=0.0), True, False, t, fs)
            gest = ge.update([], [], face_out, {"detected": False}, t)
            self.assertFalse(gest["triggers"]["gf_wink_dx"])
            self.assertFalse(gest["triggers"]["gf_wink_sx"])

    def test_face_shake_requires_sign_reversal(self):
        ge = mw.GestureEngine()
        t = 3.0
        # Movimento continuo in una sola direzione (guarda a destra): NON deve scattare gf_shake
        for step in range(8):
            t += 0.02
            yaw = 0.50 + step * 0.035
            face_out = {
                "detected": True,
                "eyes": {},
                "brows": {},
                "smile": {},
                "mustache": {},
                "head": {"tilt": 0.5, "yaw": yaw, "pitch": 0.5, "pucker": 0.0},
            }
            gest = ge.update([], [], face_out, {"detected": False}, t)
            self.assertFalse(gest["triggers"]["gf_shake"])

        # Oscillazione avanti-indietro (vero shake) -> deve scattare gf_shake
        fired = False
        for yaw in (0.78, 0.68, 0.52, 0.65, 0.78, 0.55):
            t += 0.02
            face_out = {
                "detected": True,
                "eyes": {},
                "brows": {},
                "smile": {},
                "mustache": {},
                "head": {"tilt": 0.5, "yaw": yaw, "pitch": 0.5, "pucker": 0.0},
            }
            gest = ge.update([], [], face_out, {"detected": False}, t)
            if gest["triggers"]["gf_shake"]:
                fired = True
        self.assertTrue(fired)

    def test_pose_primary_person_lock_no_swap(self):
        ps = mw.PoseSmootherState()
        t = 4.0
        p1 = make_pose_33(center_x=0.30)
        p2 = make_pose_33(center_x=0.75)
        for _ in range(4):
            t += 0.02
            out = mw.extract_pose_metrics(types.SimpleNamespace(pose_landmarks=[p1, p2]), True, False, 640, 480, t, ps)
            self.assertLess(out["core"]["body_x"], 0.45)

        # MediaPipe inverte l'ordine nell'array [p2, p1]: la persona primaria deve restare p1 (x ~ 0.30)
        t += 0.02
        out_swapped = mw.extract_pose_metrics(types.SimpleNamespace(pose_landmarks=[p2, p1]), True, False, 640, 480, t, ps)
        self.assertLess(out_swapped["core"]["body_x"], 0.45)

    def test_pose_half_body_blocks_false_leg_triggers(self):
        ps = mw.PoseSmootherState()
        ge = mw.GestureEngine()
        t = 5.0
        # Inquadratura mezzo busto: fianchi/gambe invisibili (hip_vis=0.10) anche se hip_y scende
        for step in range(8):
            t += 0.02
            pose_res = types.SimpleNamespace(pose_landmarks=[make_pose_33(center_x=0.50, hip_y=0.60 + step * 0.04, hip_vis=0.10)])
            pose_out = mw.extract_pose_metrics(pose_res, True, False, 640, 480, t, ps)
            gest = ge.update([], [], {"detected": False}, pose_out, t)
            self.assertFalse(gest["triggers"]["gb_squat"])
            self.assertFalse(gest["triggers"]["gb_step_dx"])
            self.assertFalse(gest["triggers"]["gb_step_sx"])

    def test_social_contact_velocity_gating(self):
        ge = mw.GestureEngine()
        t = 6.0
        p1_j = [(0.3, 0.5, 0.9)] * 17
        p1_j[5] = (0.45, 0.5, 0.95)
        p2_j = [(0.7, 0.5, 0.9)] * 17
        p2_j[6] = (0.55, 0.5, 0.95)
        pose_out = {
            "detected": True,
            "aspect": 1.33,
            "torso_h": 0.25,
            "hip_vis": 0.9,
            "hip_mid_y": 0.65,
            "core": {"torso_lean": 0.5},
            "arm_dx": {"raise": 0.3, "vis": 0.9},
            "arm_sx": {"raise": 0.3, "vis": 0.9},
            "leg_dx": {"vis": 0.9, "knee_y": 0.2},
            "leg_sx": {"vis": 0.9, "knee_y": 0.2},
            "joints": p1_j,
            "all_poses": [
                {"pid": 0, "joints": p1_j, "torso_h": 0.25, "center": (0.3, 0.5)},
                {"pid": 1, "joints": p2_j, "torso_h": 0.25, "center": (0.7, 0.5)},
            ],
        }
        # Mani appoggiate vicine staticamente da subito (nessuna velocita' di avvicinamento): sc_hands_touch ok, ma NO sc_high_five
        for _ in range(5):
            t += 0.03
            h1 = make_hand_dict(0.49, 0.50, open_palm=True)
            h2 = make_hand_dict(0.51, 0.50, open_palm=True)
            gest = ge.update([], [h1, h2], {"detected": False}, pose_out, t)
        self.assertTrue(gest["triggers"]["sc_hands_touch"])
        self.assertFalse(gest["triggers"]["sc_high_five"])

        # Ora avvicinamento rapido da distante -> deve scattare sc_high_five
        ge.reset_social()
        t += 0.05
        ge.update([], [make_hand_dict(0.32, 0.50, True), make_hand_dict(0.68, 0.50, True)], {"detected": False}, pose_out, t)
        t += 0.03
        gest_hit = ge.update([], [make_hand_dict(0.49, 0.50, True), make_hand_dict(0.51, 0.50, True)], {"detected": False}, pose_out, t)
        self.assertTrue(gest_hit["triggers"]["sc_high_five"])


if __name__ == "__main__":
    unittest.main()
