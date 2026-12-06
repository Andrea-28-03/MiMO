import os
import sys
import unittest

WORKER_DIR = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "mimo_hub_juce", "Resources", "mediapipe")
)
if WORKER_DIR not in sys.path:
    sys.path.insert(0, WORKER_DIR)

import mediapipe_worker as mw  # noqa: E402


def make_hand_lms(cx, cy, scale=0.14, pinch_index=False, edge_on=False):
    """Genera 21 landmark sintetici plausibili centrati attorno a (cx, cy)."""
    pts = [(cx, cy, 0.0) for _ in range(21)]
    pts[0] = (cx, cy + scale * 0.65, 0.0)   # wrist
    pts[1] = (cx - scale * 0.28, cy + scale * 0.45, 0.0)
    pts[2] = (cx - scale * 0.42, cy + scale * 0.22, 0.0)
    pts[3] = (cx - scale * 0.50, cy + scale * 0.05, 0.0)
    pts[4] = (cx - scale * 0.52, cy - scale * 0.12, 0.0)  # thumb tip

    knuckle_dx = 0.03 * scale if edge_on else scale * 0.30
    pts[5] = (cx - knuckle_dx, cy, 0.0)
    pts[6] = (cx - knuckle_dx, cy - scale * 0.30, 0.0)
    pts[7] = (cx - knuckle_dx, cy - scale * 0.55, 0.0)
    pts[8] = (cx - knuckle_dx, cy - scale * 0.78, 0.0)

    pts[9] = (cx, cy - scale * 0.02, 0.0)
    pts[10] = (cx, cy - scale * 0.35, 0.0)
    pts[11] = (cx, cy - scale * 0.62, 0.0)
    pts[12] = (cx, cy - scale * 0.85, 0.0)

    pts[13] = (cx + knuckle_dx * 0.5, cy, 0.0)
    pts[14] = (cx + knuckle_dx * 0.5, cy - scale * 0.30, 0.0)
    pts[15] = (cx + knuckle_dx * 0.5, cy - scale * 0.55, 0.0)
    pts[16] = (cx + knuckle_dx * 0.5, cy - scale * 0.75, 0.0)

    pts[17] = (cx + knuckle_dx, cy + scale * 0.05, 0.0)
    pts[18] = (cx + knuckle_dx, cy - scale * 0.22, 0.0)
    pts[19] = (cx + knuckle_dx, cy - scale * 0.44, 0.0)
    pts[20] = (cx + knuckle_dx, cy - scale * 0.62, 0.0)

    if pinch_index:
        pts[4] = (cx - scale * 0.10, cy - scale * 0.42, 0.0)
        pts[8] = (cx - scale * 0.09, cy - scale * 0.43, 0.0)

    return [mw._SimpleLM(mw.clamp(x, 0.0, 1.0), mw.clamp(y, 0.0, 1.0), z) for x, y, z in pts]


def make_det(cx, cy, native_side="Right", score=0.92, scale=0.14, pinch_index=False, edge_on=False):
    lms = make_hand_lms(cx, cy, scale=scale, pinch_index=pinch_index, edge_on=edge_on)
    return {
        "raw_lms": lms,
        "pos": (cx, cy),
        "native_side": native_side,
        "score": score,
    }


