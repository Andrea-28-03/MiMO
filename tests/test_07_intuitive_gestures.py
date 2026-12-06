import os
import sys
import unittest

WORKER_DIR = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "mimo_hub_juce", "Resources", "mediapipe")
)
if WORKER_DIR not in sys.path:
    sys.path.insert(0, WORKER_DIR)

import mediapipe_worker as mw  # noqa: E402


def make_hand(side, px, py, scale=0.14, pinch0=False, fist=False, tm_dist=0.55, m_palm_d=1.6, ti_dist=0.65):
    """Costruisce un dizionario mano completo compatibile con GestureEngine.update."""
    lms = [[px, py, 0.0] for _ in range(21)]
    lms[0] = [px, py + scale * 0.5, 0.0]
    lms[4] = [px - scale * 0.3, py, 0.0]
    lms[8] = [px - scale * 0.3 + (ti_dist * scale / 1.33), py, 0.0]
    lms[12] = [px - scale * 0.3 + (tm_dist * scale / 1.33), py, 0.0]
    # Posiziona lms[12] rispetto a lms[0] per m_palm_d
    lms[12][1] = lms[0][1] - m_palm_d * scale
    lms[4][1] = lms[12][1]

    if fist:
        flex = [0.7, 0.9, 0.9, 0.9, 0.9]
        rad = [0.2, 0.0, 0.0, 0.0, 0.0]
    else:
        flex = [0.2, 0.1, 0.2, 0.7, 0.7]
        rad = [0.8, 0.9, 0.8, 0.2, 0.2]

    return {
        "handedness": side,
        "confidence": 0.95,
        "edge_guarded": False,
        "palm": {"x": px, "y": py, "z": 0.5},
        "hand_scale": scale,
        "aspect": 1.33,
        "finger_flex": flex,
        "rad_ext": rad,
        "pinches": [1.0 if pinch0 else 0.0, 0.0, 0.0, 0.0],
        "pinch_active": [pinch0, False, False, False],
        "landmarks": lms,
    }


class TestIntuitiveGesturesV412(unittest.TestCase):
    def test_finger_snap_two_phase_and_anti_fist(self):
        ge = mw.GestureEngine()
        t = 1.0
        # Pugno chiuso non deve armare o sparare finger snap
        for _ in range(4):
            t += 0.02
            h_fist = make_hand("Right", 0.65, 0.50, fist=True, tm_dist=0.18, m_palm_d=0.9)
            g = ge.update([h_fist], [h_fist], {"detected": False}, {"detected": False}, t)
            self.assertFalse(g["triggers"]["g_dx_finger_snap"])

        # Fase 1: Arm (pollice-medio compressi, indice libero)
        t += 0.03
        h_arm = make_hand("Right", 0.65, 0.50, fist=False, tm_dist=0.18, m_palm_d=1.55, ti_dist=0.65)
        g_arm = ge.update([h_arm], [h_arm], {"detected": False}, {"detected": False}, t)
        self.assertFalse(g_arm["triggers"]["g_dx_finger_snap"])

        # Fase 2: Release rapido con medio che colpisce verso il palmo
        t += 0.03
        h_rel = make_hand("Right", 0.65, 0.50, fist=False, tm_dist=0.55, m_palm_d=1.00, ti_dist=0.65)
        g_rel = ge.update([h_rel], [h_rel], {"detected": False}, {"detected": False}, t)
        self.assertTrue(g_rel["triggers"]["g_dx_finger_snap"])

    def test_clap_v2_velocity_and_anti_prayer(self):
        ge = mw.GestureEngine()
        t = 2.0
        # Mani appoggiate ferme vicine (preghiera): mai clap!
        for _ in range(8):
            t += 0.03
            hr = make_hand("Right", 0.53, 0.50)
            hl = make_hand("Left", 0.47, 0.50)
            g = ge.update([hr, hl], [hr, hl], {"detected": False}, {"detected": False}, t)
            self.assertFalse(g["triggers"]["g_clap"])

        # Vero battimani: parte largo -> chiusura veloce -> contatto con clap_vel dinamica
        ge.reset_hands()
        t += 0.05
        ge.update([make_hand("Right", 0.72, 0.50), make_hand("Left", 0.28, 0.50)], [], {"detected": False}, {"detected": False}, t)
        t += 0.03
        g_hit = ge.update([make_hand("Right", 0.53, 0.50), make_hand("Left", 0.47, 0.50)], [], {"detected": False}, {"detected": False}, t)
        self.assertTrue(g_hit["triggers"]["g_clap"])
        self.assertGreater(g_hit["clap_vel"], 0.60)

    def test_hands_rub_energy(self):
        ge = mw.GestureEngine()
        t = 3.0
        rub_vals = []
        # Sfregamento su/giu' a breve distanza
        for step in range(8):
            t += 0.03
            dy = 0.04 if (step % 2 == 0) else -0.04
            hr = make_hand("Right", 0.53, 0.50 + dy)
            hl = make_hand("Left", 0.47, 0.50 - dy)
            g = ge.update([hr, hl], [hr, hl], {"detected": False}, {"detected": False}, t)
            rub_vals.append(g["rub_energy"])
        self.assertGreater(max(rub_vals), 0.35)

    def test_air_knob_pinch_drag_no_release_jump(self):
        ge = mw.GestureEngine()
        t = 4.0
        # Pinch attivo a y=0.60, poi trascina su a y=0.45 -> knob sale sopra 0.75
        g1 = ge.update([make_hand("Right", 0.65, 0.60, pinch0=True)], [], {"detected": False}, {"detected": False}, t)
        self.assertAlmostEqual(g1["air_knob_dx"], 0.50, places=2)
        t += 0.03
        g2 = ge.update([make_hand("Right", 0.65, 0.45, pinch0=True)], [], {"detected": False}, {"detected": False}, t)
        val_after_drag = g2["air_knob_dx"]
        self.assertGreater(val_after_drag, 0.75)

        # Rilascio pinch e spostamento mano altrove -> valore rimane bloccato senza salti
        t += 0.03
        g3 = ge.update([make_hand("Right", 0.65, 0.85, pinch0=False)], [], {"detected": False}, {"detected": False}, t)
        self.assertAlmostEqual(g3["air_knob_dx"], val_after_drag, places=3)

    def test_hands_up_hold(self):
        ge = mw.GestureEngine()
        t = 5.0
        for _ in range(3):
            t += 0.03
            hr = make_hand("Right", 0.70, 0.20)
            hl = make_hand("Left", 0.30, 0.22)
            g = ge.update([hr, hl], [hr, hl], {"detected": False}, {"detected": False}, t)
        self.assertTrue(g["triggers"]["g_hands_up_hold"])


if __name__ == "__main__":
    unittest.main()
