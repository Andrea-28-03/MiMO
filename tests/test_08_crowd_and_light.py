import os
import sys
import unittest
import numpy as np

WORKER_DIR = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "mimo_hub_juce", "Resources", "mediapipe")
)
if WORKER_DIR not in sys.path:
    sys.path.insert(0, WORKER_DIR)

import mediapipe_worker as mw  # noqa: E402


class TestCrowdAndLightV412(unittest.TestCase):
    def test_light_bypass_in_good_light(self):
        lp = mw.AdaptiveLightPreprocessor()
        # Frame ben illuminato con buon contrasto (gradiente tra 60 e 190 -> mean ~125, std > 35)
        x = np.linspace(60, 190, 320, dtype=np.uint8)
        rgb = np.tile(x[None, :, None], (240, 1, 3))
        out, info = lp.process(rgb, auto_mode=True)
        self.assertFalse(info["boost"])
        self.assertEqual(info["status"], "OK")
        self.assertIs(out, rgb)  # Zero copy!

    def test_light_dark_boost_and_manual_sliders(self):
        lp = mw.AdaptiveLightPreprocessor()
        dark_rgb = np.full((240, 320, 3), 24, dtype=np.uint8)
        out_auto, info_auto = lp.process(dark_rgb, auto_mode=True)
        self.assertTrue(info_auto["boost"])
        self.assertGreater(float(np.mean(out_auto)), float(np.mean(dark_rgb)) * 1.5)

        out_man, info_man = lp.process(dark_rgb, auto_mode=False, gamma=1.9, clahe=0.5, denoise=0.2, sharpen=0.2, wb=0.3)
        self.assertTrue(info_man["boost"])
        self.assertEqual(info_man["status"], "Manuale")
        self.assertGreater(float(np.mean(out_man)), float(np.mean(dark_rgb)))

    def test_light_auto_strobe_slew_rate_stability(self):
        lp = mw.AdaptiveLightPreprocessor()
        # 5 frame normali per stabilizzare EMA su luce buona
        x = np.linspace(60, 190, 320, dtype=np.uint8)
        good_rgb = np.tile(x[None, :, None], (240, 1, 3))
        for _ in range(5):
            lp.process(good_rgb, auto_mode=True)
        # 1 singolo flash strobo tutto bianco non deve far scattare subito il boost
        flash_rgb = np.full((240, 320, 3), 252, dtype=np.uint8)
        _, info_flash = lp.process(flash_rgb, auto_mode=True)
        self.assertFalse(info_flash["boost"])

    def test_crowd_zone_enter_and_freeze(self):
        ce = mw.CrowdSpaceEngine()
        bg = np.full((270, 480, 3), 40, dtype=np.uint8)
        t = 1.0
        # Cattura stanza vuota
        out0 = ce.update(bg, t, sensitivity=0.7, exhibition_mode=True)
        self.assertLess(out0["cr_density"], 0.05)

        # Persona entra in Zona 1 (top-left: y < 135, x < 240) e si muove leggermente
        for step in range(4):
            t += 0.04
            frm = bg.copy()
            x0 = 40 + step * 18
            frm[25:125, x0:x0 + 80] = 210
            out = ce.update(frm, t, sensitivity=0.75, exhibition_mode=True)
        self.assertGreater(out["cr_zones"][0], 0.30)
        self.assertTrue(out["triggers"]["cr_z1_enter"])
        self.assertLess(out["cr_zones"][3], 0.10)

        # Freeze / Hold mantiene i valori anche se la persona esce
        t += 0.04
        out_frozen = ce.update(bg, t, sensitivity=0.75, exhibition_mode=True, freeze_hold=True)
        self.assertAlmostEqual(out_frozen["cr_zones"][0], out["cr_zones"][0], places=3)
        self.assertFalse(out_frozen["triggers"]["cr_surge"])

    def test_crowd_wave_lr_and_strobe_guard(self):
        ce = mw.CrowdSpaceEngine()
        bg = np.full((270, 480, 3), 35, dtype=np.uint8)
        t = 2.0
        ce.update(bg, t, sensitivity=0.7)

        # Un gruppo di persone (blob sfumato realistico) si sposta da sinistra verso destra (onda LR)
        yy, xx = np.mgrid[0:270, 0:480]
        wave_fired = False
        for step in range(10):
            t += 0.03
            cx = 90 + step * 24
            blob = 175.0 * np.exp(-((xx - cx) ** 2) / (2.0 * 32.0 ** 2) - ((yy - 135) ** 2) / (2.0 * 65.0 ** 2))
            frm = np.clip(35.0 + blob, 0.0, 255.0).astype(np.uint8)
            frm = np.repeat(frm[:, :, None], 3, axis=2)
            out = ce.update(frm, t, sensitivity=0.8)
            if out["triggers"]["cr_wave_lr"] or out["cr_flow_x"] > 0.60:
                wave_fired = True
        self.assertTrue(wave_fired)

        # Flash strobo globale improvviso (tutta l'immagine passa a 240): strobe guard blocca cr_surge!
        t += 0.03
        strobe_frm = np.full((270, 480, 3), 240, dtype=np.uint8)
        out_strobe = ce.update(strobe_frm, t, sensitivity=0.8)
        self.assertFalse(out_strobe["triggers"]["cr_surge"])


if __name__ == "__main__":
    unittest.main()