class TestHandTrackerV2(unittest.TestCase):
    def test_zero_swap_lock_on_midair_flip(self):
        tracker = mw.HandSlotTracker()
        t = 1.0
        # 5 frame stabili come Right
        for _ in range(5):
            t += 0.016
            out, _, _ = tracker.update([make_det(0.70, 0.50, "Right", 0.94)], 640, 480, 1.0, t)
            self.assertEqual(len(out), 1)
            self.assertEqual(out[0]["handedness"], "Right")

        # 25 frame in cui MediaPipe ribalta chiralita' su Left con score alto (es. rotazione dorso/pugno)
        for i in range(25):
            t += 0.016
            x = 0.70 - i * 0.008  # attraversa anche il centro
            out, _, _ = tracker.update([make_det(x, 0.50, "Left", 0.95)], 640, 480, 1.0, t)
            self.assertEqual(len(out), 1)
            self.assertEqual(out[0]["handedness"], "Right")

    def test_crossover_no_swap(self):
        tracker = mw.HandSlotTracker()
        t = 2.0
        # Right parte da x=0.78 e va verso sinistra; Left parte da x=0.22 e va verso destra
        for step in range(8):
            t += 0.016
            rx = 0.78 - step * 0.03
            lx = 0.22 + step * 0.03
            out, _, _ = tracker.update(
                [make_det(rx, 0.50, "Right", 0.92), make_det(lx, 0.50, "Left", 0.92)],
                640, 480, 1.0, t
            )
            self.assertEqual({h["handedness"] for h in out}, {"Right", "Left"})

        # Incrocio centrale: una mano occlusa per ~96ms (6 frame a 16ms) mentre la sinistra continua verso destra
        for step in range(6):
            t += 0.016
            lx = 0.46 + step * 0.03
            out, _, _ = tracker.update(
                [make_det(lx, 0.50, "Left", 0.88)],
                640, 480, 1.0, t
            )
            sides = {h["handedness"] for h in out}
            self.assertIn("Left", sides)
            self.assertIn("Right", sides)  # Ghost hold mantiene Right vivo

        # Separazione dopo incrocio: Right ora e' a sinistra (0.30), Left ora e' a destra (0.70)
        # Anche se MediaPipe e' confuso sulla chiralita', continuita' Kalman+velocita' deve mantenere gli slot
        t += 0.016
        out, _, _ = tracker.update(
            [make_det(0.30, 0.50, "Left", 0.70), make_det(0.70, 0.50, "Right", 0.70)],
            640, 480, 1.0, t
        )
        by_side = {h["handedness"]: h for h in out}
        self.assertLess(by_side["Right"]["palm"]["x"], 0.45)
        self.assertGreater(by_side["Left"]["palm"]["x"], 0.55)

    def test_ghost_hold_dt_preserves_track(self):
        tracker = mw.HandSlotTracker()
        t = 3.0
        for step in range(6):
            t += 0.016
            tracker.update([make_det(0.30 + step * 0.04, 0.50, "Left", 0.93)], 640, 480, 1.0, t)

        sl = tracker.slots["Left"]
        prev_x_filter_prev = sl.smoother.lm_filters[0][0].x_prev
        self.assertIsNotNone(prev_x_filter_prev)

        # La mano sparisce per 100ms (sotto max_ghost_hold_s=0.15s)
        t += 0.050
        out1, _, _ = tracker.update([], 640, 480, 1.0, t)
        self.assertEqual(len(out1), 1)
        self.assertEqual(out1[0]["handedness"], "Left")
        self.assertEqual(out1[0]["lost_frames"], 1)
        self.assertGreater(out1[0]["palm"]["x"], 0.50)  # Kalman predice avanzamento verso destra

        t += 0.050
        out2, _, _ = tracker.update([], 640, 480, 1.0, t)
        self.assertEqual(len(out2), 1)
        self.assertEqual(out2[0]["lost_frames"], 2)
        # Il filtro One-Euro NON deve essere stato resettato durante il ghost hold
        self.assertIsNotNone(sl.smoother.lm_filters[0][0].x_prev)

    def test_exit_memory_restores_side(self):
        tracker = mw.HandSlotTracker()
        t = 4.0
        # Mano Right vicino al bordo destro
        for _ in range(4):
            t += 0.016
            tracker.update([make_det(0.93, 0.50, "Right", 0.93)], 640, 480, 1.0, t)

        # Esce dallo schermo oltre la durata del ghost hold (0.25s)
        t += 0.25
        out, _, _ = tracker.update([], 640, 480, 1.0, t)
        self.assertEqual(len(out), 0)
        self.assertTrue(tracker.slots["Right"].exit_edge)

        # Rientra dopo 0.6s dallo stesso bordo destro con chiralita' incerta ('Left' e score basso)
        t += 0.60
        out, _, _ = tracker.update([make_det(0.91, 0.51, "Left", 0.55)], 640, 480, 1.0, t)
        self.assertEqual(len(out), 1)
        self.assertEqual(out[0]["handedness"], "Right")

    def test_edge_zone_guard_blocks_false_pinch(self):
        tracker = mw.HandSlotTracker()
        t = 5.0
        # Mano sul bordo sinistro (x=0.01) con pinch indice attivo geometricamente
        det = make_det(0.01, 0.50, "Left", 0.90, pinch_index=True)
        out, _, _ = tracker.update([det], 640, 480, 1.0, t)
        self.assertEqual(len(out), 1)
        self.assertTrue(out[0]["edge_guarded"])
        self.assertEqual(out[0]["pinch_active"], [False, False, False, False])

    def test_one_euro_lead_clamp(self):
        f = mw.OneEuroFilter(min_cutoff=4.0, beta=4.5)
        f(0.20, 0.00, lead_s=0.02, max_lead_delta=0.05)
        # Salto brusco da 0.20 a 0.90 in 10ms -> dx enorme, ma il lead deve restare clampato
        val_clamped = f(0.90, 0.01, lead_s=0.05, max_lead_delta=0.05)
        f2 = mw.OneEuroFilter(min_cutoff=4.0, beta=4.5)
        f2(0.20, 0.00, lead_s=0.0, max_lead_delta=0.05)
        val_nolead = f2(0.90, 0.01, lead_s=0.0, max_lead_delta=0.05)
        self.assertLessEqual(val_clamped - val_nolead, 0.0501)


if __name__ == "__main__":
    unittest.main()
