import os
import sys
import time
import math
import json
import mmap
import socket
import struct
import ctypes
import types
import threading
from concurrent.futures import ThreadPoolExecutor
import cv2
import numpy as np
import requests
from requests.adapters import HTTPAdapter
import mediapipe as mp
from mediapipe.tasks import python
from mediapipe.tasks.python import vision

LOG_DIR = os.path.join(os.environ.get("LOCALAPPDATA", os.path.expanduser("~")), "MiMOHub")
os.makedirs(LOG_DIR, exist_ok=True)
LOG_FILE = os.path.join(LOG_DIR, "worker.log")

SHM_MAGIC = 0x4D494D32  # "MIM2"
SHM_HEADER_FMT = "<8I"
SHM_HEADER_SIZE = 32
SHM_MAX_BYTES = SHM_HEADER_SIZE + 1280 * 960 * 3

RES_SHM_MAGIC = 0x4D495253  # "MIRS"
RES_SHM_HEADER_FMT = "<4I"
RES_SHM_HEADER_SIZE = 16
RES_SHM_MAX_BYTES = 65536


def log_msg(msg):
    try:
        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(f"[{time.strftime('%H:%M:%S')}] {msg}\n")
    except Exception:
        pass


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else (hi if v > hi else v)


class NoDelayHTTPAdapter(HTTPAdapter):
    """Disabilita algoritmo Nagle / Delayed-ACK per ridurre latenza TCP localhost sotto <0.4ms."""

    def init_poolmanager(self, *args, **kwargs):
        kwargs["socket_options"] = [
            (socket.IPPROTO_TCP, socket.TCP_NODELAY, 1),
        ]
        return super().init_poolmanager(*args, **kwargs)


class Win32SharedFrameReader:
    """
    Lettura zero-copy dei frame RGB da Shared Memory Win32 + Event kernel.
    Elimina encode/decode JPEG e polling HTTP quando MiMO Hub e' sullo stesso host;
    se non disponibile (es. test standalone) ritorna None e usa HTTP /frame.jpg.
    """

    def __init__(self, port):
        self.port = int(port)
        self.enabled = (os.name == "nt")
        self._kernel32 = ctypes.windll.kernel32 if self.enabled else None
        self._shm = None
        self._evt = None
        self._last_probe_t = 0.0

    def _try_attach(self):
        if not self.enabled or self._shm is not None:
            return self._shm is not None
        now = time.perf_counter()
        if (now - self._last_probe_t) < 0.5:
            return False
        self._last_probe_t = now
        try:
            FILE_MAP_READ = 0x0004
            SYNCHRONIZE = 0x00100000
            h_map = self._kernel32.OpenFileMappingW(FILE_MAP_READ, False, f"MiMO_Vision_SHM_{self.port}")
            if not h_map:
                return False
            self._kernel32.CloseHandle(h_map)
            mm = mmap.mmap(-1, SHM_MAX_BYTES, tagname=f"MiMO_Vision_SHM_{self.port}", access=mmap.ACCESS_READ)
            magic = struct.unpack_from("<I", mm, 0)[0]
            if magic != SHM_MAGIC:
                mm.close()
                return False
            self._shm = mm
            h_evt = self._kernel32.OpenEventW(SYNCHRONIZE, False, f"MiMO_Vision_Evt_{self.port}")
            self._evt = h_evt if h_evt else None
            log_msg(f"SharedMemory frame bridge agganciato (MiMO_Vision_SHM_{self.port}).")
            return True
        except Exception as e:
            log_msg(f"Fallback HTTP (SHM non agganciata: {e})")
            self._shm = None
            return False

    def read_next_frame(self, last_seq, wait_ms=65):
        if not self._try_attach():
            return None
        try:
            seq1 = struct.unpack_from("<I", self._shm, 4)[0]
            if seq1 == last_seq or seq1 == 0:
                if self._evt:
                    self._kernel32.WaitForSingleObject(self._evt, wait_ms)
                else:
                    time.sleep(0.001)
                seq1 = struct.unpack_from("<I", self._shm, 4)[0]
                if seq1 == last_seq or seq1 == 0:
                    magic, seq, w, h, flags, pinch_x1000, _, _ = struct.unpack_from(SHM_HEADER_FMT, self._shm, 0)
                    return {"seq": seq, "has_new": False, "flags": flags, "pinch_sens": pinch_x1000 / 1000.0}

            magic, seq_a, w, h, flags, pinch_x1000, _, _ = struct.unpack_from(SHM_HEADER_FMT, self._shm, 0)
            if magic != SHM_MAGIC or w <= 0 or h <= 0 or w > 1280 or h > 960:
                return {"seq": last_seq, "has_new": False, "flags": flags, "pinch_sens": pinch_x1000 / 1000.0}

            nbytes = w * h * 3
            if SHM_HEADER_SIZE + nbytes > SHM_MAX_BYTES:
                return None

            rgb_copy = np.frombuffer(self._shm, dtype=np.uint8, count=nbytes, offset=SHM_HEADER_SIZE).copy()
            seq_b = struct.unpack_from("<I", self._shm, 4)[0]
            if seq_b != seq_a:
                rgb_copy = np.frombuffer(self._shm, dtype=np.uint8, count=nbytes, offset=SHM_HEADER_SIZE).copy()
                seq_a = struct.unpack_from("<I", self._shm, 4)[0]

            img = rgb_copy.reshape((h, w, 3))
            if (flags & 32) != 0:
                img = cv2.cvtColor(img, cv2.COLOR_BGR2RGB)
            return {
                "seq": seq_a,
                "has_new": True,
                "rgb": img,
                "w": w,
                "h": h,
                "flags": flags,
                "pinch_sens": pinch_x1000 / 1000.0,
            }
        except Exception:
            return None

    def close(self):
        try:
            if self._evt and self._kernel32:
                self._kernel32.CloseHandle(self._evt)
                self._evt = None
            if self._shm is not None:
                self._shm.close()
                self._shm = None
        except Exception:
            pass


class Win32SharedResultWriter:
    """
    Scrittura zero-HTTP dei risultati JSON/binari verso C++ via Shared Memory Win32 + Event kernel (<0.03ms).
    Elimina il roundtrip TCP HTTP POST /data sul percorso critico dei trigger audio;
    se non disponibile (es. test HTTP standalone) ritorna False e usa il fallback HTTP POST.
    """

    def __init__(self, port):
        self.port = int(port)
        self.enabled = (os.name == "nt")
        self._kernel32 = ctypes.windll.kernel32 if self.enabled else None
        self._shm = None
        self._evt = None
        self._seq = 0
        self._last_probe_t = 0.0

    def _try_attach(self):
        if not self.enabled or self._shm is not None:
            return self._shm is not None
        now = time.perf_counter()
        if (now - self._last_probe_t) < 0.5:
            return False
        self._last_probe_t = now
        try:
            FILE_MAP_WRITE = 0x0002
            EVENT_MODIFY_STATE = 0x0002
            h_map = self._kernel32.OpenFileMappingW(FILE_MAP_WRITE, False, f"MiMO_Vision_ResSHM_{self.port}")
            if not h_map:
                return False
            self._kernel32.CloseHandle(h_map)
            h_evt = self._kernel32.OpenEventW(EVENT_MODIFY_STATE, False, f"MiMO_Vision_ResEvt_{self.port}")
            if not h_evt:
                return False
            mm = mmap.mmap(-1, RES_SHM_MAX_BYTES, tagname=f"MiMO_Vision_ResSHM_{self.port}", access=mmap.ACCESS_WRITE)
            self._shm = mm
            self._evt = h_evt
            log_msg(f"SharedMemory result bridge agganciato (MiMO_Vision_ResSHM_{self.port}, zero-HTTP).")
            return True
        except Exception:
            self._shm = None
            self._evt = None
            return False

    def write_payload(self, payload):
        if not self._try_attach():
            return False
        try:
            payload["res_shm"] = True
            raw = json.dumps(payload, separators=(",", ":")).encode("utf-8")
            n = len(raw)
            slot_cap = (RES_SHM_MAX_BYTES // 2) - RES_SHM_HEADER_SIZE
            if n > slot_cap:
                return False
            self._seq = (self._seq + 1) & 0x7FFFFFFF
            if self._seq == 0:
                self._seq = 1
            slot_off = RES_SHM_HEADER_SIZE if (self._seq & 1) == 1 else (RES_SHM_MAX_BYTES // 2)
            self._shm.seek(slot_off)
            self._shm.write(raw)
            struct.pack_into(RES_SHM_HEADER_FMT, self._shm, 0, RES_SHM_MAGIC, self._seq, n, slot_off)
            self._kernel32.SetEvent(self._evt)
            return True
        except Exception:
            return False

    def close(self):
        try:
            if self._evt and self._kernel32:
                self._kernel32.CloseHandle(self._evt)
                self._evt = None
            if self._shm is not None:
                self._shm.close()
                self._shm = None
        except Exception:
            pass


class OneEuroFilter:
    """Filtro adattivo One-Euro tarato per latenza minima su gesti rapidi."""

    def __init__(self, min_cutoff=3.8, beta=4.0, d_cutoff=1.2):
        self.min_cutoff = float(min_cutoff)
        self.beta = float(beta)
        self.d_cutoff = float(d_cutoff)
        self.x_prev = None
        self.dx_prev = 0.0
        self.t_prev = None

    @staticmethod
    def _alpha(cutoff, dt):
        tau = 1.0 / (2.0 * math.pi * max(1e-4, cutoff))
        return 1.0 / (1.0 + tau / max(1e-4, dt))

    def reset(self, val=None):
        self.x_prev = val
        self.dx_prev = 0.0
        self.t_prev = None

    def __call__(self, x, t, lead_s=0.0):
        x = float(x)
        if self.x_prev is None or self.t_prev is None:
            self.x_prev = x
            self.dx_prev = 0.0
            self.t_prev = t
            return x
        dt = max(1e-3, min(0.25, t - self.t_prev))
        self.t_prev = t
        dx = (x - self.x_prev) / dt
        a_d = self._alpha(self.d_cutoff, dt)
        dx_hat = a_d * dx + (1.0 - a_d) * self.dx_prev
        self.dx_prev = dx_hat
        cutoff = self.min_cutoff + self.beta * abs(dx_hat)
        a = self._alpha(cutoff, dt)
        x_hat = a * x + (1.0 - a) * self.x_prev
        self.x_prev = x_hat
        if lead_s > 0.0 and abs(dx_hat) > 0.15:
            return x_hat + dx_hat * lead_s
        return x_hat


class HysteresisTrigger:
    """Trigger con isteresi (Schmitt trigger) ultra-reattivo e anti-rimbalzo."""

    def __init__(self, on_thresh=0.52, off_thresh=0.30, cooldown_s=0.065, invert=False):
        self.on_thresh = float(on_thresh)
        self.off_thresh = float(off_thresh)
        self.cooldown_s = float(cooldown_s)
        self.invert = invert
        self.state = False
        self.last_fire_t = 0.0

    def reset(self):
        self.state = False

    def update(self, val, t, on_scale=1.0, off_scale=1.0):
        on_t = self.on_thresh * on_scale
        off_t = self.off_thresh * off_scale
        if self.invert:
            if not self.state:
                if val <= on_t and (t - self.last_fire_t) >= self.cooldown_s:
                    self.state = True
                    self.last_fire_t = t
            else:
                if val >= off_t:
                    self.state = False
        else:
            if not self.state:
                if val >= on_t and (t - self.last_fire_t) >= self.cooldown_s:
                    self.state = True
                    self.last_fire_t = t
            else:
                if val <= off_t:
                    self.state = False
        return self.state


class HandSmootherState:
    """Filtri temporali rapidi e trigger persistenti per una singola mano (DX o SX)."""

    def __init__(self):
        self.lm_filters = [
            [OneEuroFilter(4.0, 4.5), OneEuroFilter(4.0, 4.5), OneEuroFilter(2.4, 2.0)]
            for _ in range(21)
        ]
        self.pinch_dist_filters = [OneEuroFilter(4.6, 5.5) for _ in range(4)]
        self.flex_filters = [OneEuroFilter(4.8, 5.0) for _ in range(5)]
        self.tilt_filter = OneEuroFilter(3.5, 3.0)
        self.fist_filter = OneEuroFilter(4.2, 4.0)
        self.pinch_triggers = [
            HysteresisTrigger(on_thresh=0.30, off_thresh=0.40, cooldown_s=0.055, invert=True),
            HysteresisTrigger(on_thresh=0.30, off_thresh=0.40, cooldown_s=0.055, invert=True),
            HysteresisTrigger(on_thresh=0.30, off_thresh=0.40, cooldown_s=0.055, invert=True),
            HysteresisTrigger(on_thresh=0.32, off_thresh=0.42, cooldown_s=0.055, invert=True),
        ]
        self.prev_pinch_dist = [0.6, 0.6, 0.6, 0.6]

    def reset_filters(self):
        for trio in self.lm_filters:
            for f in trio:
                f.reset()
        for f in self.pinch_dist_filters:
            f.reset()
        for f in self.flex_filters:
            f.reset()
        self.tilt_filter.reset()
        self.fist_filter.reset()
        for tr in self.pinch_triggers:
            tr.reset()
        self.prev_pinch_dist = [0.6, 0.6, 0.6, 0.6]


class HandSlot:
    def __init__(self, side):
        self.side = side
        self.active = False
        self.pos = (0.5, 0.5)
        self.vel = (0.0, 0.0)
        self.opp_votes = 0
        self.lost_frames = 0
        self.last_data = None
        self.smoother = HandSmootherState()

    def predicted_pos(self):
        return (
            clamp(self.pos[0] + self.vel[0] * 0.5, 0.0, 1.0),
            clamp(self.pos[1] + self.vel[1] * 0.5, 0.0, 1.0),
        )


def _pose_wrist_anchor(wrist_xy, pose_out):
    """Restituisce 'Right' o 'Left' se un polso Pose visibile ancora in modo univoco il polso della mano."""
    if not pose_out or not pose_out.get("detected"):
        return None
    joints = pose_out.get("joints")
    if not joints or len(joints) < 7:
        return None
    r_wri = joints[5]
    l_wri = joints[6]
    wx, wy = wrist_xy
    d_r = math.hypot(wx - r_wri[0], wy - r_wri[1]) if len(r_wri) >= 3 and r_wri[2] > 0.30 else 9.9
    d_l = math.hypot(wx - l_wri[0], wy - l_wri[1]) if len(l_wri) >= 3 and l_wri[2] > 0.30 else 9.9
    if d_r < 0.17 and (d_r + 0.04) < d_l:
        return "Right"
    if d_l < 0.17 and (d_l + 0.04) < d_r:
        return "Left"
    return None


class HandSlotTracker:
    """
    Tracciatore intelligente DX ('Right') / SX ('Left') per la coppia di mani principale:
    - Ancoraggio ai polsi Pose quando disponibili
    - Blocco di continuita' cinematica (anti-swap mid-air su rotazioni palmo/dorso)
    - Prior spaziale rispetto al centro testa/corpo all'ingresso di una mano incerta
    - Supporta anche >2 mani tramite extra_hands per interazioni multi-persona
    """

    def __init__(self):
        self.slots = {
            "Right": HandSlot("Right"),
            "Left": HandSlot("Left"),
        }
        self.max_blip_hold = 2

    def _assign_raw(self, raw_dets, pose_out=None, body_center_x=0.5, right_is_high_x=True):
        assigned = {}
        extra_dets = []
        if not raw_dets:
            return assigned, extra_dets

        for d in raw_dets:
            lms = d["raw_lms"]
            d["pose_side"] = _pose_wrist_anchor((lms[0].x, lms[0].y), pose_out)

        rights = [d for d in raw_dets if d["native_side"] == "Right"]
        lefts = [d for d in raw_dets if d["native_side"] == "Left"]
        s_r = self.slots["Right"]
        s_l = self.slots["Left"]

        if len(raw_dets) == 1:
            det = raw_dets[0]
            native = det["native_side"]
            score = det["score"]
            det_pos = det["pos"]
            pose_side = det["pose_side"]

            pr_r = s_r.predicted_pos()
            pr_l = s_l.predicted_pos()
            d_r = math.hypot(det_pos[0] - pr_r[0], det_pos[1] - pr_r[1]) if s_r.active else 9.9
            d_l = math.hypot(det_pos[0] - pr_l[0], det_pos[1] - pr_l[1]) if s_l.active else 9.9

            active_near = None
            if s_r.active and d_r < 0.19 and (not s_l.active or d_r <= d_l):
                active_near = "Right"
            elif s_l.active and d_l < 0.19:
                active_near = "Left"

            if active_near is not None:
                other = "Left" if active_near == "Right" else "Right"
                sl_cur = self.slots[active_near]
                # Se la mano e' gia' agganciata a uno slot, non scambiare lato su flip momentanei
                if pose_side == other:
                    sl_cur.opp_votes += 1
                    if sl_cur.opp_votes >= 2:
                        sl_cur.opp_votes = 0
                        assigned[other] = det
                        return assigned, extra_dets
                elif pose_side is None and not self.slots[other].active and native == other and score >= 0.90:
                    sl_cur.opp_votes += 1
                    if sl_cur.opp_votes >= 10:
                        sl_cur.opp_votes = 0
                        assigned[other] = det
                        return assigned, extra_dets
                else:
                    sl_cur.opp_votes = 0

                assigned[active_near] = det
                return assigned, extra_dets

            # Ingresso fresco (nessuno slot attivo vicino): verifica con Pose e posizione rispetto al centro
            if pose_side is not None:
                assigned[pose_side] = det
                return assigned, extra_dets

            if score >= 0.86:
                assigned[native] = det
                return assigned, extra_dets

            dx_offset = (det_pos[0] - body_center_x) if right_is_high_x else (body_center_x - det_pos[0])
            if abs(dx_offset) > 0.08 and score < 0.78:
                best_side = "Right" if dx_offset > 0.0 else "Left"
            else:
                best_side = native
            assigned[best_side] = det
            return assigned, extra_dets

        if len(raw_dets) == 2:
            h1, h2 = raw_dets[0], raw_dets[1]
            both_fresh = (not s_r.active) and (not s_l.active) and (h1["pose_side"] is None) and (h2["pose_side"] is None)
            x_sep = abs(h1["pos"][0] - h2["pos"][0])

            def pair_cost(det, side):
                anat_pen = 0.0 if det["native_side"] == side else (0.65 * det["score"])
                sl = self.slots[side]
                if sl.active:
                    pr = sl.predicted_pos()
                    spatial_pen = 3.2 * math.hypot(det["pos"][0] - pr[0], det["pos"][1] - pr[1])
                else:
                    spatial_pen = 0.0
                pose_pen = 0.0
                if det["pose_side"] is not None:
                    pose_pen = -1.4 if det["pose_side"] == side else 1.4
                fresh_prior = 0.0
                if both_fresh and x_sep > 0.12:
                    is_high_x = det["pos"][0] >= (h2["pos"][0] if det is h1 else h1["pos"][0])
                    expected_side = ("Right" if is_high_x else "Left") if right_is_high_x else ("Left" if is_high_x else "Right")
                    if side == expected_side:
                        fresh_prior = -0.22
                return anat_pen + spatial_pen + pose_pen + fresh_prior

            if (pair_cost(h1, "Right") + pair_cost(h2, "Left")) <= (pair_cost(h2, "Right") + pair_cost(h1, "Left")):
                assigned["Right"] = h1
                assigned["Left"] = h2
            else:
                assigned["Right"] = h2
                assigned["Left"] = h1
            return assigned, extra_dets

        # >= 3 mani: scegli la migliore Right e Left vicine agli slot attivi o ancorate a Pose
        used = set()
        for side, pool_list in (("Right", rights), ("Left", lefts)):
            sl = self.slots[side]
            pr = sl.predicted_pos()
            best = None
            best_score = 999.0
            cand_pool = pool_list if pool_list else raw_dets
            for d in cand_pool:
                if id(d) in used:
                    continue
                dist = math.hypot(d["pos"][0] - pr[0], d["pos"][1] - pr[1]) if sl.active else (1.0 - d["score"])
                pose_bonus = -0.5 if d["pose_side"] == side else (0.5 if d["pose_side"] is not None else 0.0)
                sc = dist - d["score"] * 0.2 + pose_bonus
                if sc < best_score:
                    best_score = sc
                    best = d
            if best is not None:
                assigned[side] = best
                used.add(id(best))

        for d in raw_dets:
            if id(d) not in used:
                extra_dets.append(d)

        return assigned, extra_dets

    def update(self, raw_dets, img_w, img_h, pinch_sens, t, kinematic_lead=True, pose_out=None, body_center_x=0.5, right_is_high_x=True):
        assigned, extra_dets = self._assign_raw(
            raw_dets, pose_out=pose_out, body_center_x=body_center_x, right_is_high_x=right_is_high_x
        )
        primary_out = []

        for side in ("Right", "Left"):
            sl = self.slots[side]
            if side in assigned:
                det = assigned[side]
                if not sl.active:
                    sl.smoother.reset_filters()
                    sl.vel = (0.0, 0.0)
                    sl.opp_votes = 0
                else:
                    nvx = det["pos"][0] - sl.pos[0]
                    nvy = det["pos"][1] - sl.pos[1]
                    sl.vel = (sl.vel[0] * 0.55 + nvx * 0.45, sl.vel[1] * 0.55 + nvy * 0.45)
                sl.active = True
                sl.lost_frames = 0
                sl.pos = det["pos"]
                metrics = compute_hand_metrics(
                    det["raw_lms"], side, det["score"], img_w, img_h, pinch_sens, t, sl.smoother, kinematic_lead=kinematic_lead
                )
                sl.last_data = metrics
                primary_out.append(metrics)
            else:
                if sl.active and sl.lost_frames < self.max_blip_hold and sl.last_data is not None:
                    sl.lost_frames += 1
                    sl.vel = (sl.vel[0] * 0.5, sl.vel[1] * 0.5)
                    held = dict(sl.last_data)
                    held["lost_frames"] = sl.lost_frames
                    primary_out.append(held)
                else:
                    sl.active = False
                    sl.lost_frames = 0
                    sl.vel = (0.0, 0.0)
                    sl.opp_votes = 0
                    sl.last_data = None
                    sl.smoother.reset_filters()

        all_hands = list(primary_out)
        extra_hands_lite = []
        for ed in extra_dets:
            em = compute_extra_hand_snapshot(ed["raw_lms"], ed["native_side"], ed["score"], img_w, img_h)
            all_hands.append(em)
            extra_hands_lite.append({
                "handedness": em["handedness"],
                "confidence": em["confidence"],
                "palm": em["palm"],
                "landmarks": em["landmarks"],
            })

        return primary_out, all_hands, extra_hands_lite


def resolve_hand_side(mp_cat, mirror, invert_sides):
    """Align HandLandmarker chirality with Face/Pose DX/SX.
    MediaPipe HandLandmarker already assumes a selfie-mirrored frame, so:
    - mirror=True, invert_sides=False  -> keep mp_cat (no swap)
    - mirror=False, invert_sides=False -> swap Left <-> Right
    - invert_sides=True flips the result.
    """
    swap_hand_lr = ((not bool(mirror)) != bool(invert_sides))
    if swap_hand_lr:
        return "Right" if mp_cat == "Left" else "Left"
    return mp_cat


def compute_kinematic_flex(p_mcp, p_pip, p_dip, p_tip, aspect):
    def angle_at(a, b, c):
        v1 = ((a[0] - b[0]) * aspect, a[1] - b[1], (a[2] - b[2]) * 0.4)
        v2 = ((c[0] - b[0]) * aspect, c[1] - b[1], (c[2] - b[2]) * 0.4)
        n1 = math.sqrt(v1[0] * v1[0] + v1[1] * v1[1] + v1[2] * v1[2]) + 1e-6
        n2 = math.sqrt(v2[0] * v2[0] + v2[1] * v2[1] + v2[2] * v2[2]) + 1e-6
        dot = clamp((v1[0] * v2[0] + v1[1] * v2[1] + v1[2] * v2[2]) / (n1 * n2), -1.0, 1.0)
        return math.degrees(math.acos(dot))

    a1 = angle_at(p_mcp, p_pip, p_dip)
    a2 = angle_at(p_pip, p_dip, p_tip)
    avg_a = (a1 + a2) * 0.5
    return clamp((170.0 - avg_a) / 96.0, 0.0, 1.0)


def compute_thumb_flex(p_cmc, p_mcp, p_ip, p_tip, aspect):
    v1 = ((p_cmc[0] - p_mcp[0]) * aspect, p_cmc[1] - p_mcp[1], (p_cmc[2] - p_mcp[2]) * 0.4)
    v2 = ((p_ip[0] - p_mcp[0]) * aspect, p_ip[1] - p_mcp[1], (p_ip[2] - p_mcp[2]) * 0.4)
    n1 = math.sqrt(v1[0] ** 2 + v1[1] ** 2 + v1[2] ** 2) + 1e-6
    n2 = math.sqrt(v2[0] ** 2 + v2[1] ** 2 + v2[2] ** 2) + 1e-6
    dot1 = clamp((v1[0] * v2[0] + v1[1] * v2[1] + v1[2] * v2[2]) / (n1 * n2), -1.0, 1.0)
    a1 = math.degrees(math.acos(dot1))

    v3 = ((p_mcp[0] - p_ip[0]) * aspect, p_mcp[1] - p_ip[1], (p_mcp[2] - p_ip[2]) * 0.4)
    v4 = ((p_tip[0] - p_ip[0]) * aspect, p_tip[1] - p_ip[1], (p_tip[2] - p_ip[2]) * 0.4)
    n3 = math.sqrt(v3[0] ** 2 + v3[1] ** 2 + v3[2] ** 2) + 1e-6
    n4 = math.sqrt(v4[0] ** 2 + v4[1] ** 2 + v4[2] ** 2) + 1e-6
    dot2 = clamp((v3[0] * v4[0] + v3[1] * v4[1] + v3[2] * v4[2]) / (n3 * n4), -1.0, 1.0)
    a2 = math.degrees(math.acos(dot2))
    return clamp((170.0 - (a1 + a2) * 0.5) / 65.0, 0.0, 1.0)


def _compute_hand_geometry(lms, img_w, img_h):
    aspect = float(img_w) / float(max(1, img_h))

    def d2(a, b):
        return math.hypot((a[0] - b[0]) * aspect, a[1] - b[1])

    def dw3(a, b, zw=0.28):
        return math.sqrt(((a[0] - b[0]) * aspect) ** 2 + (a[1] - b[1]) ** 2 + ((a[2] - b[2]) * aspect * zw) ** 2)

    palm_x = clamp((lms[0][0] + lms[5][0] + lms[9][0] + lms[17][0]) * 0.25, 0.0, 1.0)
    palm_y = clamp((lms[0][1] + lms[5][1] + lms[9][1] + lms[17][1]) * 0.25, 0.0, 1.0)

    span_wrist_mid = d2(lms[0], lms[9])
    span_knuckles = d2(lms[5], lms[17]) * 1.20
    span_thumb = (d2(lms[1], lms[2]) + d2(lms[2], lms[3])) * 0.95
    hand_scale = max(span_wrist_mid, span_knuckles, span_thumb, 0.055)
    palm_z = clamp((hand_scale - 0.11) / 0.26, 0.0, 1.0)

    raw_tilt = 0.5 + clamp(math.atan2((lms[9][0] - lms[0][0]) * aspect, -(lms[9][1] - lms[0][1])) / (math.pi * 0.5), -1.0, 1.0) * 0.5

    thumb_f = compute_thumb_flex(lms[1], lms[2], lms[3], lms[4], aspect)
    idx_f = compute_kinematic_flex(lms[5], lms[6], lms[7], lms[8], aspect)
    mid_f = compute_kinematic_flex(lms[9], lms[10], lms[11], lms[12], aspect)
    rng_f = compute_kinematic_flex(lms[13], lms[14], lms[15], lms[16], aspect)
    pky_f = compute_kinematic_flex(lms[17], lms[18], lms[19], lms[20], aspect)

    # Estensione radiale rispetto al palmo/polso (robusta anche con mano inclinata!)
    palm_c = (palm_x, palm_y, lms[9][2])
    thumb_spread = d2(lms[4], lms[17]) / hand_scale
    thumb_ext_r = clamp(max((1.0 - thumb_f) * 0.95, (thumb_spread - 0.85) / 0.65), 0.0, 1.0)

    finger_bases = ((5, 8), (9, 12), (13, 16), (17, 20))
    rad_exts = [thumb_ext_r]
    for mcp_i, tip_i in finger_bases:
        tip_w = d2(lms[tip_i], lms[0]) / hand_scale
        mcp_w = d2(lms[mcp_i], lms[0]) / hand_scale
        ratio = tip_w / max(0.5, mcp_w)
        rad_exts.append(clamp((ratio - 1.25) / 0.72, 0.0, 1.0))

    return aspect, d2, dw3, palm_x, palm_y, palm_z, hand_scale, raw_tilt, [thumb_f, idx_f, mid_f, rng_f, pky_f], rad_exts


def compute_extra_hand_snapshot(raw_lms, side, score, img_w, img_h):
    lms = [(clamp(lm.x, 0.0, 1.0), clamp(lm.y, 0.0, 1.0), lm.z) for lm in raw_lms]
    aspect, d2, dw3, palm_x, palm_y, palm_z, hand_scale, _, flexes, rad_exts = _compute_hand_geometry(lms, img_w, img_h)
    idx_pinch = clamp((0.62 - (dw3(lms[4], lms[8]) / hand_scale)) / (0.62 - 0.24), 0.0, 1.0)
    return {
        "handedness": side,
        "confidence": round(float(score), 3),
        "lost_frames": 0,
        "palm": {"x": round(palm_x, 4), "y": round(palm_y, 4), "z": round(palm_z, 4)},
        "fist": round((flexes[1] + flexes[2] + flexes[3] + flexes[4]) * 0.25, 3),
        "tilt": 0.5,
        "finger_flex": [round(x, 3) for x in flexes],
        "rad_ext": [round(x, 3) for x in rad_exts],
        "pinches": [round(idx_pinch, 3), 0.0, 0.0, 0.0],
        "landmarks": [[round(p[0], 4), round(p[1], 4), round(p[2], 4)] for p in lms],
        "hand_scale": round(hand_scale, 4),
        "aspect": aspect,
    }


def compute_hand_metrics(raw_lms, side, score, img_w, img_h, pinch_sens, t, sm: HandSmootherState, kinematic_lead=True):
    lms = []
    raw_pts = []
    for idx, lm in enumerate(raw_lms):
        rx = clamp(lm.x, 0.0, 1.0)
        ry = clamp(lm.y, 0.0, 1.0)
        rz = float(lm.z)
        raw_pts.append((rx, ry, rz))
        # Zero overshoot sui landmark visivi (stabili e fluidi); l'anticipo cinematico agisce sui pinch
        fx = clamp(sm.lm_filters[idx][0](rx, t, lead_s=0.0), 0.0, 1.0)
        fy = clamp(sm.lm_filters[idx][1](ry, t, lead_s=0.0), 0.0, 1.0)
        fz = sm.lm_filters[idx][2](rz, t)
        lms.append((fx, fy, fz))

    aspect, d2, dw3, palm_x, palm_y, palm_z, hand_scale, raw_tilt, raw_flexes, rad_exts = _compute_hand_geometry(lms, img_w, img_h)

    hand_tilt = clamp(sm.tilt_filter(raw_tilt, t), 0.0, 1.0)
    flexes = [round(clamp(sm.flex_filters[i](raw_flexes[i], t), 0.0, 1.0), 3) for i in range(5)]
    fist = clamp(sm.fist_filter((flexes[1] + flexes[2] + flexes[3] + flexes[4]) * 0.25, t), 0.0, 1.0)

    raw_thumb_tip = raw_pts[4]
    pinch_tips = [8, 12, 16, 20]
    pinch_vals = []
    pinch_active = []
    pinch_vel = []
    sens = clamp(pinch_sens, 0.65, 1.60)
    scale_on = 1.0 / sens
    scale_off = 1.0 / sens

    for i, t_idx in enumerate(pinch_tips):
        # Calcola distanza pinch direttamente sui landmark grezzi (elimina il doppio ritardo di filtro!)
        raw_d = dw3(raw_thumb_tip, raw_pts[t_idx], zw=0.28) / hand_scale
        d_s = sm.pinch_dist_filters[i](raw_d, t)
        inst_closing = max(0.0, sm.prev_pinch_dist[i] - raw_d)
        sm.prev_pinch_dist[i] = raw_d
        # Anticipo cinematico (+14ms..16ms): su chiusura rapida usa la distanza grezza + proiezione di velocita'
        if kinematic_lead and inst_closing > 0.025:
            d_trig = max(0.0, raw_d - inst_closing * 0.38)
        else:
            d_trig = d_s
        active = sm.pinch_triggers[i].update(d_trig, t, on_scale=scale_on, off_scale=scale_off)
        norm_p = clamp((0.62 - d_trig * sens) / (0.62 - 0.24), 0.0, 1.0)
        vel = clamp(0.45 + inst_closing * 4.5, 0.35, 1.0)
        pinch_vals.append(round(norm_p, 3))
        pinch_active.append(bool(active))
        pinch_vel.append(round(vel, 3))

    return {
        "handedness": side,
        "confidence": round(float(score), 3),
        "lost_frames": 0,
        "palm": {"x": round(palm_x, 4), "y": round(palm_y, 4), "z": round(palm_z, 4)},
        "fist": round(fist, 3),
        "tilt": round(hand_tilt, 3),
        "finger_flex": flexes,
        "rad_ext": [round(x, 3) for x in rad_exts],
        "pinches": pinch_vals,
        "pinch_active": pinch_active,
        "pinch_vel": pinch_vel,
        "landmarks": [[round(p[0], 4), round(p[1], 4), round(p[2], 4)] for p in lms],
        "hand_scale": round(hand_scale, 4),
        "aspect": aspect,
    }


class FaceSmootherState:
    """Filtri One-Euro rapidi e trigger con isteresi per Sopracciglia, Occhi, Sorriso e Baffi."""

    KEYS = (
        "brow_dx_lift", "brow_dx_furrow", "brow_sx_lift", "brow_sx_furrow", "brows_tilt",
        "eye_dx_open", "eye_dx_blink", "eye_sx_open", "eye_sx_blink", "gaze_x", "gaze_y", "eyes_wide",
        "smile_amount", "smile_width", "mouth_open", "smile_dx", "smile_sx",
        "baffi_curl", "baffi_wiggle", "baffi_dx", "baffi_sx",
    )

    def __init__(self):
        self.filters = {k: OneEuroFilter(4.0, 3.8) for k in self.KEYS}
        self.triggers = {
            "brow_dx_raise": HysteresisTrigger(0.48, 0.28, 0.08),
            "brow_dx_furrow": HysteresisTrigger(0.45, 0.25, 0.08),
            "brow_sx_raise": HysteresisTrigger(0.48, 0.28, 0.08),
            "brow_sx_furrow": HysteresisTrigger(0.45, 0.25, 0.08),
            "brows_both": HysteresisTrigger(0.46, 0.26, 0.10),
            "eye_dx_blink": HysteresisTrigger(0.54, 0.28, 0.08),
            "eye_sx_blink": HysteresisTrigger(0.54, 0.28, 0.08),
            "eyes_double_blink": HysteresisTrigger(0.52, 0.28, 0.10),
            "smile_snap": HysteresisTrigger(0.52, 0.28, 0.10),
            "mouth_pop": HysteresisTrigger(0.42, 0.22, 0.08),
            "baffi_twitch": HysteresisTrigger(0.40, 0.22, 0.08),
            "baffi_dx_snap": HysteresisTrigger(0.40, 0.22, 0.08),
            "baffi_sx_snap": HysteresisTrigger(0.40, 0.22, 0.08),
        }

    def reset(self):
        for f in self.filters.values():
            f.reset()
        for tr in self.triggers.values():
            tr.reset()


def extract_face_metrics(face_res, mirror, invert_sides, t, fs: FaceSmootherState):
    if not face_res or not face_res.face_landmarks or not face_res.face_blendshapes:
        fs.reset()
        return {"detected": False}

    lms = face_res.face_landmarks[0]
    bs = {c.category_name: float(c.score) for c in face_res.face_blendshapes[0]}

    def b(name):
        return bs.get(name, 0.0)

    swap_lr = (mirror != invert_sides)
    dx_tag = "Left" if swap_lr else "Right"
    sx_tag = "Right" if swap_lr else "Left"

    brow_inner = b("browInnerUp")
    brow_dx_lift_raw = clamp((b(f"browOuterUp{dx_tag}") * 0.78 + brow_inner * 0.42) * 1.35, 0.0, 1.0)
    brow_sx_lift_raw = clamp((b(f"browOuterUp{sx_tag}") * 0.78 + brow_inner * 0.42) * 1.35, 0.0, 1.0)
    brow_dx_furrow_raw = clamp(b(f"browDown{dx_tag}") * 1.45, 0.0, 1.0)
    brow_sx_furrow_raw = clamp(b(f"browDown{sx_tag}") * 1.45, 0.0, 1.0)

    brow_dx_lift = fs.filters["brow_dx_lift"](brow_dx_lift_raw, t)
    brow_sx_lift = fs.filters["brow_sx_lift"](brow_sx_lift_raw, t)
    brow_dx_furrow = fs.filters["brow_dx_furrow"](brow_dx_furrow_raw, t)
    brow_sx_furrow = fs.filters["brow_sx_furrow"](brow_sx_furrow_raw, t)
    brows_tilt = fs.filters["brows_tilt"](clamp(0.5 + (brow_dx_lift - brow_sx_lift) * 0.75, 0.0, 1.0), t)

    eye_dx_blink_raw = clamp(b(f"eyeBlink{dx_tag}") * 1.25, 0.0, 1.0)
    eye_sx_blink_raw = clamp(b(f"eyeBlink{sx_tag}") * 1.25, 0.0, 1.0)
    eye_dx_open_raw = clamp(1.0 - eye_dx_blink_raw + b(f"eyeWide{dx_tag}") * 0.25, 0.0, 1.0)
    eye_sx_open_raw = clamp(1.0 - eye_sx_blink_raw + b(f"eyeWide{sx_tag}") * 0.25, 0.0, 1.0)

    look_right_score = 0.5 * (b(f"eyeLookOut{dx_tag}") + b(f"eyeLookIn{sx_tag}"))
    look_left_score = 0.5 * (b(f"eyeLookIn{dx_tag}") + b(f"eyeLookOut{sx_tag}"))
    gaze_x_raw = clamp(0.5 + (look_right_score - look_left_score) * 0.85, 0.0, 1.0)

    look_up_score = 0.5 * (b("eyeLookUpLeft") + b("eyeLookUpRight"))
    look_down_score = 0.5 * (b("eyeLookDownLeft") + b("eyeLookDownRight"))
    gaze_y_raw = clamp(0.5 + (look_up_score - look_down_score) * 0.85, 0.0, 1.0)
    eyes_wide_raw = clamp(0.5 * (b("eyeWideLeft") + b("eyeWideRight")) * 1.45, 0.0, 1.0)

    eye_dx_blink = fs.filters["eye_dx_blink"](eye_dx_blink_raw, t)
    eye_sx_blink = fs.filters["eye_sx_blink"](eye_sx_blink_raw, t)
    eye_dx_open = fs.filters["eye_dx_open"](eye_dx_open_raw, t)
    eye_sx_open = fs.filters["eye_sx_open"](eye_sx_open_raw, t)
    gaze_x = fs.filters["gaze_x"](gaze_x_raw, t)
    gaze_y = fs.filters["gaze_y"](gaze_y_raw, t)
    eyes_wide = fs.filters["eyes_wide"](eyes_wide_raw, t)

    smile_dx_raw = clamp(b(f"mouthSmile{dx_tag}") * 1.25, 0.0, 1.0)
    smile_sx_raw = clamp(b(f"mouthSmile{sx_tag}") * 1.25, 0.0, 1.0)
    smile_amt_raw = 0.5 * (smile_dx_raw + smile_sx_raw)

    inter_eye = math.hypot(lms[263].x - lms[33].x, lms[263].y - lms[33].y) + 1e-5
    mouth_w = math.hypot(lms[291].x - lms[61].x, lms[291].y - lms[61].y) / inter_eye
    smile_width_raw = clamp((mouth_w - 0.58) / 0.34, 0.0, 1.0)
    mouth_open_raw = clamp(b("jawOpen") * 1.35, 0.0, 1.0)

    smile_dx = fs.filters["smile_dx"](smile_dx_raw, t)
    smile_sx = fs.filters["smile_sx"](smile_sx_raw, t)
    smile_amount = fs.filters["smile_amount"](smile_amt_raw, t)
    smile_width = fs.filters["smile_width"](smile_width_raw, t)
    mouth_open = fs.filters["mouth_open"](mouth_open_raw, t)

    baffi_dx_raw = clamp((0.55 * b(f"mouthUpperUp{dx_tag}") + 0.45 * b(f"noseSneer{dx_tag}")) * 1.65, 0.0, 1.0)
    baffi_sx_raw = clamp((0.55 * b(f"mouthUpperUp{sx_tag}") + 0.45 * b(f"noseSneer{sx_tag}")) * 1.65, 0.0, 1.0)
    shrug_up = b("mouthShrugUpper") * 0.42 + b("mouthPucker") * 0.22
    baffi_curl_raw = clamp(max(0.5 * (baffi_dx_raw + baffi_sx_raw), 0.72 * max(baffi_dx_raw, baffi_sx_raw)) * 0.85 + shrug_up, 0.0, 1.0)

    shift_sign = -1.0 if swap_lr else 1.0
    baffi_wiggle_raw = clamp(0.5 + shift_sign * (b("mouthRight") - b("mouthLeft")) * 1.35, 0.0, 1.0)

    baffi_dx = fs.filters["baffi_dx"](baffi_dx_raw, t)
    baffi_sx = fs.filters["baffi_sx"](baffi_sx_raw, t)
    baffi_curl = fs.filters["baffi_curl"](baffi_curl_raw, t)
    baffi_wiggle = fs.filters["baffi_wiggle"](baffi_wiggle_raw, t)

    both_brows_metric = min(brow_dx_lift, brow_sx_lift)
    both_blink_metric = min(eye_dx_blink, eye_sx_blink)
    wiggle_dev = abs(baffi_wiggle - 0.5) * 2.0
    baffi_twitch_metric = max(baffi_curl, wiggle_dev * 0.85)

    trig = {
        "brow_dx_raise": fs.triggers["brow_dx_raise"].update(brow_dx_lift, t),
        "brow_dx_furrow": fs.triggers["brow_dx_furrow"].update(brow_dx_furrow, t),
        "brow_sx_raise": fs.triggers["brow_sx_raise"].update(brow_sx_lift, t),
        "brow_sx_furrow": fs.triggers["brow_sx_furrow"].update(brow_sx_furrow, t),
        "brows_both": fs.triggers["brows_both"].update(both_brows_metric, t),
        "eye_dx_blink": fs.triggers["eye_dx_blink"].update(eye_dx_blink, t),
        "eye_sx_blink": fs.triggers["eye_sx_blink"].update(eye_sx_blink, t),
        "eyes_double_blink": fs.triggers["eyes_double_blink"].update(both_blink_metric, t),
        "smile_snap": fs.triggers["smile_snap"].update(smile_amount, t),
        "mouth_pop": fs.triggers["mouth_pop"].update(mouth_open, t),
        "baffi_twitch": fs.triggers["baffi_twitch"].update(baffi_twitch_metric, t),
        "baffi_dx_snap": fs.triggers["baffi_dx_snap"].update(baffi_dx, t),
        "baffi_sx_snap": fs.triggers["baffi_sx_snap"].update(baffi_sx, t),
    }

    def pts(indices):
        return [[round(lms[i].x, 4), round(lms[i].y, 4)] for i in indices if i < len(lms)]

    r_brow_idx = [300, 293, 334, 296, 336] if swap_lr else [70, 63, 105, 66, 107]
    l_brow_idx = [70, 63, 105, 66, 107] if swap_lr else [300, 293, 334, 296, 336]
    r_eye_idx = [263, 387, 385, 362, 380, 373] if swap_lr else [33, 160, 158, 133, 153, 144]
    l_eye_idx = [33, 160, 158, 133, 153, 144] if swap_lr else [263, 387, 385, 362, 380, 373]
    r_iris_idx = 473 if (swap_lr and len(lms) > 473) else (468 if len(lms) > 468 else 33)
    l_iris_idx = 468 if (swap_lr and len(lms) > 468) else (473 if len(lms) > 473 else 263)

    side_sign = -1.0 if swap_lr else 1.0
    dx_eye = lms[263] if swap_lr else lms[33]
    sx_eye = lms[33] if swap_lr else lms[263]
    eye_dy = sx_eye.y - dx_eye.y
    eye_dx = (sx_eye.x - dx_eye.x)
    head_tilt = clamp(0.5 + side_sign * math.atan2(eye_dy, abs(eye_dx) + 1e-4) / 0.85, 0.0, 1.0)
    eye_mid_x = (lms[33].x + lms[263].x) * 0.5
    eye_mid_y = (lms[33].y + lms[263].y) * 0.5
    head_yaw = clamp(0.5 + side_sign * ((lms[1].x - eye_mid_x) / inter_eye) * 1.15, 0.0, 1.0)
    chin_span = max(0.05, math.hypot(lms[152].x - lms[10].x, lms[152].y - lms[10].y))
    nose_rel_y = (lms[1].y - eye_mid_y) / chin_span
    head_pitch = clamp(0.5 + (0.28 - nose_rel_y) * 2.2, 0.0, 1.0)

    return {
        "detected": True,
        "brows": {
            "dx_lift": round(brow_dx_lift, 3),
            "dx_furrow": round(brow_dx_furrow, 3),
            "sx_lift": round(brow_sx_lift, 3),
            "sx_furrow": round(brow_sx_furrow, 3),
            "tilt": round(brows_tilt, 3),
        },
        "eyes": {
            "dx_open": round(eye_dx_open, 3),
            "dx_blink": round(eye_dx_blink, 3),
            "sx_open": round(eye_sx_open, 3),
            "sx_blink": round(eye_sx_blink, 3),
            "gaze_x": round(gaze_x, 3),
            "gaze_y": round(gaze_y, 3),
            "wide": round(eyes_wide, 3),
        },
        "smile": {
            "amount": round(smile_amount, 3),
            "width": round(smile_width, 3),
            "mouth_open": round(mouth_open, 3),
            "dx": round(smile_dx, 3),
            "sx": round(smile_sx, 3),
        },
        "mustache": {
            "curl": round(baffi_curl, 3),
            "wiggle": round(baffi_wiggle, 3),
            "dx": round(baffi_dx, 3),
            "sx": round(baffi_sx, 3),
        },
        "head": {
            "tilt": round(head_tilt, 3),
            "yaw": round(head_yaw, 3),
            "pitch": round(head_pitch, 3),
            "pucker": round(clamp(b("mouthPucker") * 1.4, 0.0, 1.0), 3),
            "center_x": round(eye_mid_x, 4),
        },
        "triggers": trig,
        "overlay": {
            "brow_dx": pts(r_brow_idx),
            "brow_sx": pts(l_brow_idx),
            "eye_dx": pts(r_eye_idx),
            "eye_sx": pts(l_eye_idx),
            "iris_dx": [round(lms[r_iris_idx].x, 4), round(lms[r_iris_idx].y, 4)],
            "iris_sx": [round(lms[l_iris_idx].x, 4), round(lms[l_iris_idx].y, 4)],
            "mouth": pts([61, 39, 0, 269, 291, 405, 17, 181]),
            "mustache": pts([61, 40, 39, 37, 0, 267, 269, 270, 291]),
            "subnasale": pts([2])[0] if len(lms) > 2 else [0.5, 0.5],
        },
    }


class PoseSmootherState:
    """Filtri One-Euro rapidi per i 17 giunti principali del Corpo Intero."""

    def __init__(self):
        self.joint_filters = [[OneEuroFilter(4.2, 4.5), OneEuroFilter(4.2, 4.5)] for _ in range(17)]
        self.metric_filters = {}

    def filt(self, key, val, t):
        if key not in self.metric_filters:
            self.metric_filters[key] = OneEuroFilter(4.2, 4.5)
        return self.metric_filters[key](val, t)

    def reset(self):
        for xf, yf in self.joint_filters:
            xf.reset()
            yf.reset()
        for f in self.metric_filters.values():
            f.reset()


def _extract_single_pose_joints(lms, mirror, invert_sides):
    swap_lr = (mirror != invert_sides)
    if swap_lr:
        dx_map = (11, 13, 15, 23, 25, 27, 31, 7)
        sx_map = (12, 14, 16, 24, 26, 28, 32, 8)
    else:
        dx_map = (12, 14, 16, 24, 26, 28, 32, 8)
        sx_map = (11, 13, 15, 23, 25, 27, 31, 7)

    idx_order = [
        0,
        dx_map[0], sx_map[0],
        dx_map[1], sx_map[1],
        dx_map[2], sx_map[2],
        dx_map[3], sx_map[3],
        dx_map[4], sx_map[4],
        dx_map[5], sx_map[5],
        dx_map[6], sx_map[6],
        dx_map[7], sx_map[7],
    ]
    out = []
    for mp_i in idx_order:
        lm = lms[mp_i]
        out.append((clamp(lm.x, 0.0, 1.0), clamp(lm.y, 0.0, 1.0), clamp(float(getattr(lm, "visibility", 0.9)), 0.0, 1.0)))
    return out


def extract_pose_metrics(pose_res, mirror, invert_sides, img_w, img_h, t, ps: PoseSmootherState):
    if not pose_res or not pose_res.pose_landmarks:
        ps.reset()
        return {"detected": False, "extra_poses": [], "all_poses": []}

    raw_poses = pose_res.pose_landmarks
    if len(raw_poses[0]) < 33:
        ps.reset()
        return {"detected": False, "extra_poses": [], "all_poses": []}

    aspect = float(img_w) / float(max(1, img_h))
    raw_joints_0 = _extract_single_pose_joints(raw_poses[0], mirror, invert_sides)

    joints = []
    for slot_i, jpt in enumerate(raw_joints_0):
        fx = clamp(ps.joint_filters[slot_i][0](jpt[0], t), 0.0, 1.0)
        fy = clamp(ps.joint_filters[slot_i][1](jpt[1], t), 0.0, 1.0)
        joints.append((fx, fy, jpt[2]))

    nose = joints[0]
    r_sh, l_sh = joints[1], joints[2]
    r_elb, l_elb = joints[3], joints[4]
    r_wri, l_wri = joints[5], joints[6]
    r_hip, l_hip = joints[7], joints[8]
    r_knee, l_knee = joints[9], joints[10]
    r_ank, l_ank = joints[11], joints[12]

    sh_mid_x = 0.5 * (r_sh[0] + l_sh[0])
    sh_mid_y = 0.5 * (r_sh[1] + l_sh[1])
    hip_mid_x = 0.5 * (r_hip[0] + l_hip[0])
    hip_mid_y = 0.5 * (r_hip[1] + l_hip[1])

    sh_vis = min(r_sh[2], l_sh[2])
    hip_vis = min(r_hip[2], l_hip[2])
    body_x_raw = 0.5 * (sh_mid_x + hip_mid_x) if hip_vis > 0.35 else sh_mid_x
    body_y_raw = 0.5 * (sh_mid_y + hip_mid_y) if hip_vis > 0.35 else sh_mid_y

    torso_h = max(0.08, math.hypot((sh_mid_x - hip_mid_x) * aspect, sh_mid_y - hip_mid_y)) if hip_vis > 0.30 else max(0.10, math.hypot((r_sh[0] - l_sh[0]) * aspect, r_sh[1] - l_sh[1]) * 1.45)
    body_z_raw = clamp((torso_h - 0.14) / 0.44, 0.0, 1.0)
    lean_raw = clamp(0.5 + ((sh_mid_x - hip_mid_x) / max(0.06, torso_h)) * 1.25, 0.0, 1.0)

    def elbow_bend(sh, elb, wri):
        v1x, v1y = (sh[0] - elb[0]) * aspect, sh[1] - elb[1]
        v2x, v2y = (wri[0] - elb[0]) * aspect, wri[1] - elb[1]
        n1 = math.hypot(v1x, v1y) + 1e-5
        n2 = math.hypot(v2x, v2y) + 1e-5
        ang = math.degrees(math.acos(clamp((v1x * v2x + v1y * v2y) / (n1 * n2), -1.0, 1.0)))
        return clamp((170.0 - ang) / 130.0, 0.0, 1.0)

    def arm_raise(sh, wri):
        rel = (sh[1] - wri[1]) / max(0.10, torso_h * 0.95)
        return clamp(0.35 + rel * 0.65, 0.0, 1.0)

    body_x = clamp(ps.filt("body_x", body_x_raw, t), 0.0, 1.0)
    body_y = clamp(ps.filt("body_y", 1.0 - body_y_raw, t), 0.0, 1.0)
    body_z = clamp(ps.filt("body_z", body_z_raw, t), 0.0, 1.0)
    head_x = clamp(ps.filt("head_x", nose[0], t), 0.0, 1.0)
    head_y = clamp(ps.filt("head_y", 1.0 - nose[1], t), 0.0, 1.0)
    torso_lean = clamp(ps.filt("torso_lean", lean_raw, t), 0.0, 1.0)

    dx_arm_bend = clamp(ps.filt("dx_arm_bend", elbow_bend(r_sh, r_elb, r_wri), t), 0.0, 1.0)
    sx_arm_bend = clamp(ps.filt("sx_arm_bend", elbow_bend(l_sh, l_elb, l_wri), t), 0.0, 1.0)
    dx_arm_raise = clamp(ps.filt("dx_arm_raise", arm_raise(r_sh, r_wri), t), 0.0, 1.0)
    sx_arm_raise = clamp(ps.filt("sx_arm_raise", arm_raise(l_sh, l_wri), t), 0.0, 1.0)

    # Extra persone rilevate (Persona 2, Persona 3) per overlay + interazioni sociali multi-persona
    all_poses = [{"joints": joints, "torso_h": torso_h, "center": (body_x_raw, body_y_raw)}]
    extra_poses_out = []
    for p_idx in range(1, len(raw_poses)):
        if len(raw_poses[p_idx]) < 33:
            continue
        ej = _extract_single_pose_joints(raw_poses[p_idx], mirror, invert_sides)
        esh_v = min(ej[1][2], ej[2][2])
        if esh_v < 0.25 and ej[0][2] < 0.35:
            continue
        esmx = 0.5 * (ej[1][0] + ej[2][0])
        esmy = 0.5 * (ej[1][1] + ej[2][1])
        ehmx = 0.5 * (ej[7][0] + ej[8][0])
        ehmy = 0.5 * (ej[7][1] + ej[8][1])
        et_h = max(0.10, math.hypot((esmx - ehmx) * aspect, esmy - ehmy)) if min(ej[7][2], ej[8][2]) > 0.30 else 0.24
        all_poses.append({"joints": ej, "torso_h": et_h, "center": (0.5 * (esmx + ehmx), 0.5 * (esmy + ehmy))})
        extra_poses_out.append([[round(pt[0], 4), round(pt[1], 4), round(pt[2], 2)] for pt in ej])

    return {
        "detected": bool(sh_vis > 0.25 or nose[2] > 0.35),
        "torso_h": round(torso_h, 4),
        "sh_mid_y": round(sh_mid_y, 4),
        "hip_mid_y": round(hip_mid_y, 4),
        "aspect": aspect,
        "core": {
            "body_x": round(body_x, 3),
            "body_y": round(body_y, 3),
            "body_z": round(body_z, 3),
            "head_x": round(head_x, 3),
            "head_y": round(head_y, 3),
            "torso_lean": round(torso_lean, 3),
        },
        "arm_dx": {
            "x": round(r_wri[0], 3),
            "y": round(1.0 - r_wri[1], 3),
            "elbow_x": round(r_elb[0], 3),
            "elbow_y": round(1.0 - r_elb[1], 3),
            "bend": round(dx_arm_bend, 3),
            "raise": round(dx_arm_raise, 3),
            "vis": round(min(r_sh[2], r_wri[2]), 2),
        },
        "arm_sx": {
            "x": round(l_wri[0], 3),
            "y": round(1.0 - l_wri[1], 3),
            "elbow_x": round(l_elb[0], 3),
            "elbow_y": round(1.0 - l_elb[1], 3),
            "bend": round(sx_arm_bend, 3),
            "raise": round(sx_arm_raise, 3),
            "vis": round(min(l_sh[2], l_wri[2]), 2),
        },
        "leg_dx": {
            "hip_y": round(1.0 - r_hip[1], 3),
            "knee_x": round(r_knee[0], 3),
            "knee_y": round(1.0 - r_knee[1], 3),
            "ankle_x": round(r_ank[0], 3),
            "ankle_y": round(1.0 - r_ank[1], 3),
            "vis": round(min(r_hip[2], r_knee[2]), 2),
        },
        "leg_sx": {
            "hip_y": round(1.0 - l_hip[1], 3),
            "knee_x": round(l_knee[0], 3),
            "knee_y": round(1.0 - l_knee[1], 3),
            "ankle_x": round(l_ank[0], 3),
            "ankle_y": round(1.0 - l_ank[1], 3),
            "vis": round(min(l_hip[2], l_knee[2]), 2),
        },
        "joints": [[round(j[0], 4), round(j[1], 4), round(j[2], 2)] for j in joints],
        "extra_poses": extra_poses_out,
        "all_poses": all_poses,
    }


def classify_hand_poses(h_dict):
    """Classificazione cinematica robusta a qualsiasi inclinazione (<0.05ms dai 21 landmark)."""
    flex = h_dict.get("finger_flex", [0.0] * 5)
    rad = h_dict.get("rad_ext")
    lms = h_dict.get("landmarks", [])
    pinches = h_dict.get("pinches", [0.0] * 4)
    if len(lms) < 21 or len(flex) < 5:
        return {}

    thumb_ext = rad[0] if rad else clamp((0.55 - flex[0]) / 0.35, 0.0, 1.0)
    idx_ext = clamp(max((0.46 - flex[1]) / 0.30, rad[1] if rad else 0.0), 0.0, 1.0)
    mid_ext = clamp(max((0.46 - flex[2]) / 0.30, rad[2] if rad else 0.0), 0.0, 1.0)
    rng_ext = clamp(max((0.46 - flex[3]) / 0.30, rad[3] if rad else 0.0), 0.0, 1.0)
    pky_ext = clamp(max((0.46 - flex[4]) / 0.30, rad[4] if rad else 0.0), 0.0, 1.0)

    thumb_fold = clamp(min((flex[0] - 0.32) / 0.35, 1.0 - thumb_ext * 0.7), 0.0, 1.0)
    idx_fold = clamp(min((flex[1] - 0.40) / 0.35, 1.0 - idx_ext * 0.8), 0.0, 1.0)
    mid_fold = clamp(min((flex[2] - 0.40) / 0.35, 1.0 - mid_ext * 0.8), 0.0, 1.0)
    rng_fold = clamp(min((flex[3] - 0.40) / 0.35, 1.0 - rng_ext * 0.8), 0.0, 1.0)
    pky_fold = clamp(min((flex[4] - 0.40) / 0.35, 1.0 - pky_ext * 0.8), 0.0, 1.0)

    scale = max(0.06, float(h_dict.get("hand_scale", 0.16)))
    dy_thumb_up = clamp((lms[0][1] - lms[4][1]) / (scale * 0.72), 0.0, 1.0)
    dy_thumb_dn = clamp((lms[4][1] - lms[0][1]) / (scale * 0.72), 0.0, 1.0)

    fist = min(idx_fold, mid_fold) * 0.5 + ((idx_fold + mid_fold + rng_fold + pky_fold) * 0.25) * 0.5
    open_palm = (thumb_ext + idx_ext + mid_ext + rng_ext + pky_ext) * 0.20
    thumb_up = thumb_ext * dy_thumb_up * ((idx_fold + mid_fold + rng_fold + pky_fold) * 0.25)
    thumb_down = thumb_ext * dy_thumb_dn * ((idx_fold + mid_fold + rng_fold + pky_fold) * 0.25)
    victory = min(idx_ext, mid_ext) * min(rng_fold, pky_fold)
    point = idx_ext * min(mid_fold, rng_fold, pky_fold) * clamp(1.0 - thumb_ext * 0.5, 0.3, 1.0)
    gun = min(thumb_ext, idx_ext) * min(mid_fold, rng_fold, pky_fold)
    shaka = min(thumb_ext, pky_ext) * min(idx_fold, mid_fold, rng_fold)
    rock = min(idx_ext, pky_ext) * min(mid_fold, rng_fold)
    ok_sign = pinches[0] * min(mid_ext, rng_ext, pky_ext)

    return {
        "fist": fist,
        "open": open_palm,
        "thumb_up": thumb_up,
        "thumb_down": thumb_down,
        "victory": victory,
        "point": point,
        "gun": gun,
        "shaka": shaka,
        "rock": rock,
        "ok": ok_sign,
    }


class GestureEngine:
    """Motore unificato di gesture ultra-reattive + interazioni multi-persona (tocco/contatto)."""

    def __init__(self):
        self.prev_palm = {"Right": None, "Left": None}
        self.prev_t = {"Right": None, "Left": None}
        self.prev_vx = {"Right": 0.0, "Left": 0.0}
        self.wave_osc = {"Right": 0.0, "Left": 0.0}
        self.speed_filter = OneEuroFilter(4.5, 4.5)

        self.prev_head_t = None
        self.prev_yaw = 0.5
        self.prev_pitch = 0.5
        self.yaw_osc = 0.0
        self.pitch_osc = 0.0

        self.prev_pose_t = None
        self.base_hip_y = None
        self.prev_hip_y = 0.65
        self.prev_joints = None
        self.body_energy_filter = OneEuroFilter(4.5, 4.0)

        self.handshake_hold_s = 0.0
        self.last_social_t = None

        keys = (
            # Mani DX (11)
            "g_dx_fist", "g_dx_open", "g_dx_thumb_up", "g_dx_thumb_down", "g_dx_victory",
            "g_dx_point", "g_dx_gun", "g_dx_shaka", "g_dx_rock", "g_dx_ok",
            "g_dx_snap", "g_dx_swipe", "g_dx_wave",
            # Mani SX (13)
            "g_sx_fist", "g_sx_open", "g_sx_thumb_up", "g_sx_thumb_down", "g_sx_victory",
            "g_sx_point", "g_sx_gun", "g_sx_shaka", "g_sx_rock", "g_sx_ok",
            "g_sx_snap", "g_sx_swipe", "g_sx_wave",
            # Clap 2 mani (1)
            "g_clap",
            # Volto & Testa (10)
            "gf_wink_dx", "gf_wink_sx", "gf_surprise", "gf_frown", "gf_smile",
            "gf_mouth_o", "gf_kiss", "gf_smirk", "gf_nod", "gf_shake",
            # Corpo & Sport (8)
            "gb_arm_dx_up", "gb_arm_sx_up", "gb_arms_both_up", "gb_tpose",
            "gb_jump", "gb_squat", "gb_step_dx", "gb_step_sx",
            # Social Multi-Persona & Contatto (7)
            "sc_high_five", "sc_fist_bump", "sc_hands_touch", "sc_handshake",
            "sc_shoulder_tap", "sc_head_pat", "sc_hug_close",
        )
        self.triggers = {}
        for k in keys:
            if k.endswith("_snap") or k.endswith("_swipe") or k in ("g_clap", "gb_jump", "gf_nod", "gf_shake", "sc_high_five", "sc_fist_bump", "sc_hands_touch", "sc_shoulder_tap", "sc_head_pat"):
                self.triggers[k] = HysteresisTrigger(0.52, 0.28, 0.065)
            elif k.endswith("_wave"):
                self.triggers[k] = HysteresisTrigger(0.52, 0.28, 0.14)
            elif k in ("gf_wink_dx", "gf_wink_sx"):
                self.triggers[k] = HysteresisTrigger(0.52, 0.28, 0.09)
            else:
                self.triggers[k] = HysteresisTrigger(0.54, 0.34, 0.08)

    def reset_hands(self):
        for s in ("Right", "Left"):
            self.prev_palm[s] = None
            self.prev_t[s] = None
            self.prev_vx[s] = 0.0
            self.wave_osc[s] = 0.0
            p = "dx" if s == "Right" else "sx"
            for suffix in ("fist", "open", "thumb_up", "thumb_down", "victory", "point", "gun", "shaka", "rock", "ok", "snap", "swipe", "wave"):
                self.triggers[f"g_{p}_{suffix}"].reset()
        self.triggers["g_clap"].reset()

    def reset_face(self):
        self.prev_head_t = None
        self.yaw_osc = 0.0
        self.pitch_osc = 0.0
        for k in ("gf_wink_dx", "gf_wink_sx", "gf_surprise", "gf_frown", "gf_smile", "gf_mouth_o", "gf_kiss", "gf_smirk", "gf_nod", "gf_shake"):
            self.triggers[k].reset()

    def reset_body(self):
        self.prev_pose_t = None
        self.base_hip_y = None
        self.prev_joints = None
        for k in ("gb_arm_dx_up", "gb_arm_sx_up", "gb_arms_both_up", "gb_tpose", "gb_jump", "gb_squat", "gb_step_dx", "gb_step_sx"):
            self.triggers[k].reset()

    def reset_social(self):
        self.handshake_hold_s = 0.0
        self.last_social_t = None
        for k in ("sc_high_five", "sc_fist_bump", "sc_hands_touch", "sc_handshake", "sc_shoulder_tap", "sc_head_pat", "sc_hug_close"):
            self.triggers[k].reset()

    def update(self, primary_hands, all_hands, face_out, pose_out, t):
        trig = {k: False for k in self.triggers}
        dx_conf = 0.0
        sx_conf = 0.0
        max_hand_speed = 0.0

        seen_sides = set()
        for h in primary_hands:
            side = h.get("handedness", "Right")
            seen_sides.add(side)
            prefix = "dx" if side == "Right" else "sx"
            scores = classify_hand_poses(h)
            if side == "Right":
                dx_conf = h.get("confidence", 0.0)
            else:
                sx_conf = h.get("confidence", 0.0)

            for pkey in ("fist", "open", "thumb_up", "thumb_down", "victory", "point", "gun", "shaka", "rock", "ok"):
                trig[f"g_{prefix}_{pkey}"] = self.triggers[f"g_{prefix}_{pkey}"].update(scores.get(pkey, 0.0), t)

            px = h["palm"]["x"]
            py = h["palm"]["y"]
            snap_score = 0.0
            swipe_score = 0.0
            if self.prev_palm[side] is not None and self.prev_t[side] is not None:
                dt = max(1e-3, min(0.2, t - self.prev_t[side]))
                vx = (px - self.prev_palm[side][0]) / dt
                vy = (py - self.prev_palm[side][1]) / dt
                spd = math.hypot(vx, vy)
                max_hand_speed = max(max_hand_speed, clamp(spd / 2.0, 0.0, 1.0))
                snap_score = clamp((vy - 0.62) / 0.90, 0.0, 1.0)
                swipe_score = clamp((abs(vx) - 0.90) / 1.15, 0.0, 1.0)
                if (vx * self.prev_vx[side] < 0.0) and abs(vx) > 0.45:
                    self.wave_osc[side] = min(1.0, self.wave_osc[side] + 0.55)
                else:
                    self.wave_osc[side] = max(0.0, self.wave_osc[side] - dt * 1.45)
                self.prev_vx[side] = vx if abs(vx) > 0.22 else self.prev_vx[side]
            self.prev_palm[side] = (px, py)
            self.prev_t[side] = t

            trig[f"g_{prefix}_snap"] = self.triggers[f"g_{prefix}_snap"].update(snap_score, t)
            trig[f"g_{prefix}_swipe"] = self.triggers[f"g_{prefix}_swipe"].update(swipe_score, t)
            trig[f"g_{prefix}_wave"] = self.triggers[f"g_{prefix}_wave"].update(self.wave_osc[side], t)

        for s in ("Right", "Left"):
            if s not in seen_sides:
                self.prev_palm[s] = None
                self.prev_t[s] = None
                self.wave_osc[s] = 0.0

        # Battimani (Clap tra 2 mani primarie)
        clap_score = 0.0
        if len(primary_hands) >= 2:
            h0, h1 = primary_hands[0], primary_hands[1]
            aspect = float(h0.get("aspect", 1.33))
            dist_p = math.hypot((h0["palm"]["x"] - h1["palm"]["x"]) * aspect, h0["palm"]["y"] - h1["palm"]["y"])
            ref_s = max(0.08, (float(h0.get("hand_scale", 0.14)) + float(h1.get("hand_scale", 0.14))) * 0.5)
            clap_score = clamp((ref_s * 1.25 - dist_p) / (ref_s * 0.65), 0.0, 1.0)
        trig["g_clap"] = self.triggers["g_clap"].update(clap_score, t)

        hands_speed = clamp(self.speed_filter(max_hand_speed, t), 0.0, 1.0)

        head_tilt = 0.5
        head_yaw = 0.5
        head_pitch = 0.5
        if face_out and face_out.get("detected"):
            ey = face_out.get("eyes", {})
            br = face_out.get("brows", {})
            sm = face_out.get("smile", {})
            mf = face_out.get("mustache", {})
            hd = face_out.get("head", {})

            head_tilt = hd.get("tilt", 0.5)
            head_yaw = hd.get("yaw", 0.5)
            head_pitch = hd.get("pitch", 0.5)

            dx_bl = ey.get("dx_blink", 0.0)
            sx_bl = ey.get("sx_blink", 0.0)
            wink_dx = clamp(dx_bl * (1.0 - sx_bl * 0.9), 0.0, 1.0)
            wink_sx = clamp(sx_bl * (1.0 - dx_bl * 0.9), 0.0, 1.0)
            surprise = clamp(min(0.5 * (br.get("dx_lift", 0.0) + br.get("sx_lift", 0.0)), ey.get("wide", 0.0)) * 1.25, 0.0, 1.0)
            frown = 0.5 * (br.get("dx_furrow", 0.0) + br.get("sx_furrow", 0.0))
            smile_score = sm.get("amount", 0.0)
            mouth_o = sm.get("mouth_open", 0.0)
            kiss = hd.get("pucker", 0.0)
            smirk = max(mf.get("curl", 0.0), abs(mf.get("dx", 0.0) - mf.get("sx", 0.0)) * 1.3)

            if self.prev_head_t is not None:
                dt = max(1e-3, min(0.2, t - self.prev_head_t))
                vyaw = (head_yaw - self.prev_yaw) / dt
                vpitch = (head_pitch - self.prev_pitch) / dt
                self.yaw_osc = min(1.0, self.yaw_osc + 0.45) if abs(vyaw) > 0.70 else max(0.0, self.yaw_osc - dt * 1.8)
                self.pitch_osc = min(1.0, self.pitch_osc + 0.45) if abs(vpitch) > 0.60 else max(0.0, self.pitch_osc - dt * 1.8)
            self.prev_head_t = t
            self.prev_yaw = head_yaw
            self.prev_pitch = head_pitch

            trig["gf_wink_dx"] = self.triggers["gf_wink_dx"].update(wink_dx, t)
            trig["gf_wink_sx"] = self.triggers["gf_wink_sx"].update(wink_sx, t)
            trig["gf_surprise"] = self.triggers["gf_surprise"].update(surprise, t)
            trig["gf_frown"] = self.triggers["gf_frown"].update(frown, t)
            trig["gf_smile"] = self.triggers["gf_smile"].update(smile_score, t)
            trig["gf_mouth_o"] = self.triggers["gf_mouth_o"].update(mouth_o, t)
            trig["gf_kiss"] = self.triggers["gf_kiss"].update(kiss, t)
            trig["gf_smirk"] = self.triggers["gf_smirk"].update(smirk, t)
            trig["gf_nod"] = self.triggers["gf_nod"].update(self.pitch_osc, t)
            trig["gf_shake"] = self.triggers["gf_shake"].update(self.yaw_osc, t)
        else:
            self.reset_face()

        lean_x = 0.5
        body_energy = 0.0
        if pose_out and pose_out.get("detected"):
            core = pose_out["core"]
            adx = pose_out["arm_dx"]
            asx = pose_out["arm_sx"]
            ldx = pose_out["leg_dx"]
            lsx = pose_out["leg_sx"]
            joints = pose_out["joints"]
            torso_h = max(0.08, pose_out.get("torso_h", 0.25))
            lean_x = core.get("torso_lean", 0.5)

            arm_dx_up = clamp((adx["raise"] - 0.55) / 0.35, 0.0, 1.0) if adx["vis"] > 0.35 else 0.0
            arm_sx_up = clamp((asx["raise"] - 0.55) / 0.35, 0.0, 1.0) if asx["vis"] > 0.35 else 0.0
            arms_both = min(arm_dx_up, arm_sx_up)

            r_sh, l_sh, r_wri, l_wri = joints[1], joints[2], joints[5], joints[6]
            span_wri = abs(r_wri[0] - l_wri[0])
            sh_w = max(0.08, abs(r_sh[0] - l_sh[0]))
            dx_lvl = clamp(1.0 - abs(r_wri[1] - r_sh[1]) / (torso_h * 0.35), 0.0, 1.0)
            sx_lvl = clamp(1.0 - abs(l_wri[1] - l_sh[1]) / (torso_h * 0.35), 0.0, 1.0)
            tpose = min(dx_lvl, sx_lvl) * clamp((span_wri / sh_w - 1.9) / 0.9, 0.0, 1.0)

            hip_y_scr = pose_out.get("hip_mid_y", 0.65)
            if self.base_hip_y is None:
                self.base_hip_y = hip_y_scr
            else:
                self.base_hip_y = self.base_hip_y * 0.985 + hip_y_scr * 0.015

            jump_score = 0.0
            raw_energy = 0.0
            if self.prev_pose_t is not None and self.prev_joints is not None:
                dt = max(1e-3, min(0.2, t - self.prev_pose_t))
                vy_hip = (self.prev_hip_y - hip_y_scr) / dt
                jump_score = clamp((vy_hip - 0.22) / 0.32, 0.0, 1.0)
                mot_sum = 0.0
                for j_i in (1, 2, 5, 6, 9, 10):
                    if joints[j_i][2] > 0.35 and self.prev_joints[j_i][2] > 0.35:
                        mot_sum += math.hypot(joints[j_i][0] - self.prev_joints[j_i][0], joints[j_i][1] - self.prev_joints[j_i][1])
                raw_energy = clamp((mot_sum / dt) / 2.8, 0.0, 1.0)

            self.prev_pose_t = t
            self.prev_hip_y = hip_y_scr
            self.prev_joints = joints
            body_energy = clamp(self.body_energy_filter(raw_energy, t), 0.0, 1.0)

            squat_score = clamp((hip_y_scr - self.base_hip_y) / max(0.08, torso_h * 0.45), 0.0, 1.0) if ldx["vis"] > 0.30 else 0.0
            step_dx = clamp(((lsx["knee_y"] - ldx["knee_y"]) * -1.0 - 0.05) / 0.14, 0.0, 1.0) if (ldx["vis"] > 0.35 and lsx["vis"] > 0.35) else 0.0
            step_sx = clamp(((ldx["knee_y"] - lsx["knee_y"]) * -1.0 - 0.05) / 0.14, 0.0, 1.0) if (ldx["vis"] > 0.35 and lsx["vis"] > 0.35) else 0.0

            trig["gb_arm_dx_up"] = self.triggers["gb_arm_dx_up"].update(arm_dx_up, t)
            trig["gb_arm_sx_up"] = self.triggers["gb_arm_sx_up"].update(arm_sx_up, t)
            trig["gb_arms_both_up"] = self.triggers["gb_arms_both_up"].update(arms_both, t)
            trig["gb_tpose"] = self.triggers["gb_tpose"].update(tpose, t)
            trig["gb_jump"] = self.triggers["gb_jump"].update(jump_score, t)
            trig["gb_squat"] = self.triggers["gb_squat"].update(squat_score, t)
            trig["gb_step_dx"] = self.triggers["gb_step_dx"].update(step_dx, t)
            trig["gb_step_sx"] = self.triggers["gb_step_sx"].update(step_sx, t)
        else:
            self.reset_body()

        # =====================================================================
        # GESTURE SOCIAL MULTI-PERSONA & CONTATTO (Mani <-> Mani, Corpi, Spalle)
        # =====================================================================
        touch_links = []
        all_poses = pose_out.get("all_poses", []) if pose_out else []
        n_people = len(all_poses)
        sc_people_count = clamp(float(n_people) / 3.0, 0.0, 1.0)
        sc_hands_dist = 0.0
        sc_people_dist = 0.0

        high_five_score = 0.0
        fist_bump_score = 0.0
        hands_touch_score = 0.0
        shoulder_tap_score = 0.0
        head_pat_score = 0.0
        hug_score = 0.0

        # 1. Associa ogni mano alla propria persona (se >=2 corpi) oppure coppie distinte
        hand_owners = []
        aspect_ref = float(pose_out.get("aspect", 1.33)) if pose_out else (float(all_hands[0].get("aspect", 1.33)) if all_hands else 1.33)
        if len(all_poses) >= 2 and all_hands:
            for h in all_hands:
                px, py = h["palm"]["x"], h["palm"]["y"]
                best_p = -1
                best_d = 9.9
                for pi, pinfo in enumerate(all_poses):
                    pj = pinfo["joints"]
                    for wi in (5, 6):
                        if pj[wi][2] > 0.25:
                            dw = math.hypot((px - pj[wi][0]) * aspect_ref, py - pj[wi][1])
                            if dw < best_d:
                                best_d = dw
                                best_p = pi
                hand_owners.append(best_p if best_d < 0.35 else -1)
        else:
            # Solo close-up davanti alla camera: tratta ogni paio distinto di mani come interazione valida
            hand_owners = [i for i in range(len(all_hands))]

        if len(all_hands) >= 2:
            min_norm_d = 9.9
            best_pair = None
            for i in range(len(all_hands)):
                for j in range(i + 1, len(all_hands)):
                    # Quando ci sono 2+ corpi, privilegia mani di persone DIVERSE per social; in close-up tutte le coppie
                    same_body = (len(all_poses) >= 2 and hand_owners[i] >= 0 and hand_owners[i] == hand_owners[j])
                    ha, hb = all_hands[i], all_hands[j]
                    a_asp = float(ha.get("aspect", aspect_ref))
                    dist_m = math.hypot((ha["palm"]["x"] - hb["palm"]["x"]) * a_asp, ha["palm"]["y"] - hb["palm"]["y"])
                    scale_m = max(0.08, (float(ha.get("hand_scale", 0.14)) + float(hb.get("hand_scale", 0.14))) * 0.5)
                    norm_d = dist_m / scale_m
                    if not same_body and norm_d < min_norm_d:
                        min_norm_d = norm_d
                        best_pair = (ha, hb, norm_d)

                    if not same_body and norm_d <= 1.35:
                        touch_s = clamp((1.35 - norm_d) / 0.70, 0.0, 1.0)
                        hands_touch_score = max(hands_touch_score, touch_s)
                        sa = classify_hand_poses(ha)
                        sb = classify_hand_poses(hb)
                        fist_s = touch_s * min(sa.get("fist", 0.0), sb.get("fist", 0.0)) * 1.3
                        open_s = touch_s * min(sa.get("open", 0.0), sb.get("open", 0.0)) * 1.35
                        fist_bump_score = max(fist_bump_score, clamp(fist_s, 0.0, 1.0))
                        high_five_score = max(high_five_score, clamp(open_s, 0.0, 1.0))
                        kind = "fist" if fist_s > open_s and fist_s > 0.45 else ("high5" if open_s > 0.45 else "touch")
                        touch_links.append([round(ha["palm"]["x"], 4), round(ha["palm"]["y"], 4),
                                            round(hb["palm"]["x"], 4), round(hb["palm"]["y"], 4), kind])

            if best_pair is not None:
                sc_hands_dist = clamp((3.2 - min_norm_d) / 2.2, 0.0, 1.0)

        # 2. Contatto tra polsi/mani e spalle/testa/busti tra 2+ persone
        if len(all_poses) >= 2:
            min_torso_norm = 9.9
            for i in range(len(all_poses)):
                for j in range(i + 1, len(all_poses)):
                    pa, pb = all_poses[i], all_poses[j]
                    ja, jb = pa["joints"], pb["joints"]
                    ref_h = max(0.12, (pa["torso_h"] + pb["torso_h"]) * 0.5)
                    # Vicinanza busto <-> busto (Abbraccio)
                    dc = math.hypot((pa["center"][0] - pb["center"][0]) * aspect_ref, pa["center"][1] - pb["center"][1]) / ref_h
                    if dc < min_torso_norm:
                        min_torso_norm = dc
                    if dc < 1.15:
                        h_s = clamp((1.15 - dc) / 0.55, 0.0, 1.0)
                        hug_score = max(hug_score, h_s)
                        if h_s > 0.48:
                            touch_links.append([round(pa["center"][0], 4), round(pa["center"][1], 4),
                                                round(pb["center"][0], 4), round(pb["center"][1], 4), "hug"])

                    # Incrocio polso <-> spalla e polso <-> naso/testa in entrambe le direzioni
                    for src_j, dst_j in ((ja, jb), (jb, ja)):
                        for w_i in (5, 6):
                            if src_j[w_i][2] < 0.25:
                                continue
                            for sh_i in (1, 2):
                                if dst_j[sh_i][2] > 0.25:
                                    d_sh = math.hypot((src_j[w_i][0] - dst_j[sh_i][0]) * aspect_ref, src_j[w_i][1] - dst_j[sh_i][1]) / ref_h
                                    if d_sh < 0.50:
                                        sh_s = clamp((0.50 - d_sh) / 0.25, 0.0, 1.0)
                                        shoulder_tap_score = max(shoulder_tap_score, sh_s)
                                        if sh_s > 0.45:
                                            touch_links.append([round(src_j[w_i][0], 4), round(src_j[w_i][1], 4),
                                                                round(dst_j[sh_i][0], 4), round(dst_j[sh_i][1], 4), "tap"])
                            if dst_j[0][2] > 0.30:
                                d_hd = math.hypot((src_j[w_i][0] - dst_j[0][0]) * aspect_ref, src_j[w_i][1] - dst_j[0][1]) / ref_h
                                if d_hd < 0.48:
                                    hd_s = clamp((0.48 - d_hd) / 0.24, 0.0, 1.0)
                                    head_pat_score = max(head_pat_score, hd_s)
                                    if hd_s > 0.45:
                                        touch_links.append([round(src_j[w_i][0], 4), round(src_j[w_i][1], 4),
                                                            round(dst_j[0][0], 4), round(dst_j[0][1], 4), "head"])

            sc_people_dist = clamp((2.6 - min_torso_norm) / 1.7, 0.0, 1.0)

        dt_soc = max(0.0, min(0.25, t - self.last_social_t)) if self.last_social_t is not None else 0.0
        self.last_social_t = t
        if hands_touch_score >= 0.45:
            self.handshake_hold_s += dt_soc
        else:
            self.handshake_hold_s = max(0.0, self.handshake_hold_s - dt_soc * 2.5)
        handshake_score = clamp((self.handshake_hold_s - 0.15) / 0.30, 0.0, 1.0)

        trig["sc_high_five"] = self.triggers["sc_high_five"].update(high_five_score, t)
        trig["sc_fist_bump"] = self.triggers["sc_fist_bump"].update(fist_bump_score, t)
        trig["sc_hands_touch"] = self.triggers["sc_hands_touch"].update(hands_touch_score, t)
        trig["sc_handshake"] = self.triggers["sc_handshake"].update(handshake_score, t)
        trig["sc_shoulder_tap"] = self.triggers["sc_shoulder_tap"].update(shoulder_tap_score, t)
        trig["sc_head_pat"] = self.triggers["sc_head_pat"].update(head_pat_score, t)
        trig["sc_hug_close"] = self.triggers["sc_hug_close"].update(hug_score, t)

        return {
            "dx_conf": round(dx_conf, 3),
            "sx_conf": round(sx_conf, 3),
            "hands_speed": round(hands_speed, 3),
            "head_tilt": round(head_tilt, 3),
            "head_yaw": round(head_yaw, 3),
            "head_pitch": round(head_pitch, 3),
            "lean_x": round(lean_x, 3),
            "energy": round(body_energy, 3),
            "sc_hands_dist": round(sc_hands_dist, 3),
            "sc_people_dist": round(sc_people_dist, 3),
            "sc_people_count": round(sc_people_count, 3),
            "touch_links": touch_links[:6],
            "triggers": trig,
        }


def resolve_task_path(filename):
    script_dir = os.path.dirname(os.path.abspath(__file__))
    candidates = [
        os.path.join(script_dir, filename),
        os.path.join(LOG_DIR, "Resources", "mediapipe", filename),
        os.path.join(os.getcwd(), "Resources", "mediapipe", filename),
    ]
    for p in candidates:
        if os.path.exists(p):
            return p
    return candidates[0]


class _SimplePoseLM:
    __slots__ = ("x", "y", "z", "visibility")

    def __init__(self, x=0.5, y=0.5, z=0.0, visibility=0.0):
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)
        self.visibility = float(visibility)


class _NvAR_Point2f(ctypes.Structure):
    _fields_ = [("x", ctypes.c_float), ("y", ctypes.c_float)]


class _NvAR_Point3f(ctypes.Structure):
    _fields_ = [("x", ctypes.c_float), ("y", ctypes.c_float), ("z", ctypes.c_float)]


class _NvAR_Quaternion(ctypes.Structure):
    _fields_ = [("x", ctypes.c_float), ("y", ctypes.c_float), ("z", ctypes.c_float), ("w", ctypes.c_float)]


class _NvAR_Rect(ctypes.Structure):
    _fields_ = [("x", ctypes.c_float), ("y", ctypes.c_float), ("width", ctypes.c_float), ("height", ctypes.c_float)]


class _NvAR_BBoxes(ctypes.Structure):
    _fields_ = [("boxes", ctypes.POINTER(_NvAR_Rect)), ("num_boxes", ctypes.c_uint8), ("max_boxes", ctypes.c_uint8)]


class _NvCVImage(ctypes.Structure):
    _fields_ = [
        ("width", ctypes.c_uint32),
        ("height", ctypes.c_uint32),
        ("pitch", ctypes.c_int32),
        ("pixelFormat", ctypes.c_uint32),
        ("componentType", ctypes.c_uint32),
        ("pixelBytes", ctypes.c_uint8),
        ("componentBytes", ctypes.c_uint8),
        ("numComponents", ctypes.c_uint8),
        ("planar", ctypes.c_uint8),
        ("gpuMem", ctypes.c_uint8),
        ("colorspace", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8 * 2),
        ("pixels", ctypes.c_void_p),
        ("deletePtr", ctypes.c_void_p),
        ("deleteProc", ctypes.c_void_p),
        ("bufferBytes", ctypes.c_uint64),
    ]


class NvidiaMaxinePoseEngine:
    """
    Acceleratore GPU NVIDIA Maxine AR SDK (TensorRT FP16 su RTX Tensor Cores, ~2.7ms/frame).
    Cerca automaticamente le librerie NvAR/TensorRT in:
      1. %LOCALAPPDATA%/MiMOHub/ai_backends/nvidia_maxine (scaricate dallo Smart Installer)
      2. C:/Program Files/NVIDIA Corporation/NVIDIA AR SDK
      3. C:/Program Files/Derivative/TouchDesigner
    Converte i 34 keypoint 3D Maxine nei 33 landmark canonici MediaPipe Pose.
    """

    # Mappa (mp_idx -> nvar_idx) dai 34 keypoint NVIDIA Maxine AR ai 33 landmark MediaPipe
    MP_FROM_NVAR = {
        0: 15,   # nose
        2: 16,   # left_eye
        5: 17,   # right_eye
        7: 19,   # left_ear
        8: 18,   # right_ear
        11: 20,  # left_shoulder
        12: 21,  # right_shoulder
        13: 22,  # left_elbow
        14: 23,  # right_elbow
        15: 24,  # left_wrist
        16: 25,  # right_wrist
        17: 26,  # left_pinky
        18: 27,  # right_pinky
        19: 30,  # left_index
        20: 31,  # right_index
        21: 32,  # left_thumb
        22: 33,  # right_thumb
        23: 1,   # left_hip
        24: 2,   # right_hip
        25: 4,   # left_knee
        26: 5,   # right_knee
        27: 7,   # left_ankle
        28: 8,   # right_ankle
        29: 13,  # left_heel
        30: 14,  # right_heel
        31: 9,   # left_foot_index
        32: 10,  # right_foot_index
    }

    def __init__(self):
        self.available = False
        self.bin_dir = None
        self.models_dir = None
        self._nvcv = None
        self._dll = None
        self._handle = None
        self._model_dir_c = None
        self._cpu_img = None
        self._img_w = 0
        self._img_h = 0
        self._bboxes_arr = (_NvAR_Rect * 25)()
        self._bboxes = _NvAR_BBoxes(ctypes.cast(self._bboxes_arr, ctypes.POINTER(_NvAR_Rect)), 0, 25)
        self._kps2d = (_NvAR_Point2f * (34 * 8))()
        self._kps3d = (_NvAR_Point3f * (34 * 8))()
        self._ja = (_NvAR_Quaternion * (34 * 8))()
        self._kp_conf = (ctypes.c_float * (34 * 8))()
        self._bbox_conf = (ctypes.c_float * 25)()
        self._discover_sdk()

    def _discover_sdk(self):
        if os.name != "nt":
            return
        candidates = [
            (
                os.path.join(LOG_DIR, "ai_backends", "nvidia_maxine", "bin"),
                os.path.join(LOG_DIR, "ai_backends", "nvidia_maxine", "models"),
            ),
            (
                r"C:\Program Files\NVIDIA Corporation\NVIDIA AR SDK",
                r"C:\Program Files\NVIDIA Corporation\NVIDIA AR SDK\models",
            ),
            (
                r"C:\Program Files\Derivative\TouchDesigner\bin",
                r"C:\Program Files\Derivative\TouchDesigner\Config\Models",
            ),
        ]
        for b_dir, m_dir in candidates:
            nvar_p = os.path.join(b_dir, "nvARPose.dll")
            nvcv_p = os.path.join(b_dir, "NVCVImage.dll")
            if os.path.isfile(nvar_p) and os.path.isfile(nvcv_p) and os.path.isdir(m_dir):
                try:
                    os.add_dll_directory(b_dir)
                    os.environ["PATH"] = b_dir + os.pathsep + os.environ.get("PATH", "")
                    self._nvcv = ctypes.CDLL(nvcv_p)
                    self._nvcv.NvCVImage_Transfer.argtypes = [
                        ctypes.c_void_p, ctypes.c_void_p, ctypes.c_float, ctypes.c_void_p, ctypes.c_void_p
                    ]
                    self._dll = ctypes.CDLL(nvar_p)
                    self._dll.NvAR_SetString.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p]
                    self._dll.NvAR_SetU32.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint32]
                    self._dll.NvAR_SetS32.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int32]
                    self._dll.NvAR_SetF32Array.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.POINTER(ctypes.c_float), ctypes.c_int]
                    self._dll.NvAR_SetObject.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p, ctypes.c_ulong]
                    self.bin_dir = b_dir
                    self.models_dir = m_dir
                    self.available = True
                    log_msg(f"NVIDIA Maxine AR SDK (TensorRT RTX) rilevato in: {b_dir}")
                    return
                except Exception as e:
                    log_msg(f"Impossibile caricare DLL Maxine AR da {b_dir}: {e}")

    def _ensure_loaded(self, w, h):
        if not self.available:
            return False
        if self._handle is not None and self._img_w == w and self._img_h == h:
            return True
        self.close_handle()
        try:
            self._cpu_img = _NvCVImage()
            if self._nvcv.NvCVImage_Alloc(ctypes.byref(self._cpu_img), w, h, 5, 1, 0, 1, 1) != 0:
                self._cpu_img = None
                return False

            handle = ctypes.c_void_p()
            if self._dll.NvAR_Create(b"BodyPoseEstimation", ctypes.byref(handle)) != 0:
                return False

            self._model_dir_c = ctypes.c_char_p(self.models_dir.encode("utf-8"))
            self._dll.NvAR_SetString(handle, b"NvAR_Parameter_Config_ModelDir", self._model_dir_c)
            self._dll.NvAR_SetU32(handle, b"NvAR_Parameter_Config_GPU", 0)
            self._dll.NvAR_SetU32(handle, b"NvAR_Parameter_Config_Mode", 1)  # High-Performance FP16 TensorRT
            self._dll.NvAR_SetU32(handle, b"NvAR_Parameter_Config_BatchSize", 1)
            self._dll.NvAR_SetU32(handle, b"NvAR_Parameter_Config_Temporal", 1)
            self._dll.NvAR_SetU32(handle, b"NvAR_Parameter_Config_UseCudaGraph", 1)
            self._dll.NvAR_SetS32(handle, b"NvAR_Parameter_Input_Width", int(w))
            self._dll.NvAR_SetS32(handle, b"NvAR_Parameter_Input_Height", int(h))

            self._dll.NvAR_SetObject(handle, b"NvAR_Parameter_Input_Image", ctypes.byref(self._cpu_img), ctypes.sizeof(_NvCVImage))
            self._dll.NvAR_SetObject(handle, b"NvAR_Parameter_Output_BoundingBoxes", ctypes.byref(self._bboxes), ctypes.sizeof(_NvAR_BBoxes))
            self._dll.NvAR_SetF32Array(handle, b"NvAR_Parameter_Output_BoundingBoxesConfidence", self._bbox_conf, 25)
            self._dll.NvAR_SetObject(handle, b"NvAR_Parameter_Output_KeyPoints", ctypes.byref(self._kps2d), ctypes.sizeof(_NvAR_Point2f))
            self._dll.NvAR_SetObject(handle, b"NvAR_Parameter_Output_KeyPoints3D", ctypes.byref(self._kps3d), ctypes.sizeof(_NvAR_Point3f))
            self._dll.NvAR_SetObject(handle, b"NvAR_Parameter_Output_JointAngles", ctypes.byref(self._ja), ctypes.sizeof(_NvAR_Quaternion))
            self._dll.NvAR_SetF32Array(handle, b"NvAR_Parameter_Output_KeyPointsConfidence", self._kp_conf, 34)

            if self._dll.NvAR_Load(handle) != 0:
                self._dll.NvAR_Destroy(handle)
                return False

            self._handle = handle
            self._img_w = w
            self._img_h = h
            log_msg(f"NVIDIA Maxine BodyPoseEstimation TensorRT inizializzato ({w}x{h} su GPU 0).")
            return True
        except Exception as e:
            log_msg(f"Errore init NVIDIA Maxine Pose: {e}")
            self.close_handle()
            return False

    def detect_pose(self, rgb):
        h, w = rgb.shape[:2]
        if not self._ensure_loaded(w, h):
            return None
        try:
            bgr = cv2.cvtColor(rgb, cv2.COLOR_RGB2BGR)
            src_cpu = _NvCVImage()
            if self._nvcv.NvCVImage_Init(
                ctypes.byref(src_cpu), w, h, w * 3, bgr.ctypes.data_as(ctypes.c_void_p), 5, 1, 0, 0
            ) != 0:
                return None
            if self._nvcv.NvCVImage_Transfer(ctypes.byref(src_cpu), ctypes.byref(self._cpu_img), 1.0, None, None) != 0:
                return None
            self._bboxes.num_boxes = 0
            if self._dll.NvAR_Run(self._handle) != 0:
                return None

            n_boxes = int(self._bboxes.num_boxes)
            if n_boxes <= 0:
                return types.SimpleNamespace(pose_landmarks=[])

            inv_w = 1.0 / float(max(1, w))
            inv_h = 1.0 / float(max(1, h))
            lms_33 = [_SimplePoseLM(0.5, 0.5, 0.0, 0.0) for _ in range(33)]
            for mp_i, nv_i in self.MP_FROM_NVAR.items():
                pt2 = self._kps2d[nv_i]
                pt3 = self._kps3d[nv_i]
                conf = float(self._kp_conf[nv_i])
                lms_33[mp_i] = _SimplePoseLM(
                    clamp(pt2.x * inv_w, 0.0, 1.0),
                    clamp(pt2.y * inv_h, 0.0, 1.0),
                    pt3.z * 0.001,
                    clamp(conf, 0.0, 1.0),
                )
            return types.SimpleNamespace(pose_landmarks=[lms_33])
        except Exception:
            return None

    def close_handle(self):
        try:
            if self._handle is not None and self._dll is not None:
                self._dll.NvAR_Destroy(self._handle)
                self._handle = None
            if self._cpu_img is not None and self._nvcv is not None:
                self._nvcv.NvCVImage_Dealloc(ctypes.byref(self._cpu_img))
                self._cpu_img = None
        except Exception:
            pass


class AdaptiveHandVideoDetector:
    """
    Wrapper HandLandmarker singolo e persistente in RunningMode.VIDEO (num_hands=4).
    Mantiene il tracker temporale interno sempre agganciato senza mai resettare lo stato tra frame.
    """

    def __init__(self, task_path):
        self.det, self.err = self._make(task_path, 4)
        self.ready = self.det is not None
        self._ts = 0

    @staticmethod
    def _make(task_path, num_hands):
        if not os.path.exists(task_path):
            return None, f"Modello mani mancante: {os.path.basename(task_path)}"
        try:
            opts = vision.HandLandmarkerOptions(
                base_options=python.BaseOptions(model_asset_path=task_path),
                running_mode=vision.RunningMode.VIDEO,
                num_hands=num_hands,
                min_hand_detection_confidence=0.48,
                min_hand_presence_confidence=0.45,
                min_tracking_confidence=0.45,
            )
            return vision.HandLandmarker.create_from_options(opts), ""
        except Exception as e:
            return None, f"Errore HandLandmarker({num_hands}): {e}"

    def detect_for_video(self, mp_img, ts_ms):
        if not self.ready:
            return None
        self._ts = max(self._ts + 1, int(ts_ms))
        return self.det.detect_for_video(mp_img, self._ts)

    def close(self):
        if self.det is not None:
            try:
                self.det.close()
            except Exception:
                pass


class AdaptivePoseVideoDetector:
    """
    Wrapper PoseLandmarker singolo e persistente in RunningMode.VIDEO (num_poses=2).
    Mantiene continuo il lock temporale su persone vicine e multi-persona senza salti.
    """

    def __init__(self, task_path):
        self.det, self.err = self._make(task_path, 2)
        self.ready = self.det is not None
        self._ts = 0

    @staticmethod
    def _make(task_path, num_poses):
        if not os.path.exists(task_path):
            return None, f"Modello corpo mancante: {os.path.basename(task_path)}"
        try:
            opts = vision.PoseLandmarkerOptions(
                base_options=python.BaseOptions(model_asset_path=task_path),
                running_mode=vision.RunningMode.VIDEO,
                num_poses=num_poses,
                min_pose_detection_confidence=0.48,
                min_pose_presence_confidence=0.48,
                min_tracking_confidence=0.46,
            )
            return vision.PoseLandmarker.create_from_options(opts), ""
        except Exception as e:
            return None, f"Errore PoseLandmarker({num_poses}): {e}"

    def detect_for_video(self, mp_img, ts_ms):
        if not self.ready:
            return None
        self._ts = max(self._ts + 1, int(ts_ms))
        return self.det.detect_for_video(mp_img, self._ts)

    def close(self):
        if self.det is not None:
            try:
                self.det.close()
            except Exception:
                pass


def create_hand_detector(task_path):
    det = AdaptiveHandVideoDetector(task_path)
    return (det if det.ready else None), det.err


def create_face_detector(task_path):
    if not os.path.exists(task_path):
        return None, f"Modello viso mancante: {os.path.basename(task_path)}"
    try:
        opts = vision.FaceLandmarkerOptions(
            base_options=python.BaseOptions(model_asset_path=task_path),
            running_mode=vision.RunningMode.VIDEO,
            num_faces=1,
            min_face_detection_confidence=0.52,
            min_face_presence_confidence=0.50,
            min_tracking_confidence=0.50,
            output_face_blendshapes=True,
            output_facial_transformation_matrixes=False,
        )
        return vision.FaceLandmarker.create_from_options(opts), ""
    except Exception as e:
        return None, f"Errore FaceLandmarker: {e}"


def create_pose_detector(task_path):
    det = AdaptivePoseVideoDetector(task_path)
    return (det if det.ready else None), det.err


def main():
    port = 47810
    if len(sys.argv) > 1:
        try:
            port = int(sys.argv[1])
        except Exception:
            pass

    t_boot0 = time.perf_counter()
    log_msg(f"Worker MiMO Vision avviato (Fast Parallel Boot + Dual-SHM). PID={os.getpid()}, Port={port}")

    # Monitora processo padre su Windows per evitare worker orfani in caso di chiusura anomala
    parent_handle = None
    if os.name == "nt":
        try:
            k32 = ctypes.windll.kernel32
            parent_handle = k32.OpenProcess(0x00100000, False, os.getppid())
        except Exception:
            parent_handle = None

    hand_path = resolve_task_path("hand_landmarker.task")
    face_path = resolve_task_path("face_landmarker.task")
    pose_path = resolve_task_path("pose_landmarker_lite.task")

    pool = ThreadPoolExecutor(max_workers=3)
    fut_lh = pool.submit(create_hand_detector, hand_path)
    fut_lf = pool.submit(create_face_detector, face_path)
    fut_lp = pool.submit(create_pose_detector, pose_path)
    maxine_pose = NvidiaMaxinePoseEngine()

    hand_detector, hand_err = fut_lh.result()
    face_detector, face_err = fut_lf.result()
    pose_detector, pose_err = fut_lp.result()

    boot_ms = (time.perf_counter() - t_boot0) * 1000.0
    log_msg(f"Modelli pronti in {boot_ms:.0f}ms | {hand_err or 'Hands OK'} | {face_err or 'Face OK'} | {pose_err or 'Pose OK'}")

    tracker = HandSlotTracker()
    face_smoother = FaceSmootherState()
    pose_smoother = PoseSmootherState()
    gesture_engine = GestureEngine()

    shm_reader = Win32SharedFrameReader(port)
    res_writer = Win32SharedResultWriter(port)

    base_url = f"http://127.0.0.1:{port}"
    session = requests.Session()
    session.mount("http://", NoDelayHTTPAdapter())

    last_seq = -1
    last_ts_ms = 0
    face_ts_ms = 0
    infer_step = 0
    cached_face_out = {"detected": False}
    cached_pose_out = {"detected": False, "extra_poses": [], "all_poses": []}
    frame_cnt = 0
    fps_timer = time.perf_counter()
    current_fps = 0
    last_health_post = 0.0
    last_parent_chk = 0.0
    consecutive_conn_errors = 0

    def post_payload(payload):
        if res_writer.write_payload(payload):
            return
        session.post(
            f"{base_url}/data",
            data=json.dumps(payload, separators=(",", ":")),
            headers={"Content-Type": "application/json"},
            timeout=0.35,
        )

    # Notifica immediata a MiMO Hub appena i modelli sono pronti
    try:
        post_payload({
            "type": "vision_health",
            "source": "pc_mediapipe",
            "backend": "NVIDIA Maxine TensorRT (RTX) + MP Video" if maxine_pose.available else "MediaPipe VIDEO Tracking (60fps Priority)",
            "shm": shm_reader._try_attach(),
            "res_shm": res_writer._try_attach(),
            "ready": (hand_detector is not None or face_detector is not None or pose_detector is not None or maxine_pose.available),
            "hands_ready": hand_detector is not None,
            "face_ready": face_detector is not None,
            "pose_ready": (pose_detector is not None or maxine_pose.available),
            "error": "",
            "fps": 0,
            "inference_ms": 0.0,
        })
        last_health_post = time.perf_counter()
    except Exception:
        pass

    try:
        while True:
            try:
                now_s = time.perf_counter()
                if parent_handle and (now_s - last_parent_chk) >= 1.5:
                    last_parent_chk = now_s
                    if ctypes.windll.kernel32.WaitForSingleObject(parent_handle, 0) == 0:
                        log_msg("Processo padre terminato: chiusura pulita worker AI.")
                        break
                rgb = None
                img_w = 0
                img_h = 0
                enable_hands = True
                enable_face = False
                enable_pose = False
                mirror = True
                invert_sides = False
                kinematic_lead = True
                backend_mode = 0
                pinch_sens = 1.0

                shm_pkt = shm_reader.read_next_frame(last_seq, wait_ms=65)
                if shm_pkt is not None:
                    consecutive_conn_errors = 0
                    fl = shm_pkt["flags"]
                    enable_hands = (fl & 1) != 0
                    enable_face = (fl & 2) != 0
                    enable_pose = (fl & 4) != 0
                    mirror = (fl & 8) != 0
                    invert_sides = (fl & 16) != 0
                    # Se il chiamante (es. vecchio test SHM) non imposta bit >=256, mantieni kinematic_lead=True
                    kinematic_lead = ((fl & 256) != 0) if (fl >= 256) else True
                    backend_mode = (fl >> 9) & 3
                    pinch_sens = clamp(shm_pkt.get("pinch_sens", 1.0), 0.65, 1.60)
                    if shm_pkt["has_new"]:
                        last_seq = shm_pkt["seq"]
                        rgb = shm_pkt["rgb"]
                        img_w = shm_pkt["w"]
                        img_h = shm_pkt["h"]
                else:
                    r = session.get(f"{base_url}/frame.jpg?last={last_seq}", timeout=0.6)
                    consecutive_conn_errors = 0
                    hdrs = r.headers
                    enable_hands = hdrs.get("X-MiMO-Hands", "1") != "0"
                    enable_face = hdrs.get("X-MiMO-Face", "0") == "1"
                    enable_pose = hdrs.get("X-MiMO-Pose", "0") == "1"
                    mirror = hdrs.get("X-MiMO-Mirror", "1") != "0"
                    invert_sides = hdrs.get("X-MiMO-InvertSides", "0") == "1"
                    kinematic_lead = hdrs.get("X-MiMO-Lead", "1") != "0"
                    try:
                        backend_mode = int(hdrs.get("X-MiMO-Backend", "0"))
                    except Exception:
                        backend_mode = 0
                    try:
                        pinch_sens = float(hdrs.get("X-MiMO-PinchSens", "1.0"))
                    except Exception:
                        pinch_sens = 1.0

                    if r.status_code == 200 and len(r.content) > 0:
                        seq_str = hdrs.get("X-Frame-Seq", "-1")
                        seq = int(seq_str) if seq_str.lstrip("-").isdigit() else (last_seq + 1)
                        if seq != last_seq:
                            last_seq = seq
                            np_arr = np.frombuffer(r.content, np.uint8)
                            bgr = cv2.imdecode(np_arr, cv2.IMREAD_COLOR)
                            if bgr is not None:
                                img_h, img_w = bgr.shape[:2]
                                rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)

                if not enable_hands:
                    for sl in tracker.slots.values():
                        sl.active = False
                        sl.lost_frames = 0
                        sl.last_data = None
                        sl.smoother.reset_filters()
                    gesture_engine.reset_hands()
                if not enable_face:
                    face_smoother.reset()
                    gesture_engine.reset_face()
                    cached_face_out = {"detected": False}
                if not enable_pose:
                    pose_smoother.reset()
                    gesture_engine.reset_body()
                    cached_pose_out = {"detected": False, "extra_poses": [], "all_poses": []}
                if not enable_hands and not enable_pose:
                    gesture_engine.reset_social()

                use_maxine_pose = (backend_mode == 1) and maxine_pose.available
                active_backend_label = (
                    "NVIDIA Maxine TensorRT (RTX) + MP Video"
                    if use_maxine_pose
                    else "MediaPipe VIDEO Tracking (Dual-SHM)"
                )

                err_parts = [e for e in (
                    hand_err if enable_hands else "",
                    face_err if enable_face else "",
                    pose_err if (enable_pose and not use_maxine_pose) else "",
                ) if e]
                status_err = " | ".join(err_parts)

                if rgb is not None and img_w > 0 and img_h > 0:
                    if enable_pose and use_maxine_pose:
                        maxine_pose._ensure_loaded(img_w, img_h)
                    t_inf0 = time.perf_counter()
                    mp_img = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb)

                    ts_ms = int(now_s * 1000.0)
                    if ts_ms <= last_ts_ms:
                        ts_ms = last_ts_ms + 1
                    last_ts_ms = ts_ms
                    infer_step += 1

                    # Priorita' 60fps sulle Mani: le mani girano al 100% dei frame;
                    # quando tutti e 3 i moduli sono attivi su CPU, Volto e Corpo si alternano dopo il primo frame.
                    all_three_cpu = (enable_hands and enable_face and enable_pose and not use_maxine_pose and infer_step > 1)
                    run_face_now = enable_face and (not all_three_cpu or (infer_step % 2 == 0))
                    run_pose_now = enable_pose and (not all_three_cpu or (infer_step % 2 == 1))

                    fut_h = pool.submit(hand_detector.detect_for_video, mp_img, ts_ms) if (enable_hands and hand_detector is not None) else None
                    fut_f = None
                    if run_face_now and face_detector is not None:
                        face_ts_ms = max(face_ts_ms + 1, ts_ms)
                        fut_f = pool.submit(face_detector.detect_for_video, mp_img, face_ts_ms)

                    fut_p = None
                    if run_pose_now:
                        if use_maxine_pose:
                            def _run_pose_gpu_or_cpu():
                                r_gpu = maxine_pose.detect_pose(rgb)
                                if r_gpu is not None and getattr(r_gpu, "pose_landmarks", None):
                                    return r_gpu
                                return pose_detector.detect_for_video(mp_img, ts_ms) if pose_detector is not None else r_gpu
                            fut_p = pool.submit(_run_pose_gpu_or_cpu)
                        elif pose_detector is not None:
                            fut_p = pool.submit(pose_detector.detect_for_video, mp_img, ts_ms)

                    face_out = cached_face_out if enable_face else {"detected": False}
                    if fut_f is not None:
                        f_res = fut_f.result()
                        face_out = extract_face_metrics(f_res, mirror, invert_sides, now_s, face_smoother)
                        cached_face_out = face_out

                    pose_out = cached_pose_out if enable_pose else {"detected": False, "extra_poses": [], "all_poses": []}
                    if fut_p is not None:
                        p_res = fut_p.result()
                        if p_res is not None:
                            pose_out = extract_pose_metrics(p_res, mirror, invert_sides, img_w, img_h, now_s, pose_smoother)
                            cached_pose_out = pose_out

                    body_center_x = 0.5
                    if face_out.get("detected") and isinstance(face_out.get("head"), dict) and "center_x" in face_out["head"]:
                        body_center_x = float(face_out["head"]["center_x"])
                    elif pose_out.get("detected") and pose_out.get("joints"):
                        body_center_x = float(pose_out["joints"][0][0])

                    hands_out = []
                    all_hands = []
                    extra_hands = []
                    if fut_h is not None:
                        h_res = fut_h.result()
                        raw_dets = []
                        if h_res and h_res.hand_landmarks:
                            for h_idx, raw_lms in enumerate(h_res.hand_landmarks):
                                mp_cat = "Left"
                                score = 0.75
                                if h_res.handedness and len(h_res.handedness) > h_idx and len(h_res.handedness[h_idx]) > 0:
                                    mp_cat = h_res.handedness[h_idx][0].category_name
                                    score = float(h_res.handedness[h_idx][0].score)

                                native_side = resolve_hand_side(mp_cat, mirror, invert_sides)

                                cx = (raw_lms[0].x + raw_lms[5].x + raw_lms[9].x + raw_lms[17].x) * 0.25
                                cy = (raw_lms[0].y + raw_lms[5].y + raw_lms[9].y + raw_lms[17].y) * 0.25
                                raw_dets.append({
                                    "raw_lms": raw_lms,
                                    "pos": (cx, cy),
                                    "native_side": native_side,
                                    "score": score,
                                })
                        hands_out, all_hands, extra_hands = tracker.update(
                            raw_dets,
                            img_w,
                            img_h,
                            pinch_sens,
                            now_s,
                            kinematic_lead=kinematic_lead,
                            pose_out=pose_out,
                            body_center_x=body_center_x,
                            right_is_high_x=(bool(mirror) != bool(invert_sides)),
                        )

                    gest_out = gesture_engine.update(hands_out, all_hands, face_out, pose_out, now_s)
                    # Rimuovi helper interno pesante prima di serializzare JSON
                    if "all_poses" in pose_out:
                        pose_out = dict(pose_out)
                        pose_out.pop("all_poses", None)

                    inf_ms = (time.perf_counter() - t_inf0) * 1000.0

                    frame_cnt += 1
                    if (now_s - fps_timer) >= 1.0:
                        current_fps = int(round(frame_cnt / (now_s - fps_timer)))
                        frame_cnt = 0
                        fps_timer = now_s

                    payload = {
                        "type": "vision_data",
                        "source": "pc_mediapipe",
                        "backend": active_backend_label,
                        "shm": (shm_reader._shm is not None),
                        "res_shm": (res_writer._shm is not None),
                        "ready": (hand_detector is not None or face_detector is not None or pose_detector is not None or use_maxine_pose),
                        "hands_ready": hand_detector is not None,
                        "face_ready": face_detector is not None,
                        "pose_ready": (pose_detector is not None or use_maxine_pose),
                        "error": status_err,
                        "fps": max(1, current_fps) if (hands_out or face_out.get("detected") or pose_out.get("detected")) else current_fps,
                        "inference_ms": round(inf_ms, 1),
                        "hands": hands_out,
                        "extra_hands": extra_hands,
                        "face": face_out,
                        "pose": pose_out,
                        "gestures": gest_out,
                    }
                    post_payload(payload)
                    last_health_post = now_s
                    continue

                if (now_s - last_health_post) >= 0.65:
                    last_health_post = now_s
                    post_payload({
                        "type": "vision_health",
                        "source": "pc_mediapipe",
                        "backend": active_backend_label,
                        "shm": (shm_reader._shm is not None),
                        "res_shm": (res_writer._shm is not None),
                        "ready": (hand_detector is not None or face_detector is not None or pose_detector is not None or use_maxine_pose),
                        "hands_ready": hand_detector is not None,
                        "face_ready": face_detector is not None,
                        "pose_ready": (pose_detector is not None or use_maxine_pose),
                        "error": status_err,
                        "fps": current_fps,
                        "inference_ms": 0.0,
                    })
                if shm_pkt is None:
                    time.sleep(0.006)

            except requests.exceptions.RequestException:
                consecutive_conn_errors += 1
                if consecutive_conn_errors > 120:
                    log_msg("Server HTTP MiMO Hub chiuso: arresto worker.")
                    break
                time.sleep(0.08)
            except Exception as e:
                log_msg(f"Eccezione ciclo worker: {e}")
                time.sleep(0.08)
    finally:
        if parent_handle and os.name == "nt":
            try:
                ctypes.windll.kernel32.CloseHandle(parent_handle)
            except Exception:
                pass
        pool.shutdown(wait=False)
        shm_reader.close()
        res_writer.close()
        maxine_pose.close_handle()
        if hand_detector is not None:
            hand_detector.close()
        if face_detector is not None:
            face_detector.close()
        if pose_detector is not None:
            pose_detector.close()


if __name__ == "__main__":
    main()
