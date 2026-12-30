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
LOG_DIR = os.path.join(os.environ.get("LOCALAPPDATA", os.path.expanduser("~")), "MiMOHub")
os.makedirs(LOG_DIR, exist_ok=True)
LOG_FILE = os.path.join(LOG_DIR, "worker.log")


def _early_log(msg):
    try:
        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(f"[{time.strftime('%H:%M:%S')}] {msg}\n")
    except Exception:
        pass


try:
    import cv2
    import numpy as np
    import mediapipe as mp
    from mediapipe.tasks import python
    from mediapipe.tasks.python import vision
except Exception:
    import traceback
    _early_log("FATAL IMPORT ERROR:\n" + traceback.format_exc())
    raise

SHM_MAGIC = 0x4D494D32  # "MIM2" (legacy single-slot 32B)
SHM_MAGIC_V3 = 0x4D494D33  # "MIM3" (Ping-Pong 2-slot + capture_ts_us 48B)
SHM_HEADER_FMT = "<8I"
SHM_HEADER_SIZE = 32
SHM_HEADER_V3_FMT = "<8IQII"
SHM_HEADER_V3_SIZE = 48
SHM_SLOT_BYTES = 1280 * 960 * 3
SHM_MAX_BYTES = SHM_HEADER_V3_SIZE + 2 * SHM_SLOT_BYTES

RES_SHM_MAGIC = 0x4D495253  # "MIRS"
RES_SHM_HEADER_FMT = "<4I"
RES_SHM_HEADER_SIZE = 16
RES_SHM_MAX_BYTES = 65536

BIN_SHM_MAGIC = 0x4D495242  # "MIRB"
BIN_SHM_HEADER_FMT = "<IIHHQffBBBB"  # 32 bytes
BIN_HAND_FMT = "<BBBBffffffff5f4f4f63f"  # 340 bytes
BIN_SHM_PACKET_SIZE = 32 + 2 * 340  # 712 bytes
BIN_SHM_MAX_BYTES = 4096


def log_msg(msg):
    try:
        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(f"[{time.strftime('%H:%M:%S')}] {msg}\n")
    except Exception:
        pass


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else (hi if v > hi else v)


def _get_http_session(state_dict):
    """Importa `requests` in modo lazy e crea una sessione TCP_NODELAY solo se serve il fallback HTTP."""
    sess = state_dict.get("session")
    if sess is not None:
        return sess
    import requests as _req
    from requests.adapters import HTTPAdapter as _HTTPAdapter

    class _NoDelayHTTPAdapter(_HTTPAdapter):
        def init_poolmanager(self, *args, **kwargs):
            kwargs["socket_options"] = [
                (socket.IPPROTO_TCP, socket.TCP_NODELAY, 1),
            ]
            return super().init_poolmanager(*args, **kwargs)

    sess = _req.Session()
    sess.mount("http://", _NoDelayHTTPAdapter())
    state_dict["session"] = sess
    return sess


def _is_request_exception(exc):
    req_mod = sys.modules.get("requests")
    if req_mod is None:
        return False
    return isinstance(exc, req_mod.exceptions.RequestException)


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
            if magic not in (SHM_MAGIC, SHM_MAGIC_V3):
                mm.close()
                return False
            self._shm = mm
            h_evt = self._kernel32.OpenEventW(SYNCHRONIZE, False, f"MiMO_Vision_Evt_{self.port}")
            self._evt = h_evt if h_evt else None
            ver = "MIM3 Ping-Pong" if magic == SHM_MAGIC_V3 else "MIM2"
            log_msg(f"SharedMemory frame bridge agganciato (MiMO_Vision_SHM_{self.port}, {ver}).")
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
                    magic, seq, w, h, flags, pinch_x1000, pack_a, pack_b = struct.unpack_from(SHM_HEADER_FMT, self._shm, 0)
                    return {
                        "seq": seq, "has_new": False, "flags": flags,
                        "pinch_sens": pinch_x1000 / 1000.0,
                        "pack_a": pack_a, "pack_b": pack_b,
                    }

            magic, seq_a, w, h, flags, pinch_x1000, pack_a, pack_b = struct.unpack_from(SHM_HEADER_FMT, self._shm, 0)
            if magic == SHM_MAGIC_V3:
                _, seq_a, w, h, flags, pinch_x1000, pack_a, pack_b, cap_ts_us, active_slot, slot_stride = struct.unpack_from(SHM_HEADER_V3_FMT, self._shm, 0)
                if w <= 0 or h <= 0 or w > 1280 or h > 960 or slot_stride <= 0:
                    return {
                        "seq": last_seq, "has_new": False, "flags": flags,
                        "pinch_sens": pinch_x1000 / 1000.0,
                        "pack_a": pack_a, "pack_b": pack_b,
                        "capture_ts_us": cap_ts_us,
                    }
                slot_idx = active_slot & 1
                nbytes = w * h * 3
                offset = SHM_HEADER_V3_SIZE + slot_idx * slot_stride
                if offset + nbytes > SHM_MAX_BYTES:
                    return None
                # Lettura diretta dallo slot Ping-Pong attivo: zero collisioni e zero retry copy!
                rgb_copy = np.frombuffer(self._shm, dtype=np.uint8, count=nbytes, offset=offset).copy()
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
                    "pack_a": pack_a,
                    "pack_b": pack_b,
                    "capture_ts_us": cap_ts_us,
                }

            if magic != SHM_MAGIC or w <= 0 or h <= 0 or w > 1280 or h > 960:
                return {
                    "seq": last_seq, "has_new": False, "flags": flags,
                    "pinch_sens": pinch_x1000 / 1000.0,
                    "pack_a": pack_a, "pack_b": pack_b,
                    "capture_ts_us": 0,
                }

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
                "pack_a": pack_a,
                "pack_b": pack_b,
                "capture_ts_us": 0,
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


class Win32BinaryHandSeqlockWriter:
    """
    Scrittore binario zero-JSON protetto da Seqlock atomico (712 byte fissi in MiMO_Vision_BinSHM_<port>).
    Permette a C++ di leggere entrambe le mani, velocita' vx/vy (per interpolazione Hermite 60-144 Hz),
    flessioni dita, pinch e tutti i 21+21 landmark in <0.002 ms con zero allocazioni heap.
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
            h_map = self._kernel32.OpenFileMappingW(FILE_MAP_WRITE, False, f"MiMO_Vision_BinSHM_{self.port}")
            if not h_map:
                return False
            self._kernel32.CloseHandle(h_map)
            mm = mmap.mmap(-1, BIN_SHM_MAX_BYTES, tagname=f"MiMO_Vision_BinSHM_{self.port}", access=mmap.ACCESS_WRITE)
            self._shm = mm
            h_evt = self._kernel32.OpenEventW(EVENT_MODIFY_STATE, False, f"MiMO_Vision_ResEvt_{self.port}")
            self._evt = h_evt if h_evt else None
            log_msg(f"Binary Seqlock bridge agganciato (MiMO_Vision_BinSHM_{self.port}, {BIN_SHM_PACKET_SIZE}B zero-JSON).")
            return True
        except Exception:
            self._shm = None
            return False

    @staticmethod
    def _pack_hand_slot(hand_dict, vel_xy):
        if hand_dict is None:
            return struct.pack(BIN_HAND_FMT, 0, 0, 0, 0, *([0.0] * 80))
        palm = hand_dict.get("palm", {})
        flex = hand_dict.get("finger_flex", [0.0] * 5)
        pinches = hand_dict.get("pinches", [0.0] * 4)
        p_act = hand_dict.get("pinch_active", [False] * 4)
        p_vel = hand_dict.get("pinch_vel", [0.8] * 4)
        lms = hand_dict.get("landmarks", [])
        mask = 0
        for i in range(min(4, len(p_act))):
            if p_act[i]:
                mask |= (1 << i)
        flat_lms = [0.0] * 63
        for i in range(min(21, len(lms))):
            pt = lms[i]
            flat_lms[i * 3 + 0] = float(pt[0])
            flat_lms[i * 3 + 1] = float(pt[1])
            flat_lms[i * 3 + 2] = float(pt[2]) if len(pt) > 2 else 0.0
        flex5 = [float(flex[i]) if i < len(flex) else 0.0 for i in range(5)]
        pin4 = [float(pinches[i]) if i < len(pinches) else 0.0 for i in range(4)]
        vel4 = [float(p_vel[i]) if i < len(p_vel) else 0.8 for i in range(4)]
        return struct.pack(
            BIN_HAND_FMT,
            1,
            min(255, int(hand_dict.get("lost_frames", 0))),
            mask,
            0,
            float(hand_dict.get("confidence", 0.9)),
            float(palm.get("x", 0.5)),
            float(palm.get("y", 0.5)),
            float(palm.get("z", 0.5)),
            float(vel_xy[0]),
            float(vel_xy[1]),
            float(hand_dict.get("fist", 0.0)),
            float(hand_dict.get("tilt", 0.5)),
            *flex5,
            *pin4,
            *vel4,
            *flat_lms,
        )

    def write_hands(self, hands_out, right_vel, left_vel, fps, inf_ms, flags, backend_id=0):
        if not self._try_attach():
            return False
        try:
            by_side = {h.get("handedness"): h for h in (hands_out or [])}
            r_bytes = self._pack_hand_slot(by_side.get("Right"), right_vel)
            l_bytes = self._pack_hand_slot(by_side.get("Left"), left_vel)

            # Seqlock write protocol: odd during write -> even when complete
            self._seq = (self._seq + 2) & 0x7FFFFFFE
            if self._seq == 0:
                self._seq = 2
            odd_seq = self._seq - 1
            even_seq = self._seq
            ts_us = int(time.perf_counter_ns() // 1000)

            struct.pack_into("<II", self._shm, 0, BIN_SHM_MAGIC, odd_seq)
            struct.pack_into(
                BIN_SHM_HEADER_FMT, self._shm, 0,
                BIN_SHM_MAGIC, odd_seq, 1, int(flags) & 0xFFFF,
                ts_us, float(fps), float(inf_ms), int(backend_id) & 0xFF, 0, 0, 0,
            )
            self._shm.seek(32)
            self._shm.write(r_bytes)
            self._shm.write(l_bytes)
            struct.pack_into("<I", self._shm, 4, even_seq)
            if self._evt:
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

    def __call__(self, x, t, lead_s=0.0, max_lead_delta=0.06):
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
        if lead_s > 0.0 and abs(dx_hat) > 0.45:
            lead_delta = clamp(dx_hat * lead_s, -max_lead_delta, max_lead_delta)
            return x_hat + lead_delta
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
        # min_cutoff=2.4 elimina micro-sfarfallio da fermo; beta=24.0 azzera il ritardo nei movimenti rapidi
        self.lm_filters = [
            [OneEuroFilter(2.4, 24.0), OneEuroFilter(2.4, 24.0), OneEuroFilter(2.0, 4.5)]
            for _ in range(21)
        ]
        self.pinch_dist_filters = [OneEuroFilter(10.0, 28.0) for _ in range(4)]
        self.flex_filters = [OneEuroFilter(5.5, 8.0) for _ in range(5)]
        self.tilt_filter = OneEuroFilter(3.8, 4.0)
        self.fist_filter = OneEuroFilter(4.8, 5.5)
        self.pinch_triggers = [
            HysteresisTrigger(on_thresh=0.35, off_thresh=0.47, cooldown_s=0.045, invert=True),
            HysteresisTrigger(on_thresh=0.35, off_thresh=0.47, cooldown_s=0.045, invert=True),
            HysteresisTrigger(on_thresh=0.35, off_thresh=0.47, cooldown_s=0.045, invert=True),
            HysteresisTrigger(on_thresh=0.37, off_thresh=0.49, cooldown_s=0.045, invert=True),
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


class _SimpleLM:
    __slots__ = ("x", "y", "z")

    def __init__(self, x, y, z=0.0):
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)


class Kalman2D:
    """Filtro di Kalman 2D leggero (stato x, y, vx, vy) senza allocazioni NumPy."""

    def __init__(self, r_meas=0.0004, q_pos=0.0002, q_vel=0.18):
        self.r_meas = float(r_meas)
        self.q_pos = float(q_pos)
        self.q_vel = float(q_vel)
        self.reset()

    def reset(self):
        self.initialized = False
        self.x = 0.5
        self.y = 0.5
        self.vx = 0.0
        self.vy = 0.0
        self.t_last = None
        # Covarianza disaccoppiata 2x2 [p_pp, p_pv, p_vv] per asse X e Y
        self.px = [0.02, 0.0, 1.0]
        self.py = [0.02, 0.0, 1.0]

    def _predict_axis(self, pos, vel, cov, dt, damping):
        pos_p = pos + vel * dt
        vel_p = vel * (math.exp(-damping * dt) if damping > 0.0 else 1.0)
        p00, p01, p11 = cov
        np00 = p00 + 2.0 * dt * p01 + (dt * dt) * p11 + self.q_pos * dt
        np01 = p01 + dt * p11
        np11 = p11 + self.q_vel * dt
        cov[0], cov[1], cov[2] = np00, np01, np11
        return pos_p, vel_p

    def _update_axis(self, pos, vel, cov, meas):
        p00, p01, p11 = cov
        s = p00 + self.r_meas
        if s <= 1e-9:
            return meas, vel
        k0 = p00 / s
        k1 = p01 / s
        innov = meas - pos
        pos_u = pos + k0 * innov
        vel_u = clamp(vel + k1 * innov, -4.5, 4.5)
        cov[0] = (1.0 - k0) * p00
        cov[1] = (1.0 - k0) * p01
        cov[2] = max(1e-5, p11 - k1 * p01)
        return pos_u, vel_u

    def predict(self, dt, damping=0.0):
        if not self.initialized:
            return self.x, self.y
        dt = clamp(float(dt), 1e-3, 0.25)
        self.x, self.vx = self._predict_axis(self.x, self.vx, self.px, dt, damping)
        self.y, self.vy = self._predict_axis(self.y, self.vy, self.py, dt, damping)
        self.x = clamp(self.x, 0.0, 1.0)
        self.y = clamp(self.y, 0.0, 1.0)
        return self.x, self.y

    def update(self, mx, my, t):
        mx = clamp(float(mx), 0.0, 1.0)
        my = clamp(float(my), 0.0, 1.0)
        if not self.initialized or self.t_last is None:
            self.initialized = True
            self.x, self.y = mx, my
            self.vx, self.vy = 0.0, 0.0
            self.t_last = float(t)
            self.px = [0.005, 0.0, 0.5]
            self.py = [0.005, 0.0, 0.5]
            return self.x, self.y
        dt = clamp(float(t) - self.t_last, 1e-3, 0.25)
        self.t_last = float(t)
        self.x, self.vx = self._predict_axis(self.x, self.vx, self.px, dt, 0.0)
        self.y, self.vy = self._predict_axis(self.y, self.vy, self.py, dt, 0.0)
        self.x, self.vx = self._update_axis(self.x, self.vx, self.px, mx)
        self.y, self.vy = self._update_axis(self.y, self.vy, self.py, my)
        return self.x, self.y

    def pos_at(self, t):
        if not self.initialized or self.t_last is None:
            return self.x, self.y
        dt = clamp(float(t) - self.t_last, 0.0, 0.20)
        return clamp(self.x + self.vx * dt, 0.0, 1.0), clamp(self.y + self.vy * dt, 0.0, 1.0)

    def speed(self):
        return math.hypot(self.vx, self.vy)


def _palm_clarity(raw_lms, hand_scale):
    """Stima [0..1] quanto il palmo e' frontale rispetto alla camera (0 = mano di taglio)."""
    if not raw_lms or len(raw_lms) < 18:
        return 0.5
    v1x = raw_lms[5].x - raw_lms[0].x
    v1y = raw_lms[5].y - raw_lms[0].y
    v2x = raw_lms[17].x - raw_lms[0].x
    v2y = raw_lms[17].y - raw_lms[0].y
    cross = abs(v1x * v2y - v1y * v2x)
    ref = max(1e-4, float(hand_scale) * float(hand_scale))
    return clamp((cross / ref) / 0.35, 0.0, 1.0)


def _is_near_edge(pos, margin_x=0.10, margin_y=0.08):
    return (pos[0] < margin_x or pos[0] > (1.0 - margin_x) or pos[1] < margin_y or pos[1] > (1.0 - margin_y))


class HandSlot:
    def __init__(self, side):
        self.side = side
        self.active = False
        self.pos = (0.5, 0.5)
        self.vel = (0.0, 0.0)
        self.kf = Kalman2D()
        self.opp_votes = 0
        self.lost_frames = 0
        self.locked_frames = 0
        self.last_seen_t = 0.0
        self.last_update_t = 0.0
        self.hand_scale = 0.15
        self.exit_pos = None
        self.exit_t = 0.0
        self.exit_edge = False
        # Center Dropout Memory (2.0s su tutto il frame, non solo ai bordi)
        self.last_known_pos = None
        self.last_known_vel = (0.0, 0.0)
        self.last_known_scale = 0.15
        self.last_lost_t = -10.0
        # Stato Optical Flow PyrLK bridge per movimenti rapidi/motion blur
        self.flow_points = None
        self.flow_pos = None
        self.flow_delta = (0.0, 0.0)
        self.flow_ok = False
        self.flow_still_frames = 0
        self.palm_color_rgb = None
        # Stato riaggancio morbido post-blackout (0.00ms / 0% effetto nel tracking normale!)
        self.reacq_blend_frames = 0
        self.reacq_offset = (0.0, 0.0)
        # OC-SORT Observation-Centric anchors (aggiornati SOLO su detection reali, mai su coasting)
        self.last_obs_pos = None
        self.last_obs_t = -10.0
        self.last_data = None
        self.smoother = HandSmootherState()

    def predicted_pos(self, t=None):
        if self.kf.initialized and t is not None:
            return self.kf.pos_at(t)
        return (
            clamp(self.pos[0] + self.vel[0] * 0.04, 0.0, 1.0),
            clamp(self.pos[1] + self.vel[1] * 0.04, 0.0, 1.0),
        )

    def reset_state(self, clear_memory=False):
        self.active = False
        self.lost_frames = 0
        self.locked_frames = 0
        self.vel = (0.0, 0.0)
        self.opp_votes = 0
        self.flow_points = None
        self.flow_pos = None
        self.flow_delta = (0.0, 0.0)
        self.flow_ok = False
        self.flow_still_frames = 0
        self.palm_color_rgb = None
        self.reacq_blend_frames = 0
        self.reacq_offset = (0.0, 0.0)
        self.last_obs_pos = None
        self.last_obs_t = -10.0
        self.last_data = None
        self.kf.reset()
        self.smoother.reset_filters()
        if clear_memory:
            self.exit_pos = None
            self.exit_t = 0.0
            self.exit_edge = False
            self.last_known_pos = None
            self.last_known_vel = (0.0, 0.0)
            self.last_lost_t = -10.0


def _pose_wrist_anchor(raw_lms, pose_out):
    """Restituisce ('Right'|'Left', conf) combinando distanza Polso Pose e coseno direttore Avambraccio->Mano."""
    if not pose_out or not pose_out.get("detected") or not raw_lms or len(raw_lms) < 10:
        return None, 0.0
    joints = pose_out.get("joints")
    if not joints or len(joints) < 7:
        return None, 0.0
    r_elb, l_elb = joints[3], joints[4]
    r_wri, l_wri = joints[5], joints[6]
    wx, wy = raw_lms[0].x, raw_lms[0].y
    hx, hy = raw_lms[9].x - wx, raw_lms[9].y - wy
    hn = math.hypot(hx, hy) + 1e-6
    hx /= hn
    hy /= hn

    def _side_cost(elb, wri):
        if len(wri) < 3 or wri[2] <= 0.30:
            return 9.9
        d = math.hypot(wx - wri[0], wy - wri[1])
        if d > 0.22:
            return 9.9
        align_pen = 0.0
        if len(elb) >= 3 and elb[2] > 0.28:
            fx, fy = wri[0] - elb[0], wri[1] - elb[1]
            fn = math.hypot(fx, fy)
            if fn > 0.025:
                dot = (fx * hx + fy * hy) / fn
                # Se avambraccio e asse mano puntano nella stessa direzione dot ~= +1
                align_pen = (1.0 - dot) * 0.08
        return d + align_pen

    c_r = _side_cost(r_elb, r_wri)
    c_l = _side_cost(l_elb, l_wri)
    if c_r < 0.20 and (c_r + 0.035) < c_l:
        return "Right", clamp(1.0 - c_r * 3.2, 0.35, 1.0)
    if c_l < 0.20 and (c_l + 0.035) < c_r:
        return "Left", clamp(1.0 - c_l * 3.2, 0.35, 1.0)
    return None, 0.0


def _nms_hand_dets(raw_dets):
    """NMS geometrico anti-duplicato: elimina detection fantasma sovrapposte sulla stessa mano fisica."""
    if len(raw_dets) <= 1:
        return raw_dets
    for d in raw_dets:
        lms = d["raw_lms"]
        if d.get("hand_scale") is None:
            d["hand_scale"] = max(
                math.hypot(lms[9].x - lms[0].x, lms[9].y - lms[0].y),
                math.hypot(lms[5].x - lms[17].x, lms[5].y - lms[17].y) * 1.2,
                0.06,
            )
        if d.get("clarity") is None:
            d["clarity"] = _palm_clarity(lms, d["hand_scale"])

    ordered = sorted(raw_dets, key=lambda item: item["score"] * (0.5 + 0.5 * item["clarity"]), reverse=True)
    kept = []
    for d in ordered:
        duplicate = False
        lms_d = d["raw_lms"]
        for k in kept:
            lms_k = k["raw_lms"]
            min_sc = max(0.05, min(d["hand_scale"], k["hand_scale"]))
            d_palm = math.hypot(d["pos"][0] - k["pos"][0], d["pos"][1] - k["pos"][1])
            d_wri = math.hypot(lms_d[0].x - lms_k[0].x, lms_d[0].y - lms_k[0].y)
            if d_palm < 0.48 * min_sc and d_wri < 0.45 * min_sc:
                duplicate = True
                break
        if not duplicate:
            kept.append(d)
    return kept


class HandOpticalFlowBridge:
    """
    Ponte Optical Flow PyrLK (Lucas-Kanade bidirezionale forward/backward) ad alta velocita' (<0.4ms CPU).
    Mantiene agganciata la mano e trasla tutti i 21 landmark durante whip/motion blur in cui
    MediaPipe HandLandmarker VIDEO perde temporaneamente il crop sul frame precedente.
    """

    TARGET_W = 320
    ANCHOR_IDS = (0, 1, 2, 5, 9, 13, 17)

    def __init__(self):
        self.prev_gray = None
        self.fw = 0
        self.fh = 0

    def reset(self):
        self.prev_gray = None
        self.fw = 0
        self.fh = 0

    def prepare_gray(self, rgb):
        h, w = rgb.shape[:2]
        fw = min(self.TARGET_W, max(64, int(w)))
        fh = max(64, int(round(float(h) * float(fw) / float(max(1, w)))))
        if fw == w and fh == h:
            small = rgb
        else:
            small = cv2.resize(rgb, (fw, fh), interpolation=cv2.INTER_LINEAR)
        gray = cv2.cvtColor(small, cv2.COLOR_RGB2GRAY)
        return gray, fw, fh

    @staticmethod
    def _sample_palm_color(rgb, norm_pos):
        if rgb is None or rgb.size == 0:
            return None
        h, w = rgb.shape[:2]
        if h <= 0 or w <= 0:
            return None
        cx = int(round(clamp(norm_pos[0], 0.0, 1.0) * float(w - 1)))
        cy = int(round(clamp(norm_pos[1], 0.0, 1.0) * float(h - 1)))
        x0 = max(0, cx - 3)
        y0 = max(0, cy - 3)
        x1 = min(w, cx + 4)
        y1 = min(h, cy + 4)
        if x1 <= x0 or y1 <= y0:
            return None
        patch = rgb[y0:y1, x0:x1]
        if patch.size == 0:
            return None
        mean_c = np.mean(patch, axis=(0, 1))
        return (float(mean_c[0]), float(mean_c[1]), float(mean_c[2]))

    def seed_slot(self, sl, raw_lms, proc_rgb, fw, fh):
        if not raw_lms or len(raw_lms) < 18 or fw <= 0 or fh <= 0:
            return
        max_x = float(max(1, fw - 2))
        max_y = float(max(1, fh - 2))
        pts = []
        for idx in self.ANCHOR_IDS:
            lm = raw_lms[idx]
            px = clamp(lm.x * fw, 1.0, max_x)
            py = clamp(lm.y * fh, 1.0, max_y)
            pts.append((px, py))
        pcx = (raw_lms[0].x + raw_lms[5].x + raw_lms[9].x + raw_lms[17].x) * 0.25
        pcy = (raw_lms[0].y + raw_lms[5].y + raw_lms[9].y + raw_lms[17].y) * 0.25
        pts.append((clamp(pcx * fw, 1.0, max_x), clamp(pcy * fh, 1.0, max_y)))
        mw_x = (raw_lms[0].x + raw_lms[9].x) * 0.5
        mw_y = (raw_lms[0].y + raw_lms[9].y) * 0.5
        pts.append((clamp(mw_x * fw, 1.0, max_x), clamp(mw_y * fh, 1.0, max_y)))

        sl.flow_points = np.array(pts, dtype=np.float32).reshape(-1, 1, 2)
        sl.palm_color_rgb = self._sample_palm_color(proc_rgb, sl.pos)
        sl.flow_still_frames = 0

    def predict_slots(self, slots, proc_rgb, curr_gray, fw, fh):
        for sl in slots.values():
            sl.flow_ok = False
            sl.flow_pos = None
            sl.flow_delta = (0.0, 0.0)

        if self.prev_gray is None or curr_gray is None or self.prev_gray.shape != curr_gray.shape:
            self.prev_gray = curr_gray
            self.fw = fw
            self.fh = fh
            return

        lk_params_f = dict(
            winSize=(31, 31),
            maxLevel=4,
            criteria=(cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 15, 0.03),
        )
        lk_params_b = dict(
            winSize=(31, 31),
            maxLevel=4,
            criteria=(cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 10, 0.05),
        )
        inv_w = 1.0 / float(max(1, fw))
        inv_h = 1.0 / float(max(1, fh))

        for sl in slots.values():
            if not sl.active or sl.flow_points is None or len(sl.flow_points) < 3:
                continue
            try:
                p_prev = sl.flow_points
                p_curr, st_f, _ = cv2.calcOpticalFlowPyrLK(self.prev_gray, curr_gray, p_prev, None, **lk_params_f)
                if p_curr is None or st_f is None:
                    continue
                p_back, st_b, _ = cv2.calcOpticalFlowPyrLK(curr_gray, self.prev_gray, p_curr, None, **lk_params_b)
                if p_back is None or st_b is None:
                    continue

                valid_deltas = []
                for i in range(len(p_prev)):
                    if st_f[i, 0] != 1 or st_b[i, 0] != 1:
                        continue
                    cx, cy = float(p_curr[i, 0, 0]), float(p_curr[i, 0, 1])
                    if cx < 2.0 or cx > float(fw - 3) or cy < 2.0 or cy > float(fh - 3):
                        continue
                    bx, by = float(p_back[i, 0, 0]), float(p_back[i, 0, 1])
                    px, py = float(p_prev[i, 0, 0]), float(p_prev[i, 0, 1])
                    if math.hypot(bx - px, by - py) >= 9.0:
                        continue
                    valid_deltas.append((cx - px, cy - py))

                if len(valid_deltas) < 2:
                    continue

                dxs = [d[0] for d in valid_deltas]
                dys = [d[1] for d in valid_deltas]
                med_dx = float(np.median(dxs))
                med_dy = float(np.median(dys))

                inliers = [d for d in valid_deltas if math.hypot(d[0] - med_dx, d[1] - med_dy) <= 12.0]
                if len(inliers) < 2:
                    continue

                med_dx = float(np.median([d[0] for d in inliers]))
                med_dy = float(np.median([d[1] for d in inliers]))

                dx_n = med_dx * inv_w
                dy_n = med_dy * inv_h
                if math.hypot(dx_n, dy_n) > 0.45:
                    continue

                new_pos = (clamp(sl.pos[0] + dx_n, 0.0, 1.0), clamp(sl.pos[1] + dy_n, 0.0, 1.0))

                if sl.palm_color_rgb is not None and proc_rgb is not None:
                    cur_c = self._sample_palm_color(proc_rgb, new_pos)
                    if cur_c is not None:
                        color_diff = (
                            abs(cur_c[0] - sl.palm_color_rgb[0])
                            + abs(cur_c[1] - sl.palm_color_rgb[1])
                            + abs(cur_c[2] - sl.palm_color_rgb[2])
                        ) / 3.0
                        if color_diff > 105.0:
                            continue

                sl.flow_ok = True
                sl.flow_pos = new_pos
                sl.flow_delta = (dx_n, dy_n)
                shifted = p_prev.copy()
                shifted[:, 0, 0] = np.clip(shifted[:, 0, 0] + med_dx, 1.0, float(max(2, fw - 2)))
                shifted[:, 0, 1] = np.clip(shifted[:, 0, 1] + med_dy, 1.0, float(max(2, fh - 2)))
                sl.flow_points = shifted
            except Exception:
                continue

        self.prev_gray = curr_gray
        self.fw = fw
        self.fh = fh


def _translate_held_hand_data(last_data, dx, dy, new_pos, lost_frames, t, smoother):
    """Trasla palmo e tutti i 21 landmark durante il coasting PyrLK/Kalman e mantiene caldo OneEuroFilter."""
    held = dict(last_data)
    held_palm = dict(held.get("palm", {}))
    held_palm["x"] = round(new_pos[0], 4)
    held_palm["y"] = round(new_pos[1], 4)
    held["palm"] = held_palm

    orig_lms = held.get("landmarks")
    if orig_lms:
        new_lms = []
        for idx, pt in enumerate(orig_lms):
            nx = clamp(float(pt[0]) + dx, 0.0, 1.0)
            ny = clamp(float(pt[1]) + dy, 0.0, 1.0)
            nz = float(pt[2]) if len(pt) > 2 else 0.0
            if smoother is not None and idx < len(smoother.lm_filters):
                smoother.lm_filters[idx][0](nx, t, lead_s=0.0)
                smoother.lm_filters[idx][1](ny, t, lead_s=0.0)
            new_lms.append([round(nx, 4), round(ny, 4), round(nz, 4)])
        held["landmarks"] = new_lms

    held["pinch_active"] = [False, False, False, False]
    held["lost_frames"] = lost_frames
    return held


class HandSlotTracker:
    """
    Tracciatore Zero-Swap Blindato V4 (DX 'Right' / SX 'Left'):
    - NMS geometrico anti-duplicato su detection raw
    - Matcher bipartito unificato 2xM con Active Parameter Ownership Shield (+1.40 costo slot inattivo)
    - Zero-Swap Lock incondizionato su slot attivi consolidati (anat_pen=0.0 e pose_pen=0.0 anche oltre il gate!)
    - Optical Flow PyrLK bridge bidirezionale (<0.4ms CPU) per fluidita' totale nei whip veloci con motion blur
    - Crossover Shield (350ms coasting smorzato) su incroci/occlusioni mano-su-mano
    - Center Dropout Memory (2.0s estrapolata) + Single-Hand Recent Owner Continuity (2.2s)
    - Affinita' wired_hands_mask su ingresso ambiguo a 1 mano
    - Modalita' Zone Palco SX|DX (stile Theremin) con isteresi +-4% & swap manuale istantaneo
    """

    def __init__(self):
        self.slots = {
            "Right": HandSlot("Right"),
            "Left": HandSlot("Left"),
        }
        self.max_ghost_hold_s = 0.14
        self.max_flow_hold_s = 0.45
        self.crossover_hold_s = 0.35
        self.crossover_guard_until = -10.0
        self.exit_memory_s = 1.60
        self.center_memory_s = 1.80
        self.single_owner_memory_s = 0.55
        self.dual_swap_votes = 0
        self.last_swap_seq = None

    def swap_slots_in_place(self):
        """Inverte istantaneamente la proprieta' degli slot DX <-> SX senza resettare i filtri."""
        sr = self.slots["Right"]
        sl = self.slots["Left"]
        fields = (
            "active", "pos", "vel", "kf", "opp_votes", "lost_frames", "locked_frames",
            "last_seen_t", "last_update_t", "hand_scale", "exit_pos", "exit_t", "exit_edge",
            "last_known_pos", "last_known_vel", "last_known_scale", "last_lost_t",
            "flow_points", "flow_pos", "flow_delta", "flow_ok", "flow_still_frames",
            "palm_color_rgb", "reacq_blend_frames", "reacq_offset",
            "last_obs_pos", "last_obs_t",
            "last_data", "smoother",
        )
        for fn in fields:
            va = getattr(sr, fn)
            vb = getattr(sl, fn)
            setattr(sr, fn, vb)
            setattr(sl, fn, va)

    def _enrich_dets(self, raw_dets, pose_out):
        for d in raw_dets:
            lms = d["raw_lms"]
            p_side, p_conf = _pose_wrist_anchor(lms, pose_out)
            d["pose_side"] = p_side
            d["pose_conf"] = p_conf
            hs = d.get("hand_scale")
            if hs is None:
                hs = max(
                    math.hypot(lms[9].x - lms[0].x, lms[9].y - lms[0].y),
                    math.hypot(lms[5].x - lms[17].x, lms[5].y - lms[17].y) * 1.2,
                    0.06,
                )
                d["hand_scale"] = hs
            cl = d.get("clarity")
            if cl is None:
                cl = _palm_clarity(lms, hs)
                d["clarity"] = cl
            # Se mano di taglio o pugno chiuso, azzera la fiducia nella chiralita' neurale 2D
            world_lms = d.get("world_lms")
            chiral_trust = 0.0 if cl < 0.30 else clamp(float(d["score"]) * cl, 0.0, 1.0)
            if world_lms is not None and len(world_lms) >= 18 and cl >= 0.30:
                chiral_trust = min(1.0, chiral_trust * 1.15)
            d["chirality_trust"] = chiral_trust

    def _assign_raw(self, raw_dets, pose_out=None, body_center_x=0.5, right_is_high_x=True,
                    t=0.0, hand_filter_mode=0, spatial_zone_mode=False, wired_hands_mask=0):
        assigned = {}
        extra_dets = []
        if not raw_dets:
            return assigned, extra_dets

        # Bypass Zero-Swap diretto per modelli WholeBody (RTMW 133pt): ogni mano nasce gia' ancorata al suo braccio!
        # Eseguito PRIMA dell'NMS geometrico cosi' due mani sovrapposte mano-sopra-mano non vengono mai fuse!
        if (not spatial_zone_mode) and hand_filter_mode == 0 and all(bool(d.get("arm_anchored")) for d in raw_dets):
            for d in raw_dets:
                side = d.get("side") or d.get("native_side")
                if side in ("Right", "Left") and side not in assigned:
                    assigned[side] = d
                else:
                    extra_dets.append(d)
            return assigned, extra_dets

        raw_dets = _nms_hand_dets(raw_dets)
        if not raw_dets:
            return assigned, extra_dets

        self._enrich_dets(raw_dets, pose_out)
        s_r = self.slots["Right"]
        s_l = self.slots["Left"]

        # Modalita' Solo DX (1) / Solo SX (2): forza l'aggancio della mano primaria sullo slot scelto
        if hand_filter_mode in (1, 2):
            target_side = "Right" if hand_filter_mode == 1 else "Left"
            sl = self.slots[target_side]
            if sl.active:
                pr = sl.predicted_pos(t)
                best = min(raw_dets, key=lambda d: math.hypot(d["pos"][0] - pr[0], d["pos"][1] - pr[1]))
            else:
                best = max(raw_dets, key=lambda d: d["score"] * (0.5 + 0.5 * d["clarity"]))
            assigned[target_side] = best
            for d in raw_dets:
                if d is not best:
                    extra_dets.append(d)
            return assigned, extra_dets

        # Modalita' Zone Palco SX|DX (stile Theremin) con isteresi centrale +-4%
        if spatial_zone_mode:
            split_x = clamp(body_center_x, 0.30, 0.70)
            hyst = 0.04
            candidates_r = []
            candidates_l = []
            for d in raw_dets:
                dx_rel = (d["pos"][0] - split_x) if right_is_high_x else (split_x - d["pos"][0])
                # Isteresi: se una mano e' gia' bloccata in uno slot puo' sconfinare fino a +-4%
                if s_r.active and math.hypot(d["pos"][0] - s_r.pos[0], d["pos"][1] - s_r.pos[1]) < 0.18 and dx_rel > -hyst:
                    candidates_r.append(d)
                elif s_l.active and math.hypot(d["pos"][0] - s_l.pos[0], d["pos"][1] - s_l.pos[1]) < 0.18 and dx_rel < hyst:
                    candidates_l.append(d)
                elif dx_rel >= 0.0:
                    candidates_r.append(d)
                else:
                    candidates_l.append(d)

            if candidates_r:
                pr = s_r.predicted_pos(t)
                best_r = min(candidates_r, key=lambda d: math.hypot(d["pos"][0] - pr[0], d["pos"][1] - pr[1])) if s_r.active else max(candidates_r, key=lambda d: d["score"])
                assigned["Right"] = best_r
            if candidates_l:
                pr = s_l.predicted_pos(t)
                best_l = min(candidates_l, key=lambda d: math.hypot(d["pos"][0] - pr[0], d["pos"][1] - pr[1])) if s_l.active else max(candidates_l, key=lambda d: d["score"])
                assigned["Left"] = best_l
            used_ids = {id(v) for v in assigned.values()}
            for d in raw_dets:
                if id(d) not in used_ids:
                    extra_dets.append(d)
            return assigned, extra_dets

        # Attiva CROSSOVER_GUARD quando DX e SX sono entrambe attive e vicine/sovrapposte
        hands_sep = 9.9
        avg_sc = 0.14
        if s_r.active and s_l.active:
            avg_sc = max(0.08, 0.5 * (s_r.hand_scale + s_l.hand_scale))
            hands_sep = math.hypot(s_r.pos[0] - s_l.pos[0], s_r.pos[1] - s_l.pos[1])
            if hands_sep < 1.65 * avg_sc:
                self.crossover_guard_until = max(self.crossover_guard_until, t + self.crossover_hold_s)
        in_crossover = (t <= self.crossover_guard_until)
        m = len(raw_dets)

        # Matcher bipartito unificato 2xM con Active Parameter Ownership Shield
        # - Uno slot inattivo paga +1.40 costo base: NON puo' mai rubare una mano gia' agganciata!
        # - Uno slot attivo consolidato (locked_frames >= 2) azzera anat_pen fuori crossover;
        #   in sovrapposizione mano-sopra-mano (m==1) usa chiralita' frontale + scala per non far rubare la mano davanti da quella coperta!
        def det_slot_cost(det, side):
            sl = self.slots[side]
            det_pos = det["pos"]
            det_sc = max(0.05, float(det.get("hand_scale", 0.15)))
            ch_trust = float(det.get("chirality_trust", 0.0))

            if sl.active:
                pr = sl.flow_pos if (sl.flow_ok and sl.flow_pos is not None) else sl.predicted_pos(t)
                dist = math.hypot(det_pos[0] - pr[0], det_pos[1] - pr[1])
                spatial_pen = 3.6 * dist
                scale_w = 1.15 if in_crossover else 0.60
                scale_pen = scale_w * abs(det_sc - max(0.05, sl.hand_scale)) / max(0.05, sl.hand_scale)
                # Fuori crossover (o quando entrambe le mani sono visibili m>=2): Zero-Swap Lock totale
                # cosi' il flip di chiralita' MediaPipe nei crossover rapidi non puo' mai scambiare gli slot!
                # In occlusione mano-sopra-mano (in_crossover + 2 slot attivi + m==1 mano visibile davanti):
                # la mano visibile davanti fa tie-break di chiralita' + scala cosi' lo slot coperto dietro non la ruba!
                is_hand_over_hand_occl = (in_crossover and m == 1 and s_r.active and s_l.active)
                if is_hand_over_hand_occl and det.get("clarity", 0.0) >= 0.28 and det.get("score", 0.0) >= 0.65:
                    anat_pen = 0.0 if det["native_side"] == side else (0.75 * ch_trust)
                elif sl.locked_frames >= 2:
                    anat_pen = 0.0
                else:
                    anat_pen = 0.0 if det["native_side"] == side else (0.15 * ch_trust)

                # Continuita' vettoriale durante crossover
                vel_pen = 0.0
                spd = sl.kf.speed()
                if in_crossover and spd > 0.12:
                    dvx = det_pos[0] - sl.pos[0]
                    dvy = det_pos[1] - sl.pos[1]
                    dn = math.hypot(dvx, dvy)
                    if dn > 0.01:
                        dot = (dvx * sl.kf.vx + dvy * sl.kf.vy) / (dn * spd + 1e-6)
                        if dot < -0.15:
                            vel_pen = 1.15 * abs(dot)
                # Mai applicare pose_pen a uno slot gia' attivo (evita scambi da Pose ritardata/errata)
                stale_pen = (0.18 * min(sl.lost_frames, 4)) if (sl.lost_frames > 0 and not sl.flow_ok) else 0.0
                return spatial_pen + scale_pen + anat_pen + vel_pen + stale_pen

            # Slot inattivo: Ownership Shield (+1.40) + Center Dropout / Exit Memory / Owner Continuity
            cost = 1.40
            anat_pen = 0.0 if det["native_side"] == side else (0.70 * ch_trust)
            cost += anat_pen

            if det["pose_side"] is not None:
                cost += (-0.45 if det["pose_side"] == side else 0.45) * det["pose_conf"]

            # Center Dropout Memory (2.0s con estrapolazione velocita') e Exit Memory ai bordi (1.6s)
            if sl.last_known_pos is not None and (t - sl.last_lost_t) <= self.center_memory_s:
                dt_l = clamp(t - sl.last_lost_t, 0.0, 0.30)
                ex = clamp(sl.last_known_pos[0] + sl.last_known_vel[0] * dt_l * 0.6, 0.0, 1.0)
                ey = clamp(sl.last_known_pos[1] + sl.last_known_vel[1] * dt_l * 0.6, 0.0, 1.0)
                dc = min(
                    math.hypot(det_pos[0] - sl.last_known_pos[0], det_pos[1] - sl.last_known_pos[1]),
                    math.hypot(det_pos[0] - ex, det_pos[1] - ey),
                )
                if dc < 0.38:
                    cost -= 1.15 * (1.0 - dc / 0.38)
            elif sl.exit_edge and sl.exit_pos is not None and (t - sl.exit_t) <= self.exit_memory_s:
                de = math.hypot(det_pos[0] - sl.exit_pos[0], det_pos[1] - sl.exit_pos[1])
                if de < 0.28:
                    cost -= 0.90 * (1.0 - de / 0.28)

            # Single-Hand Recent Owner Continuity: protegge da blackout lunghi >0.45s dovuti a motion blur
            if (not s_r.active) and (not s_l.active) and len(raw_dets) == 1:
                other_sl = self.slots["Left" if side == "Right" else "Right"]
                if (t - sl.last_lost_t) <= self.single_owner_memory_s and (t - other_sl.last_lost_t) > self.single_owner_memory_s:
                    opposite_edge = bool(
                        sl.exit_edge and sl.exit_pos is not None
                        and _is_near_edge(det_pos, 0.14, 0.10)
                        and abs(det_pos[0] - sl.exit_pos[0]) > 0.55
                    )
                    if not opposite_edge:
                        cost -= 0.95

            # Affinita' wired_hands_mask su ingresso ambiguo a 1 mano
            if (not s_r.active) and (not s_l.active) and len(raw_dets) == 1 and ch_trust < 0.85:
                if wired_hands_mask == 1:
                    cost += (-0.50 if side == "Right" else 0.35)
                elif wired_hands_mask == 2:
                    cost += (-0.50 if side == "Left" else 0.35)

            # Prior laterale lieve solo quando nessuno slot attivo possiede la scena e chiralita' e' dubbia
            if (not s_r.active) and (not s_l.active) and ch_trust < 0.45:
                dx_off = (det_pos[0] - body_center_x) if right_is_high_x else (body_center_x - det_pos[0])
                if abs(dx_off) > 0.08:
                    exp_side = "Right" if dx_off > 0.0 else "Left"
                    cost += (-0.28 if side == exp_side else 0.28)
            return cost

        best_cost = 1e9
        best_pair = (-1, -1)

        # Una sola mano rilevata e un solo slot attivo: appartiene a quello slot;
        # auto-correzione SOLO se mano calma, ferma/lenta e frontale al 92%+ per 8 frame consecutivi (corregge solo agganci iniziali sbagliati).
        if m == 1 and (s_r.active != s_l.active):
            owner = "Right" if s_r.active else "Left"
            other = "Left" if owner == "Right" else "Right"
            sl_o = self.slots[owner]
            d0 = raw_dets[0]
            if (not in_crossover
                    and d0["native_side"] == other
                    and d0.get("clarity", 0.0) >= 0.62
                    and d0.get("score", 0.0) >= 0.92
                    and sl_o.kf.speed() < 0.30):
                sl_o.opp_votes += 1
                if sl_o.opp_votes >= 8:
                    sl_o.opp_votes = 0
                    self.swap_slots_in_place()
                    assigned[other] = d0
                    return assigned, extra_dets
            else:
                sl_o.opp_votes = 0
            assigned[owner] = d0
            return assigned, extra_dets

        # Assegna SEMPRE min(m, 2) mani: nessun UNASSIGNED che congela lo slot durante il movimento veloce.
        need_both = (m >= 2)
        for ri in range(-1, m):
            if need_both and ri == -1:
                continue
            cr = 0.0 if ri == -1 else det_slot_cost(raw_dets[ri], "Right")
            for li in range(-1, m):
                if ri != -1 and ri == li:
                    continue
                if need_both and li == -1:
                    continue
                if (not need_both) and ri == -1 and li == -1:
                    continue
                if (not need_both) and ri != -1 and li != -1:
                    continue
                cl = 0.0 if li == -1 else det_slot_cost(raw_dets[li], "Left")
                tot = cr + cl
                if tot < best_cost:
                    best_cost = tot
                    best_pair = (ri, li)

        used_idx = set()
        if best_pair[0] >= 0:
            assigned["Right"] = raw_dets[best_pair[0]]
            used_idx.add(best_pair[0])
        if best_pair[1] >= 0:
            assigned["Left"] = raw_dets[best_pair[1]]
            used_idx.add(best_pair[1])

        for idx, d in enumerate(raw_dets):
            if idx not in used_idx:
                extra_dets.append(d)

        # Auto-heal post-crossover per 2 mani separate: se ENTRAMBE le mani ben separate e calme
        # riportano all'unanimita' la chiralita' opposta per 5 frame consecutivi, ripristina DX/SX.
        if ("Right" in assigned and "Left" in assigned
                and s_r.active and s_l.active
                and not in_crossover
                and hands_sep > 1.50 * avg_sc):
            dr = assigned["Right"]
            dl = assigned["Left"]
            both_flipped = (
                dr["native_side"] == "Left" and dl["native_side"] == "Right"
                and dr.get("clarity", 0.0) >= 0.55 and dl.get("clarity", 0.0) >= 0.55
                and dr.get("score", 0.0) >= 0.88 and dl.get("score", 0.0) >= 0.88
                and s_r.kf.speed() < 0.45 and s_l.kf.speed() < 0.45
            )
            if both_flipped:
                self.dual_swap_votes += 1
                if self.dual_swap_votes >= 5:
                    self.dual_swap_votes = 0
                    self.swap_slots_in_place()
                    assigned["Right"], assigned["Left"] = dl, dr
            else:
                self.dual_swap_votes = 0
        else:
            self.dual_swap_votes = 0

        return assigned, extra_dets

    def update(self, raw_dets, img_w, img_h, pinch_sens, t, kinematic_lead=True, pose_out=None,
               body_center_x=0.5, right_is_high_x=True, hand_filter_mode=0,
               spatial_zone_mode=False, manual_swap_seq=None, wired_hands_mask=0,
               proc_rgb=None, flow_bridge=None, flow_w=0, flow_h=0):
        if manual_swap_seq is not None:
            if self.last_swap_seq is not None and manual_swap_seq != self.last_swap_seq:
                self.swap_slots_in_place()
            self.last_swap_seq = manual_swap_seq

        assigned, extra_dets = self._assign_raw(
            raw_dets,
            pose_out=pose_out,
            body_center_x=body_center_x,
            right_is_high_x=right_is_high_x,
            t=t,
            hand_filter_mode=hand_filter_mode,
            spatial_zone_mode=spatial_zone_mode,
            wired_hands_mask=wired_hands_mask,
        )
        primary_out = []
        hold_limit_s = self.crossover_hold_s if (t <= self.crossover_guard_until) else self.max_ghost_hold_s
        prev_slot_pos = {s: self.slots[s].pos for s in ("Right", "Left")}

        for side in ("Right", "Left"):
            sl = self.slots[side]
            if side in assigned:
                det = assigned[side]
                prev_lost = sl.lost_frames if sl.active else 0
                prev_pos = sl.pos
                did_oru = False
                if not sl.active:
                    sl.smoother.reset_filters()
                    sl.kf.reset()
                    sl.opp_votes = 0
                    sl.locked_frames = 0
                    sl.exit_edge = False
                    sl.reacq_blend_frames = 0
                    sl.reacq_offset = (0.0, 0.0)
                    sl.last_obs_pos = None
                    sl.last_obs_t = -10.0
                elif prev_lost >= 2:
                    err_x = prev_pos[0] - det["pos"][0]
                    err_y = prev_pos[1] - det["pos"][1]
                    err_mag = math.hypot(err_x, err_y)
                    if 0.015 < err_mag < 0.28:
                        sl.reacq_blend_frames = 3
                        sl.reacq_offset = (err_x, err_y)
                    # OC-SORT Observation-Centric Re-Update (ORU, Cao et al. CVPR 2023):
                    # ri-inizializza la velocita' dalla traiettoria reale osservata invece che dal Kalman in drift.
                    if sl.last_obs_pos is not None:
                        dt_obs = t - sl.last_obs_t
                        if 0.015 <= dt_obs <= 0.65:
                            damp_v = 0.75 if dt_obs > 0.25 else 1.0
                            vx_oru = clamp(((det["pos"][0] - sl.last_obs_pos[0]) / dt_obs) * damp_v, -3.5, 3.5)
                            vy_oru = clamp(((det["pos"][1] - sl.last_obs_pos[1]) / dt_obs) * damp_v, -3.5, 3.5)
                            sl.kf.initialized = True
                            sl.kf.x = clamp(float(det["pos"][0]), 0.0, 1.0)
                            sl.kf.y = clamp(float(det["pos"][1]), 0.0, 1.0)
                            sl.kf.vx = vx_oru
                            sl.kf.vy = vy_oru
                            sl.kf.t_last = float(t)
                            sl.kf.px = [0.008, 0.0, 0.4]
                            sl.kf.py = [0.008, 0.0, 0.4]
                            did_oru = True
                if not did_oru:
                    sl.kf.update(det["pos"][0], det["pos"][1], t)
                sl.active = True
                sl.lost_frames = 0
                sl.locked_frames += 1
                sl.last_seen_t = t
                sl.last_update_t = t
                sl.last_obs_pos = det["pos"]
                sl.last_obs_t = t
                sl.pos = det["pos"]
                sl.vel = (sl.kf.vx, sl.kf.vy)
                sl.hand_scale = float(det.get("hand_scale", sl.hand_scale))
                sl.flow_still_frames = 0
                if flow_bridge is not None and proc_rgb is not None and flow_w > 0 and flow_h > 0:
                    flow_bridge.seed_slot(sl, det["raw_lms"], proc_rgb, flow_w, flow_h)
                metrics = compute_hand_metrics(
                    det["raw_lms"], side, det["score"], img_w, img_h, pinch_sens, t, sl.smoother,
                    kinematic_lead=kinematic_lead, world_lms=det.get("world_lms")
                )
                if sl.reacq_blend_frames > 0:
                    w = (0.45, 0.22, 0.08)[3 - sl.reacq_blend_frames]
                    ox = sl.reacq_offset[0] * w
                    oy = sl.reacq_offset[1] * w
                    metrics["palm"]["x"] = round(clamp(metrics["palm"]["x"] + ox, 0.0, 1.0), 4)
                    metrics["palm"]["y"] = round(clamp(metrics["palm"]["y"] + oy, 0.0, 1.0), 4)
                    metrics["landmarks"] = [
                        [round(clamp(p[0] + ox, 0.0, 1.0), 4), round(clamp(p[1] + oy, 0.0, 1.0), 4), p[2]]
                        for p in metrics["landmarks"]
                    ]
                    sl.reacq_blend_frames -= 1
                sl.last_data = metrics
                primary_out.append(metrics)
            else:
                if sl.active and sl.last_data is not None:
                    near_edge = _is_near_edge(sl.pos, margin_x=0.06, margin_y=0.06)
                    other_side = "Left" if side == "Right" else "Right"
                    other_sl = self.slots[other_side]
                    front_live_pos = assigned[other_side]["pos"] if other_side in assigned else None
                    front_live_sc = float(assigned[other_side].get("hand_scale", other_sl.hand_scale)) if other_side in assigned else other_sl.hand_scale
                    flow_usable = bool(sl.flow_ok and sl.flow_pos is not None)
                    if flow_usable and (front_live_pos is not None or other_sl.active):
                        other_ref = front_live_pos if front_live_pos is not None else (
                            other_sl.flow_pos if (other_sl.flow_ok and other_sl.flow_pos is not None) else other_sl.pos
                        )
                        d_flow_front = math.hypot(sl.flow_pos[0] - other_ref[0], sl.flow_pos[1] - other_ref[1])
                        max_sc_pair = max(sl.hand_scale, front_live_sc)
                        min_flow_sep = max(0.085, 0.85 * max_sc_pair) if (t <= self.crossover_guard_until) else max(0.065, 0.65 * min(sl.hand_scale, front_live_sc))
                        if d_flow_front < min_flow_sep:
                            flow_usable = False
                        elif t <= self.crossover_guard_until and front_live_pos is not None:
                            # Anti-pixel-drag PyrLK: se la finestra LK della mano coperta dietro viene trascinata
                            # esattamente allo stesso vettore della mano davanti che passa sopra, scarta PyrLK!
                            fdx = front_live_pos[0] - prev_slot_pos[other_side][0]
                            fdy = front_live_pos[1] - prev_slot_pos[other_side][1]
                            front_moved = math.hypot(fdx, fdy)
                            if front_moved > 0.008 and d_flow_front < max(0.20, 1.50 * max_sc_pair):
                                delta_match = math.hypot(sl.flow_delta[0] - fdx, sl.flow_delta[1] - fdy)
                                if delta_match < 0.012:
                                    flow_usable = False

                    # Branch A: Optical Flow PyrLK live bridge (zero freeze, tutti i 21 landmark traslati!)
                    if flow_usable:
                        step_mag = math.hypot(sl.flow_delta[0], sl.flow_delta[1])
                        if step_mag < 0.004:
                            sl.flow_still_frames += 1
                        else:
                            sl.flow_still_frames = 0
                        flow_limit_s = 0.09 if near_edge else (0.14 if sl.flow_still_frames >= 4 else self.max_flow_hold_s)
                        if (t - sl.last_seen_t) <= flow_limit_s:
                            dx = sl.flow_pos[0] - sl.pos[0]
                            dy = sl.flow_pos[1] - sl.pos[1]
                            sl.kf.update(sl.flow_pos[0], sl.flow_pos[1], t)
                            sl.last_update_t = t
                            sl.pos = sl.flow_pos
                            sl.vel = (sl.kf.vx, sl.kf.vy)
                            sl.lost_frames += 1
                            held = _translate_held_hand_data(sl.last_data, dx, dy, sl.pos, sl.lost_frames, t, sl.smoother)
                            sl.last_data = held
                            primary_out.append(held)
                            continue

                    # Branch B: Kalman coasting elastico sui movimenti veloci (zero lag nel tracking normale!)
                    is_fast_moving = (not near_edge) and (sl.kf.speed() > 0.35)
                    eff_hold_s = max(hold_limit_s, 0.24) if is_fast_moving else hold_limit_s
                    if (t - sl.last_seen_t) <= eff_hold_s:
                        old_pos = sl.pos
                        dt_step = clamp(t - sl.last_update_t, 1e-3, 0.10)
                        if t <= self.crossover_guard_until:
                            coast_damp = 4.5
                        elif is_fast_moving:
                            coast_damp = 2.0
                        else:
                            coast_damp = 3.5
                        sl.kf.predict(dt_step, damping=coast_damp)
                        sl.last_update_t = t
                        new_pos = (clamp(sl.kf.x, 0.0, 1.0), clamp(sl.kf.y, 0.0, 1.0))
                        # Occluded-Slot Separation Brake: impedisce allo slot coperto dietro
                        # di scivolare sopra il centro della mano visibile davanti durante il crossover!
                        if t <= self.crossover_guard_until and front_live_pos is not None:
                            min_clear = max(0.06, 0.70 * max(sl.hand_scale, front_live_sc))
                            d_old = math.hypot(old_pos[0] - front_live_pos[0], old_pos[1] - front_live_pos[1])
                            d_new = math.hypot(new_pos[0] - front_live_pos[0], new_pos[1] - front_live_pos[1])
                            if d_new < min_clear and d_new < d_old:
                                new_pos = old_pos
                                sl.kf.x, sl.kf.y = old_pos[0], old_pos[1]
                                sl.kf.vx *= 0.35
                                sl.kf.vy *= 0.35
                        dx = new_pos[0] - old_pos[0]
                        dy = new_pos[1] - old_pos[1]
                        sl.pos = new_pos
                        sl.vel = (sl.kf.vx, sl.kf.vy)
                        sl.lost_frames += 1
                        held = _translate_held_hand_data(sl.last_data, dx, dy, new_pos, sl.lost_frames, t, sl.smoother)
                        sl.last_data = held
                        primary_out.append(held)
                        continue

                # Branch C: Rilascio pulito dello slot + memoria spaziale/velocita'
                if sl.active:
                    sl.last_known_pos = sl.pos
                    sl.last_known_vel = sl.vel
                    sl.last_known_scale = sl.hand_scale
                    sl.last_lost_t = t
                    if _is_near_edge(sl.pos, margin_x=0.10, margin_y=0.08):
                        sl.exit_pos = sl.pos
                        sl.exit_t = t
                        sl.exit_edge = True
                    else:
                        sl.exit_edge = False
                sl.reset_state(clear_memory=False)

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


def _angle_3d(a, b, c):
    v1x, v1y, v1z = a[0] - b[0], a[1] - b[1], a[2] - b[2]
    v2x, v2y, v2z = c[0] - b[0], c[1] - b[1], c[2] - b[2]
    n1 = math.sqrt(v1x * v1x + v1y * v1y + v1z * v1z) + 1e-7
    n2 = math.sqrt(v2x * v2x + v2y * v2y + v2z * v2z) + 1e-7
    dot = clamp((v1x * v2x + v1y * v2y + v1z * v2z) / (n1 * n2), -1.0, 1.0)
    return math.degrees(math.acos(dot))


def _dist_3d(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def compute_hand_metrics(raw_lms, side, score, img_w, img_h, pinch_sens, t, sm: HandSmootherState,
                         kinematic_lead=True, world_lms=None):
    lms = []
    raw_pts = []
    for idx, lm in enumerate(raw_lms):
        rx = clamp(lm.x, 0.0, 1.0)
        ry = clamp(lm.y, 0.0, 1.0)
        rz = float(lm.z)
        raw_pts.append((rx, ry, rz))
        # Anticipo cinematico reattivo (18ms, clampato) solo ad alta velocita' (>0.45)
        lead_xy = 0.018 if kinematic_lead else 0.0
        fx = clamp(sm.lm_filters[idx][0](rx, t, lead_s=lead_xy, max_lead_delta=0.045), 0.0, 1.0)
        fy = clamp(sm.lm_filters[idx][1](ry, t, lead_s=lead_xy, max_lead_delta=0.045), 0.0, 1.0)
        fz = sm.lm_filters[idx][2](rz, t)
        lms.append((fx, fy, fz))

    aspect, d2, dw3, palm_x, palm_y, palm_z, hand_scale, raw_tilt, raw_flexes, rad_exts = _compute_hand_geometry(lms, img_w, img_h)

    use_3d_world = (world_lms is not None and len(world_lms) >= 21)
    if use_3d_world:
        wpts = [(float(w.x), float(w.y), float(w.z)) for w in world_lms]
        w_scale = max(_dist_3d(wpts[0], wpts[9]), _dist_3d(wpts[5], wpts[17]) * 1.25, 0.055)
        raw_flexes = [
            clamp((170.0 - 0.5 * (_angle_3d(wpts[1], wpts[2], wpts[3]) + _angle_3d(wpts[2], wpts[3], wpts[4]))) / 65.0, 0.0, 1.0),
            clamp((170.0 - 0.5 * (_angle_3d(wpts[5], wpts[6], wpts[7]) + _angle_3d(wpts[6], wpts[7], wpts[8]))) / 96.0, 0.0, 1.0),
            clamp((170.0 - 0.5 * (_angle_3d(wpts[9], wpts[10], wpts[11]) + _angle_3d(wpts[10], wpts[11], wpts[12]))) / 96.0, 0.0, 1.0),
            clamp((170.0 - 0.5 * (_angle_3d(wpts[13], wpts[14], wpts[15]) + _angle_3d(wpts[14], wpts[15], wpts[16]))) / 96.0, 0.0, 1.0),
            clamp((170.0 - 0.5 * (_angle_3d(wpts[17], wpts[18], wpts[19]) + _angle_3d(wpts[18], wpts[19], wpts[20]))) / 96.0, 0.0, 1.0),
        ]

    hand_tilt = clamp(sm.tilt_filter(raw_tilt, t), 0.0, 1.0)
    flexes = [round(clamp(sm.flex_filters[i](raw_flexes[i], t), 0.0, 1.0), 3) for i in range(5)]
    fist = clamp(sm.fist_filter((flexes[1] + flexes[2] + flexes[3] + flexes[4]) * 0.25, t), 0.0, 1.0)

    raw_thumb_tip = raw_pts[4]
    pinch_tips = [8, 12, 16, 20]
    pinch_vals = []
    pinch_active = []
    pinch_vel = []
    sens = clamp(pinch_sens, 0.65, 1.60)
    # Distanza primaria in spazio schermo 2D aspect-corretto (evita errore Z monoculare ±3-4cm!)
    # world_lms 3D resta come guardia anti-falso-positivo se le dita si incrociano lontane in profondita'.
    mode_mul = 1.0 if use_3d_world else 1.20
    scale_on = mode_mul / sens
    scale_off = mode_mul / sens

    wrist_edge = (raw_pts[0][0] < 0.035 or raw_pts[0][0] > 0.965 or raw_pts[0][1] < 0.035 or raw_pts[0][1] > 0.965)
    palm_edge = (palm_x < 0.035 or palm_x > 0.965 or palm_y < 0.035 or palm_y > 0.965)
    tips_clipped = sum(
        1 for ti in (4, 8, 12, 16, 20)
        if (raw_pts[ti][0] <= 0.015 or raw_pts[ti][0] >= 0.985 or raw_pts[ti][1] <= 0.015 or raw_pts[ti][1] >= 0.985)
    )
    edge_guarded = bool(wrist_edge or palm_edge or tips_clipped >= 2)

    for i, t_idx in enumerate(pinch_tips):
        raw_d_2d = dw3(raw_thumb_tip, raw_pts[t_idx], zw=0.08) / hand_scale
        depth_blocked = False
        if use_3d_world:
            w_d = _dist_3d(wpts[4], wpts[t_idx]) / w_scale
            if w_d > 0.72:
                depth_blocked = True
        raw_d = raw_d_2d
        d_s = sm.pinch_dist_filters[i](raw_d, t)
        inst_closing = max(0.0, sm.prev_pinch_dist[i] - raw_d)
        sm.prev_pinch_dist[i] = raw_d
        # Anticipo cinematico rapido su chiusura dita: azzera il ritardo di attivazione del pinch
        if kinematic_lead and inst_closing > 0.018:
            d_trig = max(0.0, raw_d - min(0.16, inst_closing * 0.48))
        else:
            d_trig = d_s
        if edge_guarded or depth_blocked:
            sm.pinch_triggers[i].reset()
            active = False
        else:
            active = sm.pinch_triggers[i].update(d_trig, t, on_scale=scale_on, off_scale=scale_off)
        norm_p = clamp((0.68 * mode_mul - d_trig * sens) / ((0.68 - 0.26) * mode_mul), 0.0, 1.0)
        vel = clamp(0.45 + inst_closing * 5.0, 0.35, 1.0)
        pinch_vals.append(round(norm_p, 3))
        pinch_active.append(bool(active))
        pinch_vel.append(round(vel, 3))

    return {
        "handedness": side,
        "confidence": round(float(score), 3),
        "lost_frames": 0,
        "edge_guarded": edge_guarded,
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
    """Filtri One-Euro rapidi, Ghost Hold 150ms e baseline neutra adattiva per Volto."""

    KEYS = (
        "brow_dx_lift", "brow_dx_furrow", "brow_sx_lift", "brow_sx_furrow", "brows_tilt",
        "eye_dx_open", "eye_dx_blink", "eye_sx_open", "eye_sx_blink", "gaze_x", "gaze_y", "eyes_wide",
        "smile_amount", "smile_width", "mouth_open", "smile_dx", "smile_sx",
        "baffi_curl", "baffi_wiggle", "baffi_dx", "baffi_sx",
    )
    BASELINE_KEYS = ("brow_dx_lift", "brow_sx_lift", "smile_dx", "smile_sx", "baffi_dx", "baffi_sx")

    def __init__(self):
        self.max_ghost_hold_s = 0.15
        self.filters = {k: OneEuroFilter(4.0, 3.8) for k in self.KEYS}
        self.baselines = {k: 0.0 for k in self.BASELINE_KEYS}
        self.last_seen_t = None
        self.last_output = None
        self.lost_frames = 0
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

    def compensate(self, key, raw_val):
        raw_val = clamp(raw_val, 0.0, 1.0)
        if raw_val < 0.22:
            self.baselines[key] = self.baselines[key] * 0.985 + raw_val * 0.015
        base = min(0.14, self.baselines[key] * 0.75)
        if base <= 0.01:
            return raw_val
        return clamp((raw_val - base) / max(0.70, 1.0 - base), 0.0, 1.0)

    def reset(self):
        for f in self.filters.values():
            f.reset()
        for tr in self.triggers.values():
            tr.reset()
        self.baselines = {k: 0.0 for k in self.BASELINE_KEYS}
        self.last_seen_t = None
        self.last_output = None
        self.lost_frames = 0


def extract_face_metrics(face_res, mirror, invert_sides, t, fs: FaceSmootherState):
    if not face_res or not face_res.face_landmarks or not face_res.face_blendshapes:
        if fs.last_output is not None and fs.last_seen_t is not None and (t - fs.last_seen_t) <= fs.max_ghost_hold_s:
            fs.lost_frames += 1
            held = dict(fs.last_output)
            held["lost_frames"] = fs.lost_frames
            held["triggers"] = {k: False for k in held.get("triggers", {})}
            return held
        fs.reset()
        return {"detected": False}

    lms = face_res.face_landmarks[0]
    bs = {c.category_name: float(c.score) for c in face_res.face_blendshapes[0]}

    def b(name):
        return bs.get(name, 0.0)

    swap_lr = (mirror != invert_sides)
    dx_tag = "Left" if swap_lr else "Right"
    sx_tag = "Right" if swap_lr else "Left"
    side_sign = -1.0 if swap_lr else 1.0

    inter_eye = math.hypot(lms[263].x - lms[33].x, lms[263].y - lms[33].y) + 1e-5
    eye_mid_x = (lms[33].x + lms[263].x) * 0.5
    eye_mid_y = (lms[33].y + lms[263].y) * 0.5
    head_yaw = clamp(0.5 + side_sign * ((lms[1].x - eye_mid_x) / inter_eye) * 1.15, 0.0, 1.0)
    yaw_dev = abs(head_yaw - 0.5)
    yaw_blink_atten = clamp(1.0 - (yaw_dev - 0.20) * 3.2, 0.25, 1.0) if yaw_dev > 0.20 else 1.0

    brow_inner = b("browInnerUp")
    brow_dx_lift_raw = fs.compensate("brow_dx_lift", (b(f"browOuterUp{dx_tag}") * 0.78 + brow_inner * 0.42) * 1.35)
    brow_sx_lift_raw = fs.compensate("brow_sx_lift", (b(f"browOuterUp{sx_tag}") * 0.78 + brow_inner * 0.42) * 1.35)
    brow_dx_furrow_raw = clamp(b(f"browDown{dx_tag}") * 1.45, 0.0, 1.0)
    brow_sx_furrow_raw = clamp(b(f"browDown{sx_tag}") * 1.45, 0.0, 1.0)

    brow_dx_lift = fs.filters["brow_dx_lift"](brow_dx_lift_raw, t)
    brow_sx_lift = fs.filters["brow_sx_lift"](brow_sx_lift_raw, t)
    brow_dx_furrow = fs.filters["brow_dx_furrow"](brow_dx_furrow_raw, t)
    brow_sx_furrow = fs.filters["brow_sx_furrow"](brow_sx_furrow_raw, t)
    brows_tilt = fs.filters["brows_tilt"](clamp(0.5 + (brow_dx_lift - brow_sx_lift) * 0.75, 0.0, 1.0), t)

    eye_dx_blink_raw = clamp(b(f"eyeBlink{dx_tag}") * 1.25 * yaw_blink_atten, 0.0, 1.0)
    eye_sx_blink_raw = clamp(b(f"eyeBlink{sx_tag}") * 1.25 * yaw_blink_atten, 0.0, 1.0)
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

    smile_dx_raw = fs.compensate("smile_dx", b(f"mouthSmile{dx_tag}") * 1.25)
    smile_sx_raw = fs.compensate("smile_sx", b(f"mouthSmile{sx_tag}") * 1.25)
    smile_amt_raw = 0.5 * (smile_dx_raw + smile_sx_raw)

    mouth_w = math.hypot(lms[291].x - lms[61].x, lms[291].y - lms[61].y) / inter_eye
    smile_width_raw = clamp((mouth_w - 0.58) / 0.34, 0.0, 1.0)
    mouth_open_raw = clamp(b("jawOpen") * 1.35, 0.0, 1.0)

    smile_dx = fs.filters["smile_dx"](smile_dx_raw, t)
    smile_sx = fs.filters["smile_sx"](smile_sx_raw, t)
    smile_amount = fs.filters["smile_amount"](smile_amt_raw, t)
    smile_width = fs.filters["smile_width"](smile_width_raw, t)
    mouth_open = fs.filters["mouth_open"](mouth_open_raw, t)

    baffi_dx_raw = fs.compensate("baffi_dx", (0.55 * b(f"mouthUpperUp{dx_tag}") + 0.45 * b(f"noseSneer{dx_tag}")) * 1.65)
    baffi_sx_raw = fs.compensate("baffi_sx", (0.55 * b(f"mouthUpperUp{sx_tag}") + 0.45 * b(f"noseSneer{sx_tag}")) * 1.65)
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

    dx_eye = lms[263] if swap_lr else lms[33]
    sx_eye = lms[33] if swap_lr else lms[263]
    eye_dy = sx_eye.y - dx_eye.y
    eye_dx = (sx_eye.x - dx_eye.x)
    head_tilt = clamp(0.5 + side_sign * math.atan2(eye_dy, abs(eye_dx) + 1e-4) / 0.85, 0.0, 1.0)
    chin_span = max(0.05, math.hypot(lms[152].x - lms[10].x, lms[152].y - lms[10].y))
    nose_rel_y = (lms[1].y - eye_mid_y) / chin_span
    head_pitch = clamp(0.5 + (0.28 - nose_rel_y) * 2.2, 0.0, 1.0)

    # Posa rigida 3D dalla matrice PnP 4x4 (100% indipendente da apertura bocca/jawOpen!)
    fm_list = getattr(face_res, "facial_transformation_matrixes", None)
    if fm_list and len(fm_list) > 0:
        try:
            mat = np.asarray(fm_list[0], dtype=np.float32)
            if mat.shape == (4, 4):
                sy = math.sqrt(float(mat[0, 0]) ** 2 + float(mat[1, 0]) ** 2)
                if sy > 1e-5:
                    pitch_rad = math.atan2(-float(mat[2, 0]), sy)
                    yaw_rad = math.atan2(float(mat[1, 0]), float(mat[0, 0]))
                    roll_rad = math.atan2(float(mat[2, 1]), float(mat[2, 2]))
                else:
                    pitch_rad = math.atan2(-float(mat[2, 0]), sy)
                    yaw_rad = 0.0
                    roll_rad = math.atan2(-float(mat[1, 2]), float(mat[1, 1]))
                head_yaw = clamp(0.5 + side_sign * (yaw_rad / 1.05), 0.0, 1.0)
                head_pitch = clamp(0.5 + (roll_rad / 0.90), 0.0, 1.0)
                head_tilt = clamp(0.5 + side_sign * (pitch_rad / 0.85), 0.0, 1.0)
        except Exception:
            pass

    out_face = {
        "detected": True,
        "lost_frames": 0,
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
    fs.last_seen_t = t
    fs.lost_frames = 0
    fs.last_output = out_face
    return out_face


class SocialPersonTracker:
    """Tracciatore persistente multi-persona (fino a 3 persone) con Kalman2D sui baricentri."""

    def __init__(self, max_people=3):
        self.max_people = max_people
        self.slots = [{"pid": i, "active": False, "kf": Kalman2D(r_meas=0.001, q_pos=0.0005, q_vel=0.12), "last_t": 0.0} for i in range(max_people)]
        self.max_hold_s = 0.25

    def reset(self):
        for sl in self.slots:
            sl["active"] = False
            sl["kf"].reset()
            sl["last_t"] = 0.0

    def assign(self, poses_list, t):
        if not poses_list:
            for sl in self.slots:
                if sl["active"] and (t - sl["last_t"]) > self.max_hold_s:
                    sl["active"] = False
                    sl["kf"].reset()
            return []

        used_slots = set()
        used_poses = set()
        pairs = []
        for pi, p in enumerate(poses_list):
            cx, cy = p["center"]
            for si, sl in enumerate(self.slots):
                if sl["active"]:
                    px, py = sl["kf"].pos_at(t)
                    d = math.hypot(cx - px, cy - py)
                    if d < 0.30:
                        pairs.append((d, pi, si))
        pairs.sort(key=lambda item: item[0])

        pose_to_pid = {}
        for _, pi, si in pairs:
            if pi in used_poses or si in used_slots:
                continue
            used_poses.add(pi)
            used_slots.add(si)
            sl = self.slots[si]
            sl["kf"].update(poses_list[pi]["center"][0], poses_list[pi]["center"][1], t)
            sl["last_t"] = t
            pose_to_pid[pi] = sl["pid"]

        for pi, p in enumerate(poses_list):
            if pi in pose_to_pid:
                continue
            for si, sl in enumerate(self.slots):
                if si not in used_slots and not sl["active"]:
                    sl["active"] = True
                    sl["kf"].reset()
                    sl["kf"].update(p["center"][0], p["center"][1], t)
                    sl["last_t"] = t
                    used_slots.add(si)
                    pose_to_pid[pi] = sl["pid"]
                    break
            if pi not in pose_to_pid:
                pose_to_pid[pi] = pi

        for si, sl in enumerate(self.slots):
            if si not in used_slots and sl["active"] and (t - sl["last_t"]) > self.max_hold_s:
                sl["active"] = False
                sl["kf"].reset()

        out = []
        for pi, p in enumerate(poses_list):
            pc = dict(p)
            pc["pid"] = pose_to_pid.get(pi, pi)
            out.append(pc)
        return out


class PoseSmootherState:
    """Filtri One-Euro rapidi, Ghost Hold 150ms e lock persona primaria per il Corpo Intero."""

    def __init__(self):
        self.max_ghost_hold_s = 0.15
        self.joint_filters = [[OneEuroFilter(4.2, 4.5), OneEuroFilter(4.2, 4.5)] for _ in range(17)]
        self.metric_filters = {}
        self.torso_h_filter = OneEuroFilter(1.2, 0.8)
        self.last_seen_t = None
        self.last_output = None
        self.last_joints = None
        self.primary_center = None
        self.lost_frames = 0
        self.social_tracker = SocialPersonTracker(max_people=3)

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
        self.torso_h_filter.reset()
        self.last_seen_t = None
        self.last_output = None
        self.last_joints = None
        self.primary_center = None
        self.lost_frames = 0
        self.social_tracker.reset()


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
        if ps.last_output is not None and ps.last_seen_t is not None and (t - ps.last_seen_t) <= ps.max_ghost_hold_s:
            ps.lost_frames += 1
            held = dict(ps.last_output)
            held["lost_frames"] = ps.lost_frames
            return held
        ps.reset()
        return {"detected": False, "extra_poses": [], "all_poses": []}

    raw_poses = [p for p in pose_res.pose_landmarks if len(p) >= 33]
    if not raw_poses:
        if ps.last_output is not None and ps.last_seen_t is not None and (t - ps.last_seen_t) <= ps.max_ghost_hold_s:
            ps.lost_frames += 1
            held = dict(ps.last_output)
            held["lost_frames"] = ps.lost_frames
            return held
        ps.reset()
        return {"detected": False, "extra_poses": [], "all_poses": []}

    aspect = float(img_w) / float(max(1, img_h))

    # Estrai candidati e seleziona la persona primaria coerente con ps.primary_center (anti-swap P0 <-> P1)
    candidates = []
    for rp in raw_poses:
        ej = _extract_single_pose_joints(rp, mirror, invert_sides)
        sh_v = min(ej[1][2], ej[2][2])
        hp_v = min(ej[7][2], ej[8][2])
        smx = 0.5 * (ej[1][0] + ej[2][0])
        smy = 0.5 * (ej[1][1] + ej[2][1])
        hmx = 0.5 * (ej[7][0] + ej[8][0])
        hmy = 0.5 * (ej[7][1] + ej[8][1])
        cx = 0.5 * (smx + hmx) if hp_v > 0.35 else (smx if sh_v > 0.25 else ej[0][0])
        cy = 0.5 * (smy + hmy) if hp_v > 0.35 else (smy if sh_v > 0.25 else ej[0][1])
        candidates.append((ej, (cx, cy)))

    prim_idx = 0
    if ps.primary_center is not None and len(candidates) >= 2:
        pcx, pcy = ps.primary_center
        prim_idx = min(
            range(len(candidates)),
            key=lambda idx: math.hypot(candidates[idx][1][0] - pcx, candidates[idx][1][1] - pcy),
        )

    raw_joints_0, _ = candidates[prim_idx]

    joints = []
    for slot_i, jpt in enumerate(raw_joints_0):
        if jpt[2] < 0.30 and ps.last_joints is not None:
            joints.append((ps.last_joints[slot_i][0], ps.last_joints[slot_i][1], jpt[2]))
        else:
            fx = clamp(ps.joint_filters[slot_i][0](jpt[0], t), 0.0, 1.0)
            fy = clamp(ps.joint_filters[slot_i][1](jpt[1], t), 0.0, 1.0)
            joints.append((fx, fy, jpt[2]))
    ps.last_joints = joints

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
    ps.primary_center = (body_x_raw, body_y_raw)

    torso_h_raw = max(0.08, math.hypot((sh_mid_x - hip_mid_x) * aspect, sh_mid_y - hip_mid_y)) if hip_vis > 0.30 else max(0.10, math.hypot((r_sh[0] - l_sh[0]) * aspect, r_sh[1] - l_sh[1]) * 1.45)
    torso_h = max(0.08, ps.torso_h_filter(torso_h_raw, t))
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

    # Extra persone rilevate (Persona 2, Persona 3) per overlay + interazioni sociali multi-persona con ID persistenti
    raw_all_poses = [{"joints": joints, "torso_h": torso_h, "center": (body_x_raw, body_y_raw)}]
    extra_poses_out = []
    for p_idx, (ej, _) in enumerate(candidates):
        if p_idx == prim_idx:
            continue
        esh_v = min(ej[1][2], ej[2][2])
        if esh_v < 0.25 and ej[0][2] < 0.35:
            continue
        esmx = 0.5 * (ej[1][0] + ej[2][0])
        esmy = 0.5 * (ej[1][1] + ej[2][1])
        ehmx = 0.5 * (ej[7][0] + ej[8][0])
        ehmy = 0.5 * (ej[7][1] + ej[8][1])
        et_h = max(0.10, math.hypot((esmx - ehmx) * aspect, esmy - ehmy)) if min(ej[7][2], ej[8][2]) > 0.30 else 0.24
        raw_all_poses.append({"joints": ej, "torso_h": et_h, "center": (0.5 * (esmx + ehmx), 0.5 * (esmy + ehmy))})
        extra_poses_out.append([[round(pt[0], 4), round(pt[1], 4), round(pt[2], 2)] for pt in ej])

    all_poses = ps.social_tracker.assign(raw_all_poses, t)

    out_pose = {
        "detected": bool(sh_vis > 0.25 or nose[2] > 0.35),
        "lost_frames": 0,
        "torso_h": round(torso_h, 4),
        "hip_vis": round(hip_vis, 2),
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
    ps.last_seen_t = t
    ps.lost_frames = 0
    ps.last_output = out_pose
    return out_pose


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
        self.prev_vy = {"Right": 0.0, "Left": 0.0}
        self.wave_osc = {"Right": 0.0, "Left": 0.0}
        self.strike_armed_t = {"Right": None, "Left": None}
        self.strike_peak_vy = {"Right": 0.0, "Left": 0.0}
        self.strike_pulse_until_t = {"Right": -10.0, "Left": -10.0}
        self.speed_filter = OneEuroFilter(4.5, 4.5)

        self.snap_armed_t = {"Right": None, "Left": None}
        self.snap_armed_palm_d = {"Right": 1.5, "Left": 1.5}
        self.prev_tm_dist = {"Right": None, "Left": None}
        self.snap_pulse_until_t = {"Right": -10.0, "Left": -10.0}

        self.prev_clap_dist = None
        self.prev_clap_t = None
        self.clap_armed = True
        self.clap_closing_t = -10.0
        self.clap_pulse_until_t = -10.0
        self.clap_vel = 0.85

        self.rub_filter = OneEuroFilter(3.2, 2.5)
        self.rub_energy = 0.0
        self.prev_rel_y = None

        self.air_knob = {"Right": 0.5, "Left": 0.5}
        self.air_knob_anchor_y = {"Right": None, "Left": None}
        self.air_knob_anchor_val = {"Right": 0.5, "Left": 0.5}

        self.prev_head_t = None
        self.prev_yaw = 0.5
        self.prev_pitch = 0.5
        self.prev_vyaw = 0.0
        self.prev_vpitch = 0.0
        self.yaw_osc = 0.0
        self.pitch_osc = 0.0

        self.prev_pose_t = None
        self.base_hip_y = None
        self.prev_hip_y = 0.65
        self.prev_joints = None
        self.body_energy_filter = OneEuroFilter(4.5, 4.0)

        self.handshake_hold_s = 0.0
        self.last_social_t = None
        self.prev_social_min_d = None
        self.social_impact_t = -10.0

        keys = (
            # Mani DX (11)
            "g_dx_fist", "g_dx_open", "g_dx_thumb_up", "g_dx_thumb_down", "g_dx_victory",
            "g_dx_point", "g_dx_gun", "g_dx_shaka", "g_dx_rock", "g_dx_ok",
            "g_dx_snap", "g_dx_swipe", "g_dx_wave", "g_dx_finger_snap",
            # Mani SX (14)
            "g_sx_fist", "g_sx_open", "g_sx_thumb_up", "g_sx_thumb_down", "g_sx_victory",
            "g_sx_point", "g_sx_gun", "g_sx_shaka", "g_sx_rock", "g_sx_ok",
            "g_sx_snap", "g_sx_swipe", "g_sx_wave", "g_sx_finger_snap",
            # Mani 2-Hand (2)
            "g_clap", "g_hands_up_hold",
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
            if k.endswith("_finger_snap"):
                self.triggers[k] = HysteresisTrigger(0.50, 0.25, 0.12)
            elif k.endswith("_snap") or k.endswith("_swipe") or k in ("g_clap", "gb_jump", "gf_nod", "gf_shake", "sc_high_five", "sc_fist_bump", "sc_hands_touch", "sc_shoulder_tap", "sc_head_pat"):
                self.triggers[k] = HysteresisTrigger(0.52, 0.28, 0.065)
            elif k == "g_hands_up_hold":
                self.triggers[k] = HysteresisTrigger(0.55, 0.30, 0.10)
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
            self.prev_vy[s] = 0.0
            self.wave_osc[s] = 0.0
            self.strike_armed_t[s] = None
            self.strike_peak_vy[s] = 0.0
            self.strike_pulse_until_t[s] = -10.0
            self.snap_armed_t[s] = None
            self.snap_armed_palm_d[s] = 1.5
            self.prev_tm_dist[s] = None
            self.snap_pulse_until_t[s] = -10.0
            self.air_knob_anchor_y[s] = None
            p = "dx" if s == "Right" else "sx"
            for suffix in ("fist", "open", "thumb_up", "thumb_down", "victory", "point", "gun", "shaka", "rock", "ok", "snap", "swipe", "wave", "finger_snap"):
                self.triggers[f"g_{p}_{suffix}"].reset()
        self.triggers["g_clap"].reset()
        self.triggers["g_hands_up_hold"].reset()
        self.prev_clap_dist = None
        self.prev_clap_t = None
        self.clap_armed = True
        self.clap_closing_t = -10.0
        self.clap_pulse_until_t = -10.0
        self.clap_vel = 0.85
        self.rub_filter.reset()
        self.rub_energy = 0.0
        self.prev_rel_y = None

    def reset_face(self):
        self.prev_head_t = None
        self.prev_vyaw = 0.0
        self.prev_vpitch = 0.0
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
        self.prev_social_min_d = None
        self.social_impact_t = -10.0
        for k in ("sc_high_five", "sc_fist_bump", "sc_hands_touch", "sc_handshake", "sc_shoulder_tap", "sc_head_pat", "sc_hug_close"):
            self.triggers[k].reset()

    def update(self, primary_hands, all_hands, face_out, pose_out, t):
        trig = {k: False for k in self.triggers}
        dx_conf = 0.0
        sx_conf = 0.0
        max_hand_speed = 0.0

        seen_sides = set()
        any_edge_guarded = False
        for h in primary_hands:
            side = h.get("handedness", "Right")
            seen_sides.add(side)
            prefix = "dx" if side == "Right" else "sx"
            is_guarded = bool(h.get("edge_guarded", False))
            if is_guarded:
                any_edge_guarded = True
            scores = classify_hand_poses(h)
            if side == "Right":
                dx_conf = h.get("confidence", 0.0)
            else:
                sx_conf = h.get("confidence", 0.0)

            if is_guarded:
                for pkey in ("fist", "open", "thumb_up", "thumb_down", "victory", "point", "gun", "shaka", "rock", "ok"):
                    self.triggers[f"g_{prefix}_{pkey}"].reset()
                    trig[f"g_{prefix}_{pkey}"] = False
            else:
                for pkey in ("fist", "open", "thumb_up", "thumb_down", "victory", "point", "gun", "shaka", "rock", "ok"):
                    trig[f"g_{prefix}_{pkey}"] = self.triggers[f"g_{prefix}_{pkey}"].update(scores.get(pkey, 0.0), t)

            px = h["palm"]["x"]
            py = h["palm"]["y"]
            snap_score = 0.0
            swipe_score = 0.0
            dt_h = 0.02
            if self.prev_palm[side] is not None and self.prev_t[side] is not None:
                dt_h = max(1e-3, min(0.2, t - self.prev_t[side]))
                vx = (px - self.prev_palm[side][0]) / dt_h
                vy = (py - self.prev_palm[side][1]) / dt_h
                spd = math.hypot(vx, vy)
                max_hand_speed = max(max_hand_speed, clamp(spd / 2.0, 0.0, 1.0))
                # Fisica d'impatto balistica (stile Aerodrums): arma su discesa rapida e scatta sulla frenata brusca
                ay = (vy - self.prev_vy[side]) / dt_h
                if vy > 0.55:
                    if self.strike_armed_t[side] is None or vy > self.strike_peak_vy[side]:
                        self.strike_peak_vy[side] = vy
                    self.strike_armed_t[side] = t
                elif self.strike_armed_t[side] is not None:
                    age_s = t - self.strike_armed_t[side]
                    if age_s > 0.14:
                        self.strike_armed_t[side] = None
                        self.strike_peak_vy[side] = 0.0
                    elif ay < -3.2 or vy < 0.08:
                        self.strike_pulse_until_t[side] = t + 0.075
                        self.strike_armed_t[side] = None
                self.prev_vy[side] = vy
                snap_score = 1.0 if t <= self.strike_pulse_until_t[side] else 0.0
                swipe_score = clamp((abs(vx) - 0.90) / 1.15, 0.0, 1.0)
                if (vx * self.prev_vx[side] < 0.0) and abs(vx) > 0.45:
                    self.wave_osc[side] = min(1.0, self.wave_osc[side] + 0.55)
                else:
                    self.wave_osc[side] = max(0.0, self.wave_osc[side] - dt_h * 1.45)
                self.prev_vx[side] = vx if abs(vx) > 0.22 else self.prev_vx[side]
            self.prev_palm[side] = (px, py)
            self.prev_t[side] = t

            if is_guarded:
                self.triggers[f"g_{prefix}_snap"].reset()
                self.triggers[f"g_{prefix}_swipe"].reset()
                self.triggers[f"g_{prefix}_wave"].reset()
                self.triggers[f"g_{prefix}_finger_snap"].reset()
                self.snap_armed_t[side] = None
                self.prev_tm_dist[side] = None
                self.air_knob_anchor_y[side] = None
                trig[f"g_{prefix}_snap"] = False
                trig[f"g_{prefix}_swipe"] = False
                trig[f"g_{prefix}_wave"] = False
                trig[f"g_{prefix}_finger_snap"] = False
            else:
                trig[f"g_{prefix}_snap"] = self.triggers[f"g_{prefix}_snap"].update(snap_score, t)
                trig[f"g_{prefix}_swipe"] = self.triggers[f"g_{prefix}_swipe"].update(swipe_score, t)
                trig[f"g_{prefix}_wave"] = self.triggers[f"g_{prefix}_wave"].update(self.wave_osc[side], t)

                # Vero Schiocco di Dita a 2 fasi (pollice 4 + medio 12)
                lms = h.get("landmarks", [])
                if len(lms) >= 21:
                    hs = max(0.06, float(h.get("hand_scale", 0.14)))
                    asp = float(h.get("aspect", 1.33))
                    d_tm = math.hypot((lms[4][0] - lms[12][0]) * asp, lms[4][1] - lms[12][1]) / hs
                    d_ti = math.hypot((lms[4][0] - lms[8][0]) * asp, lms[4][1] - lms[8][1]) / hs
                    d_m_palm = math.hypot((lms[12][0] - lms[0][0]) * asp, lms[12][1] - lms[0][1]) / hs
                    if d_tm < 0.30 and scores.get("fist", 0.0) < 0.55 and d_ti > 0.34:
                        self.snap_armed_t[side] = t
                        self.snap_armed_palm_d[side] = d_m_palm
                    elif self.snap_armed_t[side] is not None:
                        arm_age = t - self.snap_armed_t[side]
                        if arm_age > 0.20:
                            self.snap_armed_t[side] = None
                        elif arm_age >= 0.008:
                            prev_tm = self.prev_tm_dist[side]
                            open_vel = ((d_tm - prev_tm) / dt_h) if (prev_tm is not None and dt_h > 0.0) else 0.0
                            if (open_vel > 1.8 or d_tm > 0.42) and (d_m_palm < self.snap_armed_palm_d[side] - 0.10 or d_m_palm < 1.15) and scores.get("fist", 0.0) < 0.65:
                                self.snap_pulse_until_t[side] = t + 0.075
                                self.snap_armed_t[side] = None
                    self.prev_tm_dist[side] = d_tm
                fsnap_score = 1.0 if t <= self.snap_pulse_until_t[side] else 0.0
                trig[f"g_{prefix}_finger_snap"] = self.triggers[f"g_{prefix}_finger_snap"].update(fsnap_score, t)

                # Air Knob / Pinch-Drag relativo sull'indice (zero salto al rilascio)
                p_act = bool(h.get("pinch_active", [False])[0]) if h.get("pinch_active") else False
                if p_act:
                    if self.air_knob_anchor_y[side] is None:
                        self.air_knob_anchor_y[side] = py
                        self.air_knob_anchor_val[side] = self.air_knob[side]
                    self.air_knob[side] = clamp(self.air_knob_anchor_val[side] + (self.air_knob_anchor_y[side] - py) * 2.2, 0.0, 1.0)
                else:
                    self.air_knob_anchor_y[side] = None

        for s in ("Right", "Left"):
            if s not in seen_sides:
                self.prev_palm[s] = None
                self.prev_t[s] = None
                self.wave_osc[s] = 0.0
                self.snap_armed_t[s] = None
                self.prev_tm_dist[s] = None
                self.air_knob_anchor_y[s] = None

        # Battimani V2 (richiede velocita' di avvicinamento + stima clap_vel) & Sfregamento Mani & Mani Alzate
        clap_score = 0.0
        hands_up_score = 0.0
        if len(primary_hands) >= 2 and not any_edge_guarded:
            h0, h1 = primary_hands[0], primary_hands[1]
            aspect = float(h0.get("aspect", 1.33))
            dist_p = math.hypot((h0["palm"]["x"] - h1["palm"]["x"]) * aspect, h0["palm"]["y"] - h1["palm"]["y"])
            ref_s = max(0.08, (float(h0.get("hand_scale", 0.14)) + float(h1.get("hand_scale", 0.14))) * 0.5)
            norm_d = dist_p / ref_s
            dt_clap = max(1e-3, min(0.2, t - self.prev_clap_t)) if self.prev_clap_t is not None else 0.03
            closing_rate = ((self.prev_clap_dist - norm_d) / dt_clap) if self.prev_clap_dist is not None else 0.0
            if norm_d > 1.38:
                self.clap_armed = True
            if closing_rate > 0.90:
                self.clap_closing_t = t
            if norm_d < 1.18 and self.clap_armed and (closing_rate > 0.90 or (t - self.clap_closing_t) <= 0.10):
                self.clap_vel = clamp(0.35 + max(0.0, closing_rate) * 0.16, 0.35, 1.0)
                self.clap_pulse_until_t = t + 0.075
                self.clap_armed = False
            self.prev_clap_dist = norm_d
            self.prev_clap_t = t
            clap_score = 1.0 if t <= self.clap_pulse_until_t else 0.0

            if norm_d < 1.45:
                rel_y = h0["palm"]["y"] - h1["palm"]["y"]
                if self.prev_rel_y is not None:
                    rub_spd = abs(rel_y - self.prev_rel_y) / dt_clap
                    if rub_spd > 0.30:
                        self.rub_energy = min(1.0, self.rub_energy + clamp(rub_spd * 0.18, 0.08, 0.45))
                    else:
                        self.rub_energy = max(0.0, self.rub_energy - dt_clap * 2.4)
                self.prev_rel_y = rel_y
            else:
                self.prev_rel_y = None
                self.rub_energy = max(0.0, self.rub_energy - dt_clap * 2.4)

            y_thresh = (float(pose_out.get("sh_mid_y", 0.38)) - 0.04) if (pose_out and pose_out.get("detected")) else 0.34
            if h0["palm"]["y"] < y_thresh and h1["palm"]["y"] < y_thresh:
                hands_up_score = 1.0
        else:
            self.prev_clap_dist = None
            self.prev_clap_t = None
            self.prev_rel_y = None
            self.rub_energy = max(0.0, self.rub_energy - 0.08)

        trig["g_clap"] = self.triggers["g_clap"].update(clap_score, t)
        trig["g_hands_up_hold"] = self.triggers["g_hands_up_hold"].update(hands_up_score, t)
        rub_val = clamp(self.rub_filter(self.rub_energy, t), 0.0, 1.0)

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
            if abs(head_yaw - 0.5) > 0.24:
                wink_dx = 0.0
                wink_sx = 0.0
            else:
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
                if abs(vyaw) > 0.70 and (vyaw * self.prev_vyaw) < 0.0:
                    self.yaw_osc = min(1.0, self.yaw_osc + 0.58)
                else:
                    self.yaw_osc = max(0.0, self.yaw_osc - dt * 1.8)
                if abs(vpitch) > 0.60 and (vpitch * self.prev_vpitch) < 0.0:
                    self.pitch_osc = min(1.0, self.pitch_osc + 0.58)
                else:
                    self.pitch_osc = max(0.0, self.pitch_osc - dt * 1.8)
                if abs(vyaw) > 0.35:
                    self.prev_vyaw = vyaw
                if abs(vpitch) > 0.30:
                    self.prev_vpitch = vpitch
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

            hip_vis = float(pose_out.get("hip_vis", min(ldx.get("vis", 1.0), lsx.get("vis", 1.0))))
            hip_y_scr = pose_out.get("hip_mid_y", 0.65) if hip_vis >= 0.40 else pose_out.get("sh_mid_y", 0.35)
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

            if hip_vis >= 0.40:
                squat_score = clamp((hip_y_scr - self.base_hip_y) / max(0.08, torso_h * 0.45), 0.0, 1.0) if ldx["vis"] > 0.30 else 0.0
                step_dx = clamp(((lsx["knee_y"] - ldx["knee_y"]) * -1.0 - 0.05) / 0.14, 0.0, 1.0) if (ldx["vis"] > 0.35 and lsx["vis"] > 0.35) else 0.0
                step_sx = clamp(((ldx["knee_y"] - lsx["knee_y"]) * -1.0 - 0.05) / 0.14, 0.0, 1.0) if (ldx["vis"] > 0.35 and lsx["vis"] > 0.35) else 0.0
            else:
                squat_score = 0.0
                step_dx = 0.0
                step_sx = 0.0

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

        # 1. Associa ogni mano alla propria persona (se >=1 corpo) oppure coppie distinte in close-up
        hand_owners = []
        aspect_ref = float(pose_out.get("aspect", 1.33)) if pose_out else (float(all_hands[0].get("aspect", 1.33)) if all_hands else 1.33)
        if len(all_poses) >= 1 and all_hands:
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
            # Solo close-up davanti alla camera (senza corpi rilevati): tratta ogni paio distinto di mani
            hand_owners = [i for i in range(len(all_hands))]

        dt_soc = max(0.0, min(0.25, t - self.last_social_t)) if self.last_social_t is not None else 0.0
        self.last_social_t = t

        if len(all_hands) >= 2:
            min_norm_d = 9.9
            best_pair = None
            raw_high_five = 0.0
            raw_fist_bump = 0.0
            for i in range(len(all_hands)):
                for j in range(i + 1, len(all_hands)):
                    # Se entrambe le mani appartengono alla stessa persona (1 o 2+ corpi), ignora per i gesti social
                    same_body = (len(all_poses) >= 1 and hand_owners[i] >= 0 and hand_owners[i] == hand_owners[j])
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
                        raw_fist_bump = max(raw_fist_bump, clamp(fist_s, 0.0, 1.0))
                        raw_high_five = max(raw_high_five, clamp(open_s, 0.0, 1.0))
                        kind = "fist" if fist_s > open_s and fist_s > 0.45 else ("high5" if open_s > 0.45 else "touch")
                        touch_links.append([round(ha["palm"]["x"], 4), round(ha["palm"]["y"], 4),
                                            round(hb["palm"]["x"], 4), round(hb["palm"]["y"], 4), kind])

            if best_pair is not None:
                sc_hands_dist = clamp((3.2 - min_norm_d) / 2.2, 0.0, 1.0)
                if self.prev_social_min_d is not None and dt_soc > 1e-4:
                    closing_rate = (self.prev_social_min_d - min_norm_d) / dt_soc
                    if closing_rate > 0.35 and min_norm_d < 2.1:
                        self.social_impact_t = t
                self.prev_social_min_d = min_norm_d
                has_impact_vel = (t - self.social_impact_t) <= 0.18
                if has_impact_vel:
                    high_five_score = raw_high_five
                    fist_bump_score = raw_fist_bump
            else:
                self.prev_social_min_d = None
        else:
            self.prev_social_min_d = None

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
            "clap_vel": round(self.clap_vel, 3),
            "rub_energy": round(rub_val, 3),
            "air_knob_dx": round(self.air_knob["Right"], 3),
            "air_knob_sx": round(self.air_knob["Left"], 3),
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


class AdaptiveLightPreprocessor:
    """
    Pre-processing adattivo della luce a bassissima latenza (<0.05ms probe, 0.00ms bypass in luce buona).
    Supporta modalita' Auto Adattivo (anti-strobo con EMA lenta) e Manuale via Shared Memory.
    """

    def __init__(self):
        self.ema_y = 120.0
        self.ema_std = 45.0
        self._probe_step = 0
        self._cached_gamma = -1.0
        self._cached_lut = None
        self._clahe = None
        self._last_clip = -1.0

    def _get_gamma_lut(self, gamma):
        g = round(clamp(gamma, 0.40, 2.40), 2)
        if self._cached_lut is not None and abs(g - self._cached_gamma) < 0.015:
            return self._cached_lut
        inv_g = 1.0 / g
        table = np.array([((i / 255.0) ** inv_g) * 255.0 for i in range(256)], dtype=np.uint8)
        self._cached_gamma = g
        self._cached_lut = table
        return table

    def _get_clahe(self, strength):
        clip = round(1.0 + clamp(strength, 0.0, 1.0) * 2.5, 2)
        if self._clahe is None or abs(clip - self._last_clip) >= 0.15:
            self._clahe = cv2.createCLAHE(clipLimit=clip, tileGridSize=(6, 6))
            self._last_clip = clip
        return self._clahe

    def process(self, rgb, auto_mode=True, gamma=1.0, clahe=0.0, denoise=0.0, sharpen=0.0, wb=0.0):
        self._probe_step += 1
        if (self._probe_step % 4) == 1 or self._probe_step == 1:
            tiny = cv2.resize(rgb, (64, 36), interpolation=cv2.INTER_NEAREST)
            gray_t = cv2.cvtColor(tiny, cv2.COLOR_RGB2GRAY)
            mean_y = float(np.mean(gray_t))
            std_y = float(np.std(gray_t))
            if self._probe_step == 1:
                self.ema_y = mean_y
                self.ema_std = std_y
            else:
                self.ema_y = self.ema_y * 0.92 + mean_y * 0.08
                self.ema_std = self.ema_std * 0.92 + std_y * 0.08

        status = "OK"
        eff_gamma = clamp(gamma, 0.40, 2.40)
        eff_clahe = clamp(clahe, 0.0, 1.0)
        eff_denoise = clamp(denoise, 0.0, 1.0)
        eff_sharpen = clamp(sharpen, 0.0, 1.0)
        eff_wb = clamp(wb, 0.0, 1.0)

        if auto_mode:
            if 65.0 <= self.ema_y <= 195.0 and self.ema_std >= 28.0:
                return rgb, {"mean_y": round(self.ema_y, 1), "status": "OK", "boost": False}
            eff_gamma = 1.0
            eff_clahe = 0.0
            eff_denoise = 0.0
            eff_sharpen = 0.0
            eff_wb = 0.0
            if self.ema_y < 65.0:
                eff_gamma = clamp(1.0 + (65.0 - self.ema_y) / 42.0, 1.0, 1.95)
                eff_clahe = clamp((65.0 - self.ema_y) / 90.0, 0.15, 0.55)
                eff_denoise = 0.0  # Disabilitato in Auto: il blur gaussiano peggiora il motion blur delle mani veloci
                status = "Buio (Boost)"
            elif self.ema_y > 195.0:
                eff_gamma = clamp(1.0 - (self.ema_y - 195.0) / 120.0, 0.55, 1.0)
                status = "Sovraesp."
            if self.ema_std < 28.0:
                eff_clahe = max(eff_clahe, clamp((28.0 - self.ema_std) / 30.0, 0.20, 0.60))
                if status == "OK":
                    status = "Controluce"
        else:
            if (abs(eff_gamma - 1.0) < 0.03 and eff_clahe < 0.02 and eff_denoise < 0.02
                    and eff_sharpen < 0.02 and eff_wb < 0.02):
                return rgb, {"mean_y": round(self.ema_y, 1), "status": "Manuale (Off)", "boost": False}
            status = "Manuale"

        out = rgb
        if eff_wb >= 0.03:
            means = np.mean(out.reshape(-1, 3), axis=0) + 1e-3
            avg_m = float(np.mean(means))
            gains = np.clip(avg_m / means, 0.55, 1.85)
            blended_g = 1.0 + (gains - 1.0) * eff_wb
            out = np.clip(out.astype(np.float32) * blended_g, 0.0, 255.0).astype(np.uint8)

        if abs(eff_gamma - 1.0) >= 0.03:
            lut = self._get_gamma_lut(eff_gamma)
            out = cv2.LUT(out, lut)

        if eff_clahe >= 0.03:
            ycrcb = cv2.cvtColor(out, cv2.COLOR_RGB2YCrCb)
            y_ch, cr_ch, cb_ch = cv2.split(ycrcb)
            y_ch = self._get_clahe(eff_clahe).apply(y_ch)
            out = cv2.cvtColor(cv2.merge((y_ch, cr_ch, cb_ch)), cv2.COLOR_YCrCb2RGB)

        if eff_denoise >= 0.04:
            k = 3 if eff_denoise < 0.55 else 5
            out = cv2.GaussianBlur(out, (k, k), 0.7 + eff_denoise * 0.9)

        if eff_sharpen >= 0.04:
            amt = clamp(eff_sharpen, 0.0, 0.75) * 0.75
            blur = cv2.GaussianBlur(out, (0, 0), 1.0)
            out = cv2.addWeighted(out, 1.0 + amt, blur, -amt, 0)

        return np.ascontiguousarray(out), {"mean_y": round(self.ema_y, 1), "status": status, "boost": True}


class CrowdSpaceEngine:
    """
    Motore ultra-low-latency (<3-6ms CPU) per Pubblico, Concerti & Mostre Interattive (`hw-crowd-space`):
    - Background subtraction adattivo su 240x135 (con Cattura Sfondo Vuoto e modalita' Mostra lenta)
    - Optical Flow Farneback su 120x68 per energia, direzione onde (wave L->R / R->L) e coerenza collettiva
    - 4 Zone Spaziali 2x2 indipendenti (enter + pulse) + Strobe Guard anti-flash luci palco + Freeze/Hold
    """

    def __init__(self):
        self.bg_gray = None
        self.prev_flow_gray = None
        self.prev_mean_g = None
        self.strobe_hold_until = -10.0
        self.last_bg_seq = -1
        self.last_t = None

        self.energy_f = OneEuroFilter(3.5, 3.0)
        self.density_f = OneEuroFilter(2.4, 2.0)
        self.flow_x_f = OneEuroFilter(3.2, 2.5)
        self.flow_y_f = OneEuroFilter(3.2, 2.5)
        self.sync_f = OneEuroFilter(2.8, 2.2)
        self.zone_f = [OneEuroFilter(3.5, 3.0) for _ in range(4)]

        self.prev_energy = 0.0
        self.prev_zones = [0.0, 0.0, 0.0, 0.0]

        self.triggers = {
            "cr_surge": HysteresisTrigger(0.50, 0.25, 0.25),
            "cr_wave_lr": HysteresisTrigger(0.50, 0.25, 0.25),
            "cr_wave_rl": HysteresisTrigger(0.50, 0.25, 0.25),
            "cr_z1_enter": HysteresisTrigger(0.24, 0.10, 0.18),
            "cr_z2_enter": HysteresisTrigger(0.24, 0.10, 0.18),
            "cr_z3_enter": HysteresisTrigger(0.24, 0.10, 0.18),
            "cr_z4_enter": HysteresisTrigger(0.24, 0.10, 0.18),
            "cr_z1_pulse": HysteresisTrigger(0.50, 0.25, 0.12),
            "cr_z2_pulse": HysteresisTrigger(0.50, 0.25, 0.12),
            "cr_z3_pulse": HysteresisTrigger(0.50, 0.25, 0.12),
            "cr_z4_pulse": HysteresisTrigger(0.50, 0.25, 0.12),
        }
        self.last_out = {
            "cr_energy": 0.0,
            "cr_density": 0.0,
            "cr_flow_x": 0.5,
            "cr_flow_y": 0.5,
            "cr_sync": 0.0,
            "cr_zones": [0.0, 0.0, 0.0, 0.0],
            "triggers": {k: False for k in self.triggers},
        }

    def reset(self):
        self.bg_gray = None
        self.prev_flow_gray = None
        self.prev_mean_g = None
        self.strobe_hold_until = -10.0
        self.last_t = None
        self.energy_f.reset()
        self.density_f.reset()
        self.flow_x_f.reset()
        self.flow_y_f.reset()
        self.sync_f.reset()
        for f in self.zone_f:
            f.reset()
        self.prev_energy = 0.0
        self.prev_zones = [0.0, 0.0, 0.0, 0.0]
        for tr in self.triggers.values():
            tr.reset()
        self.last_out = {
            "cr_energy": 0.0,
            "cr_density": 0.0,
            "cr_flow_x": 0.5,
            "cr_flow_y": 0.5,
            "cr_sync": 0.0,
            "cr_zones": [0.0, 0.0, 0.0, 0.0],
            "triggers": {k: False for k in self.triggers},
        }

    def update(self, rgb, t, sensitivity=0.5, exhibition_mode=False, freeze_hold=False, bg_seq=0, exclude_top=False):
        if bg_seq != self.last_bg_seq:
            self.last_bg_seq = bg_seq
            self.bg_gray = None

        small = cv2.resize(rgb, (240, 135), interpolation=cv2.INTER_AREA)
        gray = cv2.cvtColor(small, cv2.COLOR_RGB2GRAY)
        mean_g = float(np.mean(gray))
        strobe_now = False
        if self.prev_mean_g is not None and abs(mean_g - self.prev_mean_g) > 22.0:
            self.strobe_hold_until = t + 0.25
        self.prev_mean_g = mean_g
        if t <= self.strobe_hold_until:
            strobe_now = True

        if self.bg_gray is None:
            self.bg_gray = gray.astype(np.float32)

        if freeze_hold:
            held = dict(self.last_out)
            held["triggers"] = {k: False for k in self.triggers}
            return held

        sens = clamp(sensitivity, 0.05, 1.0)
        bg_u8 = np.clip(self.bg_gray, 0.0, 255.0).astype(np.uint8)
        diff = cv2.absdiff(gray, bg_u8)
        if exclude_top:
            diff[:24, :] = 0

        thresh = int(round(32.0 - sens * 18.0))
        fg_mask = (diff > max(10, thresh))

        if not strobe_now:
            bg_alpha = 0.004 if exhibition_mode else 0.025
            cv2.accumulateWeighted(gray.astype(np.float32), self.bg_gray, bg_alpha)

        h_g, w_g = fg_mask.shape
        mh, mw = h_g // 2, w_g // 2
        quads = (
            fg_mask[:mh, :mw],
            fg_mask[:mh, mw:],
            fg_mask[mh:, :mw],
            fg_mask[mh:, mw:],
        )
        raw_dens = float(np.mean(fg_mask))
        # Compressione logaritmica soft-knee anti-saturazione in folla fitta
        dens_comp = math.log1p(raw_dens * 7.5 * (0.6 + sens * 0.9)) / math.log1p(7.5)
        density = clamp(self.density_f(dens_comp, t), 0.0, 1.0)

        flow_small = cv2.resize(gray, (120, 68), interpolation=cv2.INTER_AREA)
        if exclude_top:
            flow_small[:12, :] = 0

        raw_energy = 0.0
        raw_fx = 0.5
        raw_fy = 0.5
        raw_sync = 0.0
        if self.prev_flow_gray is not None and not strobe_now:
            flow = cv2.calcOpticalFlowFarneback(
                self.prev_flow_gray, flow_small, None,
                0.5, 2, 9, 2, 5, 1.1, 0
            )
            fx = flow[..., 0]
            fy = flow[..., 1]
            mag = np.sqrt(fx * fx + fy * fy)
            active_m = mag > (0.45 - sens * 0.20)
            mean_mag = float(np.mean(mag))
            raw_energy = math.log1p(mean_mag * (0.8 + sens * 1.4)) / math.log1p(4.0)
            if np.any(active_m):
                mfx = float(np.mean(fx[active_m]))
                mfy = float(np.mean(fy[active_m]))
                am_mag = float(np.mean(mag[active_m])) + 1e-4
                raw_fx = clamp(0.5 + (mfx / 3.0) * 0.5, 0.0, 1.0)
                raw_fy = clamp(0.5 + (-mfy / 3.0) * 0.5, 0.0, 1.0)
                raw_sync = clamp(math.hypot(mfx, mfy) / am_mag, 0.0, 1.0)
        self.prev_flow_gray = flow_small

        energy = clamp(self.energy_f(raw_energy, t), 0.0, 1.0)
        flow_x = clamp(self.flow_x_f(raw_fx, t), 0.0, 1.0)
        flow_y = clamp(self.flow_y_f(raw_fy, t), 0.0, 1.0)
        sync = clamp(self.sync_f(raw_sync, t), 0.0, 1.0)

        zones = []
        trig = {}
        for zi, qm in enumerate(quads):
            q_raw = float(np.mean(qm))
            q_comp = math.log1p(q_raw * 9.0 * (0.6 + sens * 0.9)) / math.log1p(9.0)
            zv = clamp(self.zone_f[zi](q_comp, t), 0.0, 1.0)
            zones.append(round(zv, 3))
            trig[f"cr_z{zi + 1}_enter"] = self.triggers[f"cr_z{zi + 1}_enter"].update(zv, t)
            z_jump = zv - self.prev_zones[zi]
            z_pulse_score = 1.0 if (not strobe_now and z_jump > 0.14 and zv > 0.22) else 0.0
            trig[f"cr_z{zi + 1}_pulse"] = self.triggers[f"cr_z{zi + 1}_pulse"].update(z_pulse_score, t)
            self.prev_zones[zi] = zv

        surge_score = 1.0 if (not strobe_now and (energy - self.prev_energy) > 0.18 and energy > 0.38) else 0.0
        self.prev_energy = energy
        wave_lr_score = 1.0 if (not strobe_now and flow_x > 0.72 and sync > 0.42 and energy > 0.18) else 0.0
        wave_rl_score = 1.0 if (not strobe_now and flow_x < 0.28 and sync > 0.42 and energy > 0.18) else 0.0

        trig["cr_surge"] = self.triggers["cr_surge"].update(surge_score, t)
        trig["cr_wave_lr"] = self.triggers["cr_wave_lr"].update(wave_lr_score, t)
        trig["cr_wave_rl"] = self.triggers["cr_wave_rl"].update(wave_rl_score, t)

        self.last_t = t
        self.last_out = {
            "cr_energy": round(energy, 3),
            "cr_density": round(density, 3),
            "cr_flow_x": round(flow_x, 3),
            "cr_flow_y": round(flow_y, 3),
            "cr_sync": round(sync, 3),
            "cr_zones": zones,
            "triggers": trig,
        }
        return self.last_out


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
            poses_out = []
            for p_idx in range(min(n_boxes, 3)):
                base_off = p_idx * 34
                lms_33 = [_SimplePoseLM(0.5, 0.5, 0.0, 0.0) for _ in range(33)]
                for mp_i, nv_i in self.MP_FROM_NVAR.items():
                    idx = base_off + nv_i
                    pt2 = self._kps2d[idx]
                    pt3 = self._kps3d[idx]
                    conf = float(self._kp_conf[idx])
                    lms_33[mp_i] = _SimplePoseLM(
                        clamp(pt2.x * inv_w, 0.0, 1.0),
                        clamp(pt2.y * inv_h, 0.0, 1.0),
                        pt3.z * 0.001,
                        clamp(conf, 0.0, 1.0),
                    )
                poses_out.append(lms_33)
            return types.SimpleNamespace(pose_landmarks=poses_out)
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


class LazyRoiHandRecovery:
    """
    Detector isolato in RunningMode.IMAGE istanziato on-demand per recuperare una mano veloce
    persa per motion blur al centro dello schermo, senza sporcare il tracker VIDEO principale.
    """

    def __init__(self, task_path):
        self.task_path = task_path
        self.det = None
        self.init_failed = False
        self.last_try_t = 0.0
        self.cooldown_s = 0.035

    def _ensure_init(self):
        if self.det is not None or self.init_failed:
            return self.det is not None
        if not os.path.exists(self.task_path):
            self.init_failed = True
            return False
        try:
            opts = vision.HandLandmarkerOptions(
                base_options=python.BaseOptions(model_asset_path=self.task_path),
                running_mode=vision.RunningMode.IMAGE,
                num_hands=1,
                min_hand_detection_confidence=0.20,
                min_hand_presence_confidence=0.20,
            )
            self.det = vision.HandLandmarker.create_from_options(opts)
            return True
        except Exception as e:
            log_msg(f"LazyRoiHandRecovery disabilitato: {e}")
            self.init_failed = True
            return False

    def recover(self, rgb, pred_pos, hand_scale, now_s, mirror, invert_sides, cooldown_override=None):
        eff_cd = self.cooldown_s if cooldown_override is None else float(cooldown_override)
        if (now_s - self.last_try_t) < eff_cd:
            return None
        self.last_try_t = now_s
        if not self._ensure_init():
            return None
        h, w = rgb.shape[:2]
        if h < 32 or w < 32:
            return None
        half_n = clamp(max(0.22, float(hand_scale) * 2.1), 0.22, 0.36)
        rx = max(24, int(round(half_n * w)))
        ry = max(24, int(round(half_n * h)))
        cx_px = int(round(clamp(pred_pos[0], 0.0, 1.0) * w))
        cy_px = int(round(clamp(pred_pos[1], 0.0, 1.0) * h))
        x0 = max(0, cx_px - rx)
        y0 = max(0, cy_px - ry)
        x1 = min(w, cx_px + rx)
        y1 = min(h, cy_px + ry)
        cw = x1 - x0
        ch = y1 - y0
        if cw < 32 or ch < 32:
            return None
        crop = rgb[y0:y1, x0:x1]
        blur = cv2.GaussianBlur(crop, (0, 0), 1.2)
        sharp = cv2.addWeighted(crop, 1.75, blur, -0.75, 0)
        mp_crop = mp.Image(image_format=mp.ImageFormat.SRGB, data=np.ascontiguousarray(sharp))
        res = self.det.detect(mp_crop)
        if not res or not res.hand_landmarks:
            return None
        raw_crop_lms = res.hand_landmarks[0]
        inv_w = 1.0 / float(w)
        inv_h = 1.0 / float(h)
        mapped_lms = [
            _SimpleLM(
                clamp((x0 + lm.x * cw) * inv_w, 0.0, 1.0),
                clamp((y0 + lm.y * ch) * inv_h, 0.0, 1.0),
                lm.z,
            )
            for lm in raw_crop_lms
        ]
        mp_cat = "Left"
        score = 0.65
        if res.handedness and len(res.handedness) > 0 and len(res.handedness[0]) > 0:
            mp_cat = res.handedness[0][0].category_name
            score = float(res.handedness[0][0].score)
        cx = (mapped_lms[0].x + mapped_lms[5].x + mapped_lms[9].x + mapped_lms[17].x) * 0.25
        cy = (mapped_lms[0].y + mapped_lms[5].y + mapped_lms[9].y + mapped_lms[17].y) * 0.25
        w_lms = res.hand_world_landmarks[0] if (getattr(res, "hand_world_landmarks", None) and len(res.hand_world_landmarks) > 0) else None
        return {
            "raw_lms": mapped_lms,
            "world_lms": w_lms,
            "pos": (cx, cy),
            "native_side": resolve_hand_side(mp_cat, mirror, invert_sides),
            "score": score,
        }

    def close(self):
        if self.det is not None:
            try:
                self.det.close()
            except Exception:
                pass
            self.det = None


class AdaptiveHandVideoDetector:
    """
    Gestore lazy multi-count (num_hands in 1, 2, 4) in RunningMode.VIDEO.
    Elimina il detector thrashing: usa num_hands=1 in Solo DX/SX, 2 in standard, 4 solo in Social multi-persona.
    """

    def __init__(self, task_path):
        self.task_path = task_path
        self._dets = {}
        self._ts = {}
        self.active_n = 2
        det2, self.err = self._make(task_path, 2)
        if det2 is not None:
            self._dets[2] = det2
            self._ts[2] = 0
        self.ready = det2 is not None

    @staticmethod
    def _make(task_path, num_hands):
        if not os.path.exists(task_path):
            return None, f"Modello mani mancante: {os.path.basename(task_path)}"
        try:
            opts = vision.HandLandmarkerOptions(
                base_options=python.BaseOptions(model_asset_path=task_path),
                running_mode=vision.RunningMode.VIDEO,
                num_hands=num_hands,
                min_hand_detection_confidence=0.32,
                min_hand_presence_confidence=0.22,
                min_tracking_confidence=0.20,
            )
            return vision.HandLandmarker.create_from_options(opts), ""
        except Exception as e:
            return None, f"Errore HandLandmarker({num_hands}): {e}"

    def set_num_hands(self, target_n):
        n = 4 if target_n >= 4 else (1 if target_n <= 1 else 2)
        self.active_n = n
        if n not in self._dets:
            d, err = self._make(self.task_path, n)
            if d is not None:
                self._dets[n] = d
                self._ts[n] = 0
            elif err:
                self.err = err

    def detect_for_video(self, mp_img, ts_ms):
        if not self.ready:
            return None
        n = self.active_n if self.active_n in self._dets else (2 if 2 in self._dets else next(iter(self._dets)))
        ts_val = max(self._ts.get(n, 0) + 1, int(ts_ms))
        self._ts[n] = ts_val
        return self._dets[n].detect_for_video(mp_img, ts_val)

    def close(self):
        for d in self._dets.values():
            try:
                d.close()
            except Exception:
                pass
        self._dets.clear()


class AdaptivePoseVideoDetector:
    """
    Gestore lazy multi-count (num_poses in 1, 2) in RunningMode.VIDEO.
    Usa num_poses=1 di default per massima velocita', e num_poses=2 solo in Social multi-persona.
    """

    def __init__(self, task_path):
        self.task_path = task_path
        self._dets = {}
        self._ts = {}
        self.active_n = 1
        det1, self.err = self._make(task_path, 1)
        if det1 is not None:
            self._dets[1] = det1
            self._ts[1] = 0
        self.ready = det1 is not None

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

    def set_num_poses(self, target_n):
        n = 2 if target_n >= 2 else 1
        self.active_n = n
        if n not in self._dets:
            d, err = self._make(self.task_path, n)
            if d is not None:
                self._dets[n] = d
                self._ts[n] = 0
            elif err:
                self.err = err

    def detect_for_video(self, mp_img, ts_ms):
        if not self.ready:
            return None
        n = self.active_n if self.active_n in self._dets else (1 if 1 in self._dets else next(iter(self._dets)))
        ts_val = max(self._ts.get(n, 0) + 1, int(ts_ms))
        self._ts[n] = ts_val
        return self._dets[n].detect_for_video(mp_img, ts_val)

    def close(self):
        for d in self._dets.values():
            try:
                d.close()
            except Exception:
                pass
        self._dets.clear()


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
            output_facial_transformation_matrixes=True,
        )
        return vision.FaceLandmarker.create_from_options(opts), ""
    except Exception as e:
        return None, f"Errore FaceLandmarker: {e}"


def create_pose_detector(task_path):
    det = AdaptivePoseVideoDetector(task_path)
    return (det if det.ready else None), det.err


def _warmup_video_detector(det, ts_ms=1):
    """Esegue un'inferenza dummy 64x64 per pre-compilare i buffer TFLite/XNNPACK prima della webcam."""
    if det is None:
        return 0
    try:
        dummy_rgb = np.zeros((64, 64, 3), dtype=np.uint8)
        dummy_img = mp.Image(image_format=mp.ImageFormat.SRGB, data=dummy_rgb)
        det.detect_for_video(dummy_img, int(ts_ms))
        return int(ts_ms)
    except Exception as e:
        log_msg(f"Warmup detector saltato: {e}")
        return 0


def _load_face_bg(task_path):
    t0 = time.perf_counter()
    det, err = create_face_detector(task_path)
    warmed_ts = _warmup_video_detector(det, 1) if det is not None else 0
    return det, err, warmed_ts, (time.perf_counter() - t0) * 1000.0


def _load_pose_bg(task_path):
    t0 = time.perf_counter()
    det, err = create_pose_detector(task_path)
    if det is not None:
        _warmup_video_detector(det, 1)
    maxine = NvidiaMaxinePoseEngine()
    return det, err, maxine, (time.perf_counter() - t0) * 1000.0


def _load_rtmw_bg():
    t0 = time.perf_counter()
    try:
        script_dir = os.path.dirname(os.path.abspath(__file__))
        if script_dir not in sys.path:
            sys.path.insert(0, script_dir)
        from onnx_wholebody_engine import OnnxWholeBodyEngine
        eng = OnnxWholeBodyEngine()
        return eng, eng.err, (time.perf_counter() - t0) * 1000.0
    except Exception as e:
        return None, f"ONNX WholeBody disabilitato: {e}", (time.perf_counter() - t0) * 1000.0


def main():
    port = 47810
    if len(sys.argv) > 1:
        try:
            port = int(sys.argv[1])
        except Exception:
            pass

    t_boot0 = time.perf_counter()
    log_msg(f"Worker MiMO Vision avviato (Hands-First Boot + Dual-SHM). PID={os.getpid()}, Port={port}")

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
    full_pose_path = resolve_task_path("pose_landmarker_full.task")
    pose_path = full_pose_path if os.path.exists(full_pose_path) else resolve_task_path("pose_landmarker_lite.task")

    # Avvio prioritario sulle Mani: carica e scalda subito HandLandmarker prima di Face/Pose
    hand_detector, hand_err = create_hand_detector(hand_path)
    if hand_detector is not None:
        _warmup_video_detector(hand_detector, 1)

    face_detector, face_err = None, ""
    pose_detector, pose_err = None, ""
    maxine_pose = None
    rtmw_engine = None
    rtmw_err = ""

    hands_boot_ms = (time.perf_counter() - t_boot0) * 1000.0
    log_msg(f"Mani pronte + warm-up in {hands_boot_ms:.0f}ms | {hand_err or 'Hands OK'}")

    pool = ThreadPoolExecutor(max_workers=3)
    bg_loader_pool = ThreadPoolExecutor(max_workers=3)

    tracker = HandSlotTracker()
    flow_bridge = HandOpticalFlowBridge()
    roi_recovery = LazyRoiHandRecovery(hand_path)
    face_smoother = FaceSmootherState()
    pose_smoother = PoseSmootherState()
    gesture_engine = GestureEngine()
    crowd_engine = CrowdSpaceEngine()
    last_light_info = {"mean_y": 120.0, "status": "OK", "boost": False}

    shm_reader = Win32SharedFrameReader(port)
    res_writer = Win32SharedResultWriter(port)
    bin_writer = Win32BinaryHandSeqlockWriter(port)

    base_url = f"http://127.0.0.1:{port}"
    http_state = {"session": None}

    last_seq = -1
    last_ts_ms = 1
    face_ts_ms = 0
    infer_step = 0
    last_inf_ms = 0.0
    last_pose_fresh_t = -10.0
    last_frame_sig = None
    dup_frame_streak = 0
    hw_ts_base_us = 0
    hw_ts_anchor_s = 0.0
    last_hw_ts_us = 0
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
        sess = _get_http_session(http_state)
        sess.post(
            f"{base_url}/data",
            data=json.dumps(payload, separators=(",", ":")),
            headers={"Content-Type": "application/json"},
            timeout=0.35,
        )

    # Notifica immediata a MiMO Hub appena HandLandmarker e' pronto
    try:
        post_payload({
            "type": "vision_health",
            "source": "pc_mediapipe",
            "backend": "MediaPipe Hands-First (Dual-SHM)",
            "shm": shm_reader._try_attach(),
            "res_shm": res_writer._try_attach(),
            "ready": (hand_detector is not None),
            "hands_ready": hand_detector is not None,
            "face_ready": False,
            "pose_ready": False,
            "error": "",
            "fps": 0,
            "inference_ms": 0.0,
        })
        last_health_post = time.perf_counter()
    except Exception:
        pass

    # Caricamento 100% lazy di Volto, Corpo e RTMW: avvio in ~0.9s senza caricare 2x DirectML / 13s di boot!
    fut_bg_face = None
    fut_bg_pose = None
    fut_bg_rtmw = None
    face_tried = False
    pose_tried = False
    rtmw_tried = False

    try:
        while True:
            try:
                now_s = time.perf_counter()
                if fut_bg_face is not None and fut_bg_face.done():
                    try:
                        f_det, f_err, f_w_ts, f_ms = fut_bg_face.result()
                        face_detector, face_err = f_det, f_err
                        face_ts_ms = max(face_ts_ms, f_w_ts)
                        log_msg(f"Face pronto in background ({f_ms:.0f}ms) | {face_err or 'Face OK'}")
                    except Exception as e:
                        face_err = f"Errore bg Face: {e}"
                    fut_bg_face = None
                    last_health_post = 0.0

                if fut_bg_pose is not None and fut_bg_pose.done():
                    try:
                        p_det, p_err, m_pose, p_ms = fut_bg_pose.result()
                        pose_detector, pose_err, maxine_pose = p_det, p_err, m_pose
                        log_msg(f"Pose pronto in background ({p_ms:.0f}ms) | {pose_err or 'Pose OK'}")
                    except Exception as e:
                        pose_err = f"Errore bg Pose: {e}"
                    fut_bg_pose = None
                    last_health_post = 0.0

                if fut_bg_rtmw is not None and fut_bg_rtmw.done():
                    try:
                        r_eng, r_err, r_ms = fut_bg_rtmw.result()
                        rtmw_engine, rtmw_err = r_eng, r_err
                        if r_eng is not None and r_eng.available:
                            log_msg(f"RTMW WholeBody pronto in {r_ms:.0f}ms | Provider={r_eng.provider_name} (GPU={r_eng.is_gpu})")
                        else:
                            log_msg(f"RTMW WholeBody non attivo: {r_err}")
                    except Exception as e:
                        rtmw_err = f"Errore bg RTMW: {e}"
                        log_msg(rtmw_err)
                    fut_bg_rtmw = None
                    last_health_post = 0.0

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
                enable_crowd = False
                mirror = True
                invert_sides = False
                kinematic_lead = True
                backend_mode = 0
                pinch_sens = 1.0
                light_auto = True
                light_gamma = 1.0
                light_clahe = 0.0
                light_denoise = 0.0
                light_sharpen = 0.0
                light_wb = 0.0
                crowd_exhibition = False
                crowd_freeze = False
                crowd_sens = 0.5
                crowd_bg_seq = 0
                crowd_excl_top = False
                social_multi = False
                hand_filter_mode = 0
                spatial_zone_mode = False
                wired_hands_mask = 0
                manual_swap_seq = None
                upper_body_anchor = True

                shm_pkt = shm_reader.read_next_frame(last_seq, wait_ms=65)
                if shm_pkt is not None:
                    consecutive_conn_errors = 0
                    fl = shm_pkt["flags"]
                    enable_hands = (fl & 1) != 0
                    enable_face = (fl & 2) != 0
                    enable_pose = (fl & 4) != 0
                    enable_crowd = (fl & 64) != 0
                    mirror = (fl & 8) != 0
                    invert_sides = (fl & 16) != 0
                    # Se il chiamante (es. vecchio test SHM) non imposta bit >=256, mantieni kinematic_lead=True
                    kinematic_lead = ((fl & 256) != 0) if (fl >= 256) else True
                    backend_mode = (fl >> 9) & 3
                    if (fl & 16384) != 0:
                        light_auto = (fl & 2048) != 0
                        crowd_exhibition = (fl & 4096) != 0
                        crowd_freeze = (fl & 8192) != 0
                        pa = int(shm_pkt.get("pack_a", 0))
                        pb = int(shm_pkt.get("pack_b", 0))
                        light_gamma = clamp((pa & 0xFF) / 100.0, 0.40, 2.40)
                        light_clahe = clamp(((pa >> 8) & 0xFF) / 100.0, 0.0, 1.0)
                        light_denoise = clamp(((pa >> 16) & 0xFF) / 100.0, 0.0, 1.0)
                        light_sharpen = clamp(((pa >> 24) & 0xFF) / 100.0, 0.0, 1.0)
                        light_wb = clamp((pb & 0xFF) / 100.0, 0.0, 1.0)
                        crowd_sens = clamp(((pb >> 8) & 0xFF) / 100.0, 0.05, 1.0)
                        crowd_bg_seq = (pb >> 16) & 0xFF
                        crowd_excl_top = (((pb >> 24) & 0xFF) & 1) != 0
                    if (fl >= (1 << 15)):
                        social_multi = (fl & (1 << 15)) != 0
                        hand_filter_mode = (fl >> 16) & 3
                        spatial_zone_mode = (fl & (1 << 18)) != 0
                        wired_hands_mask = (fl >> 19) & 3
                        manual_swap_seq = (fl >> 21) & 0xF
                        upper_body_anchor = (fl & (1 << 25)) != 0
                    pinch_sens = clamp(shm_pkt.get("pinch_sens", 1.0), 0.65, 1.60)
                    if shm_pkt["has_new"]:
                        last_seq = shm_pkt["seq"]
                        rgb = shm_pkt["rgb"]
                        img_w = shm_pkt["w"]
                        img_h = shm_pkt["h"]
                else:
                    sess = _get_http_session(http_state)
                    r = sess.get(f"{base_url}/frame.jpg?last={last_seq}", timeout=0.6)
                    consecutive_conn_errors = 0
                    hdrs = r.headers
                    enable_hands = hdrs.get("X-MiMO-Hands", "1") != "0"
                    enable_face = hdrs.get("X-MiMO-Face", "0") == "1"
                    enable_pose = hdrs.get("X-MiMO-Pose", "0") == "1"
                    enable_crowd = hdrs.get("X-MiMO-Crowd", "0") == "1"
                    mirror = hdrs.get("X-MiMO-Mirror", "1") != "0"
                    invert_sides = hdrs.get("X-MiMO-InvertSides", "0") == "1"
                    kinematic_lead = hdrs.get("X-MiMO-Lead", "1") != "0"
                    light_auto = hdrs.get("X-MiMO-LightAuto", "1") != "0"
                    social_multi = hdrs.get("X-MiMO-Social", "0") == "1"
                    spatial_zone_mode = hdrs.get("X-MiMO-ZoneMode", "0") == "1"
                    upper_body_anchor = hdrs.get("X-MiMO-UpperAnchor", "1") != "0"
                    try:
                        hand_filter_mode = int(hdrs.get("X-MiMO-HandFilter", "0"))
                    except Exception:
                        hand_filter_mode = 0
                    try:
                        wired_hands_mask = int(hdrs.get("X-MiMO-WiredMask", "0"))
                    except Exception:
                        wired_hands_mask = 0
                    try:
                        manual_swap_seq = int(hdrs.get("X-MiMO-SwapSeq", "0"))
                    except Exception:
                        manual_swap_seq = None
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
                    flow_bridge.reset()
                    for sl in tracker.slots.values():
                        sl.reset_state(clear_memory=True)
                    gesture_engine.reset_hands()
                if not enable_face:
                    face_smoother.reset()
                    gesture_engine.reset_face()
                    cached_face_out = {"detected": False}
                if not enable_pose:
                    pose_smoother.reset()
                    gesture_engine.reset_body()
                    cached_pose_out = {"detected": False, "extra_poses": [], "all_poses": []}
                    last_pose_fresh_t = -10.0
                if not enable_hands and not enable_pose:
                    gesture_engine.reset_social()
                if not enable_crowd:
                    crowd_engine.reset()

                has_maxine = (maxine_pose is not None and maxine_pose.available)
                has_rtmw = (rtmw_engine is not None and rtmw_engine.available)

                # Caricamento su domanda: niente RTMW se l'utente ha scelto MP Video CPU (mode 2)!
                if enable_face and not face_tried and fut_bg_face is None and face_detector is None:
                    face_tried = True
                    fut_bg_face = bg_loader_pool.submit(_load_face_bg, face_path)
                if backend_mode in (0, 1) and (not social_multi) and not rtmw_tried and fut_bg_rtmw is None and rtmw_engine is None:
                    rtmw_tried = True
                    fut_bg_rtmw = bg_loader_pool.submit(_load_rtmw_bg)
                if enable_pose and not has_rtmw and not pose_tried and fut_bg_pose is None and pose_detector is None:
                    pose_tried = True
                    fut_bg_pose = bg_loader_pool.submit(_load_pose_bg, pose_path)

                use_rtmw_gpu = (backend_mode in (0, 1)) and has_rtmw and (not social_multi)
                use_maxine_pose = (backend_mode == 1) and has_maxine and (not use_rtmw_gpu)
                if use_rtmw_gpu:
                    active_backend_label = (
                        "RTX DirectML + RTMW WholeBody (133pt)"
                        if rtmw_engine.is_gpu
                        else "ONNX RTMW WholeBody (133pt)"
                    )
                elif use_maxine_pose:
                    active_backend_label = "NVIDIA Maxine TensorRT (RTX) + MP Video"
                else:
                    active_backend_label = "MediaPipe VIDEO + PyrLK"

                # Seleziona num_hands / num_poses dinamici (Blocco 1.2: zero detector thrashing!)
                if hand_detector is not None:
                    want_hands = 4 if social_multi else (1 if hand_filter_mode in (1, 2) else 2)
                    hand_detector.set_num_hands(want_hands)
                if pose_detector is not None:
                    pose_detector.set_num_poses(2 if social_multi else 1)

                err_parts = [e for e in (
                    hand_err if enable_hands else "",
                    face_err if enable_face else "",
                    pose_err if (enable_pose and not use_maxine_pose) else "",
                ) if e]
                status_err = " | ".join(err_parts)

                if rgb is not None and img_w > 0 and img_h > 0:
                    # Timestamp hardware del sensore (MediaFoundation llTimestamp): elimina jitter di scheduling su dt!
                    sensor_t = now_s
                    cap_ts_us = int(shm_pkt.get("capture_ts_us", 0)) if shm_pkt is not None else 0
                    if cap_ts_us > 0:
                        if hw_ts_base_us == 0 or cap_ts_us < last_hw_ts_us or (cap_ts_us - last_hw_ts_us) > 250000:
                            hw_ts_base_us = cap_ts_us
                            hw_ts_anchor_s = now_s
                        last_hw_ts_us = cap_ts_us
                        sensor_t = hw_ts_anchor_s + (cap_ts_us - hw_ts_base_us) * 1e-6

                    # Protezione anti-frame-duplicato Wi-Fi (<0.02ms): evita di frenare PyrLK/velocita'
                    # quando Camo Wi-Fi ripete lo stesso identico fotogramma per 1-2 tick.
                    frame_sig = rgb[::32, ::32, 1].tobytes()
                    any_slot_active = any(_sl.active for _sl in tracker.slots.values())
                    if frame_sig == last_frame_sig:
                        dup_frame_streak += 1
                        if enable_hands and (not enable_face) and (not enable_pose) and (not enable_crowd) and any_slot_active and dup_frame_streak < 3:
                            continue
                    else:
                        last_frame_sig = frame_sig
                        dup_frame_streak = 0

                    if enable_pose and use_maxine_pose:
                        maxine_pose._ensure_loaded(img_w, img_h)
                    t_inf0 = time.perf_counter()
                    # La correzione luce (Auto / Manuale) e' ora applicata a monte in C++ (MimoLightProcessor.h)
                    # sia per GPU Nativo che per Python: evitiamo il doppio processamento e misuriamo solo la luma!
                    proc_rgb = rgb
                    tiny_y = cv2.resize(rgb, (32, 18), interpolation=cv2.INTER_NEAREST)
                    mean_y_val = float(np.mean(tiny_y))
                    last_light_info = {
                        "mean_y": round(mean_y_val, 1),
                        "status": "Auto (C++)" if light_auto else "Manuale (C++)",
                        "boost": bool(not light_auto or mean_y_val < 78.0 or mean_y_val > 195.0),
                    }
                    mp_img = mp.Image(image_format=mp.ImageFormat.SRGB, data=proc_rgb)

                    ts_ms = int(now_s * 1000.0)
                    if ts_ms <= last_ts_ms:
                        ts_ms = last_ts_ms + 1
                    last_ts_ms = ts_ms
                    infer_step += 1

                    # Priorita' 60fps sulle Mani: quando RTMW WholeBody GPU e' attivo gestisce Mani+Corpo in 1 passaggio!
                    all_three_cpu = (enable_hands and enable_face and enable_pose and (not use_maxine_pose) and (not use_rtmw_gpu) and infer_step > 1 and last_inf_ms > 22.0)
                    run_face_now = enable_face and (not all_three_cpu or (infer_step % 2 == 0))
                    run_pose_now = enable_pose and (not use_rtmw_gpu) and (not all_three_cpu or (infer_step % 2 == 1))

                    fut_rtmw = pool.submit(rtmw_engine.infer, proc_rgb, mirror, invert_sides) if (use_rtmw_gpu and (enable_hands or enable_pose)) else None
                    fut_h = pool.submit(hand_detector.detect_for_video, mp_img, ts_ms) if (enable_hands and (not use_rtmw_gpu) and hand_detector is not None) else None
                    # Optical Flow PyrLK eseguito in parallelo (0ms di latenza aggiuntiva sul frame!)
                    flow_w = 0
                    flow_h = 0
                    if enable_hands and (hand_detector is not None or use_rtmw_gpu):
                        flow_gray, flow_w, flow_h = flow_bridge.prepare_gray(proc_rgb)
                        flow_bridge.predict_slots(tracker.slots, proc_rgb, flow_gray, flow_w, flow_h)

                    fut_c = pool.submit(
                        crowd_engine.update, proc_rgb, now_s,
                        crowd_sens, crowd_exhibition, crowd_freeze, crowd_bg_seq, crowd_excl_top
                    ) if enable_crowd else None
                    fut_f = None
                    if run_face_now and face_detector is not None:
                        face_ts_ms = max(face_ts_ms + 1, ts_ms)
                        fut_f = pool.submit(face_detector.detect_for_video, mp_img, face_ts_ms)

                    fut_p = None
                    if run_pose_now:
                        if use_maxine_pose:
                            def _run_pose_gpu_or_cpu():
                                r_gpu = maxine_pose.detect_pose(proc_rgb)
                                if r_gpu is not None and getattr(r_gpu, "pose_landmarks", None):
                                    return r_gpu
                                return pose_detector.detect_for_video(mp_img, ts_ms) if pose_detector is not None else r_gpu
                            fut_p = pool.submit(_run_pose_gpu_or_cpu)
                        elif pose_detector is not None:
                            fut_p = pool.submit(pose_detector.detect_for_video, mp_img, ts_ms)

                    face_out = cached_face_out if enable_face else {"detected": False}
                    if fut_f is not None:
                        f_res = fut_f.result()
                        face_out = extract_face_metrics(f_res, mirror, invert_sides, sensor_t, face_smoother)
                        cached_face_out = face_out

                    rtmw_out = fut_rtmw.result() if fut_rtmw is not None else None
                    pose_out = cached_pose_out if enable_pose else {"detected": False, "extra_poses": [], "all_poses": []}
                    if use_rtmw_gpu and enable_pose and rtmw_out is not None and rtmw_out.get("pose_joints"):
                        pj = rtmw_out["pose_joints"]
                        if rtmw_out.get("pose_detected") and len(pj) >= 17:
                            sh_mx = 0.5 * (pj[1][0] + pj[2][0])
                            sh_my = 0.5 * (pj[1][1] + pj[2][1])
                            hip_mx = 0.5 * (pj[7][0] + pj[8][0])
                            hip_my = 0.5 * (pj[7][1] + pj[8][1])
                            pose_out = {
                                "detected": True,
                                "lost_frames": 0,
                                "torso_h": 0.30,
                                "hip_vis": round(min(pj[7][2], pj[8][2]), 2),
                                "sh_mid_y": round(sh_my, 4),
                                "hip_mid_y": round(hip_my, 4),
                                "aspect": float(img_w) / float(max(1, img_h)),
                                "core": {
                                    "body_x": round(0.5 * (sh_mx + hip_mx), 3),
                                    "body_y": round(1.0 - 0.5 * (sh_my + hip_my), 3),
                                    "body_z": 0.5,
                                    "head_x": round(pj[0][0], 3),
                                    "head_y": round(1.0 - pj[0][1], 3),
                                    "torso_lean": 0.5,
                                },
                                "arm_dx": {"x": round(pj[5][0], 3), "y": round(1.0 - pj[5][1], 3), "elbow_x": round(pj[3][0], 3), "elbow_y": round(1.0 - pj[3][1], 3), "bend": 0.3, "raise": clamp(0.35 + (pj[1][1] - pj[5][1]) * 1.8, 0.0, 1.0), "vis": round(pj[5][2], 2)},
                                "arm_sx": {"x": round(pj[6][0], 3), "y": round(1.0 - pj[6][1], 3), "elbow_x": round(pj[4][0], 3), "elbow_y": round(1.0 - pj[4][1], 3), "bend": 0.3, "raise": clamp(0.35 + (pj[2][1] - pj[6][1]) * 1.8, 0.0, 1.0), "vis": round(pj[6][2], 2)},
                                "leg_dx": {"hip_y": round(1.0 - pj[7][1], 3), "knee_x": round(pj[9][0], 3), "knee_y": round(1.0 - pj[9][1], 3), "ankle_x": round(pj[11][0], 3), "ankle_y": round(1.0 - pj[11][1], 3), "vis": round(pj[11][2], 2)},
                                "leg_sx": {"hip_y": round(1.0 - pj[8][1], 3), "knee_x": round(pj[10][0], 3), "knee_y": round(1.0 - pj[10][1], 3), "ankle_x": round(pj[12][0], 3), "ankle_y": round(1.0 - pj[12][1], 3), "vis": round(pj[12][2], 2)},
                                "joints": [[round(pt[0], 4), round(pt[1], 4), round(pt[2], 2)] for pt in pj],
                                "extra_poses": [],
                            }
                            cached_pose_out = pose_out
                            last_pose_fresh_t = now_s
                    elif fut_p is not None:
                        p_res = fut_p.result()
                        if p_res is not None:
                            pose_out = extract_pose_metrics(p_res, mirror, invert_sides, img_w, img_h, sensor_t, pose_smoother)
                            cached_pose_out = pose_out
                            last_pose_fresh_t = now_s
                    tracker_pose_out = pose_out if (enable_pose and (now_s - last_pose_fresh_t) <= 0.08) else None

                    body_center_x = 0.5
                    if face_out.get("detected") and isinstance(face_out.get("head"), dict) and "center_x" in face_out["head"]:
                        body_center_x = float(face_out["head"]["center_x"])
                    elif pose_out.get("detected") and pose_out.get("joints"):
                        body_center_x = float(pose_out["joints"][0][0])

                    hands_out = []
                    all_hands = []
                    extra_hands = []
                    if use_rtmw_gpu and enable_hands:
                        raw_dets = list(rtmw_out.get("hands", [])) if rtmw_out is not None else []
                        hands_out, all_hands, extra_hands = tracker.update(
                            raw_dets,
                            img_w,
                            img_h,
                            pinch_sens,
                            sensor_t,
                            kinematic_lead=kinematic_lead,
                            pose_out=tracker_pose_out,
                            body_center_x=body_center_x,
                            right_is_high_x=(bool(mirror) != bool(invert_sides)),
                            hand_filter_mode=hand_filter_mode,
                            spatial_zone_mode=spatial_zone_mode,
                            manual_swap_seq=manual_swap_seq,
                            wired_hands_mask=wired_hands_mask,
                            proc_rgb=proc_rgb,
                            flow_bridge=flow_bridge,
                            flow_w=flow_w,
                            flow_h=flow_h,
                        )
                    elif fut_h is not None:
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
                                w_lms = None
                                if getattr(h_res, "hand_world_landmarks", None) and len(h_res.hand_world_landmarks) > h_idx:
                                    w_lms = h_res.hand_world_landmarks[h_idx]
                                raw_dets.append({
                                    "raw_lms": raw_lms,
                                    "world_lms": w_lms,
                                    "pos": (cx, cy),
                                    "native_side": native_side,
                                    "score": score,
                                })

                        # ROI Recovery Pass: solo se mancano davvero mani rispetto agli slot attivi (evita ghost duplicati!)
                        active_slots_count = sum(1 for _sl in tracker.slots.values() if _sl.active)
                        if len(raw_dets) < active_slots_count:
                            rec_cd = 0.06 if last_inf_ms > 28.0 else None
                            for sl in tracker.slots.values():
                                if not sl.active:
                                    continue
                                ref_pos = sl.flow_pos if (sl.flow_ok and sl.flow_pos is not None) else sl.predicted_pos(sensor_t)
                                if _is_near_edge(ref_pos, 0.05, 0.05):
                                    continue
                                matched_near = any(
                                    math.hypot(d["pos"][0] - ref_pos[0], d["pos"][1] - ref_pos[1]) < 0.22
                                    for d in raw_dets
                                )
                                if not matched_near:
                                    rec_det = roi_recovery.recover(
                                        proc_rgb, ref_pos, sl.hand_scale, now_s, mirror, invert_sides,
                                        cooldown_override=rec_cd,
                                    )
                                    if rec_det is not None:
                                        raw_dets.append(rec_det)
                                        break

                        hands_out, all_hands, extra_hands = tracker.update(
                            raw_dets,
                            img_w,
                            img_h,
                            pinch_sens,
                            sensor_t,
                            kinematic_lead=kinematic_lead,
                            pose_out=tracker_pose_out,
                            body_center_x=body_center_x,
                            right_is_high_x=(bool(mirror) != bool(invert_sides)),
                            hand_filter_mode=hand_filter_mode,
                            spatial_zone_mode=spatial_zone_mode,
                            manual_swap_seq=manual_swap_seq,
                            wired_hands_mask=wired_hands_mask,
                            proc_rgb=proc_rgb,
                            flow_bridge=flow_bridge,
                            flow_w=flow_w,
                            flow_h=flow_h,
                        )

                    public_pose_out = pose_out if enable_pose else {"detected": False, "extra_poses": []}
                    gest_out = gesture_engine.update(hands_out, all_hands, face_out, public_pose_out, sensor_t)
                    if fut_c is not None:
                        crowd_out = fut_c.result()
                        gest_out["cr_energy"] = crowd_out["cr_energy"]
                        gest_out["cr_density"] = crowd_out["cr_density"]
                        gest_out["cr_flow_x"] = crowd_out["cr_flow_x"]
                        gest_out["cr_flow_y"] = crowd_out["cr_flow_y"]
                        gest_out["cr_sync"] = crowd_out["cr_sync"]
                        gest_out["cr_zones"] = crowd_out["cr_zones"]
                        gest_out["triggers"].update(crowd_out["triggers"])
                    # Rimuovi helper interno pesante prima di serializzare JSON
                    if "all_poses" in public_pose_out:
                        public_pose_out = dict(public_pose_out)
                        public_pose_out.pop("all_poses", None)

                    inf_ms = (time.perf_counter() - t_inf0) * 1000.0
                    last_inf_ms = last_inf_ms * 0.6 + inf_ms * 0.4 if last_inf_ms > 0.0 else inf_ms

                    frame_cnt += 1
                    if (now_s - fps_timer) >= 1.0:
                        current_fps = int(round(frame_cnt / (now_s - fps_timer)))
                        frame_cnt = 0
                        fps_timer = now_s

                    eff_fps = max(1, current_fps) if (hands_out or face_out.get("detected") or pose_out.get("detected") or enable_crowd) else current_fps
                    bin_flags = 0
                    if hand_detector is not None or has_rtmw:
                        bin_flags |= 1
                    if face_detector is not None:
                        bin_flags |= 2
                    if pose_detector is not None or has_maxine or has_rtmw:
                        bin_flags |= 4
                    if use_rtmw_gpu and rtmw_engine.is_gpu:
                        bin_flags |= 8
                    backend_id = 1 if use_rtmw_gpu else (2 if use_maxine_pose else 0)
                    bin_wrote = False
                    if enable_hands:
                        bin_wrote = bin_writer.write_hands(
                            hands_out,
                            tracker.slots["Right"].vel,
                            tracker.slots["Left"].vel,
                            eff_fps,
                            inf_ms,
                            bin_flags,
                            backend_id=backend_id,
                        )
                        # Wakeup immediato (<0.1ms) verso C++ per sparare il trigger pinch senza attesa!
                        if bin_wrote and getattr(res_writer, "_evt", None):
                            try:
                                ctypes.windll.kernel32.SetEvent(res_writer._evt)
                            except Exception:
                                pass

                    any_trig_on = bool(gest_out.get("triggers") and any(gest_out["triggers"].values()))
                    hands_only_fast = bin_wrote and (not enable_face) and (not enable_pose) and (not enable_crowd) and (not extra_hands) and (not any_trig_on)
                    if hands_only_fast and (infer_step % 4 != 0):
                        last_health_post = now_s
                        continue

                    payload = {
                        "type": "vision_data",
                        "source": "pc_mediapipe",
                        "backend": active_backend_label,
                        "shm": (shm_reader._shm is not None),
                        "res_shm": (res_writer._shm is not None),
                        "bin_shm": bin_wrote,
                        "ready": (hand_detector is not None or face_detector is not None or pose_detector is not None or has_maxine or has_rtmw),
                        "hands_ready": (hand_detector is not None or has_rtmw),
                        "face_ready": face_detector is not None,
                        "pose_ready": (pose_detector is not None or has_maxine or has_rtmw),
                        "error": status_err,
                        "fps": eff_fps,
                        "inference_ms": round(inf_ms, 1),
                        "light": last_light_info,
                        "hands": hands_out,
                        "extra_hands": extra_hands,
                        "face": face_out,
                        "pose": public_pose_out,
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
                        "ready": (hand_detector is not None or face_detector is not None or pose_detector is not None or has_maxine),
                        "hands_ready": hand_detector is not None,
                        "face_ready": face_detector is not None,
                        "pose_ready": (pose_detector is not None or has_maxine),
                        "error": status_err,
                        "fps": current_fps,
                        "inference_ms": 0.0,
                    })
                if shm_pkt is None:
                    time.sleep(0.006)

            except Exception as e:
                if _is_request_exception(e):
                    consecutive_conn_errors += 1
                    if consecutive_conn_errors > 120:
                        log_msg("Server HTTP MiMO Hub chiuso: arresto worker.")
                        break
                    time.sleep(0.08)
                else:
                    log_msg(f"Eccezione ciclo worker: {e}")
                    time.sleep(0.08)
    finally:
        if parent_handle and os.name == "nt":
            try:
                ctypes.windll.kernel32.CloseHandle(parent_handle)
            except Exception:
                pass
        pool.shutdown(wait=False)
        bg_loader_pool.shutdown(wait=False)
        shm_reader.close()
        res_writer.close()
        bin_writer.close()
        if rtmw_engine is not None:
            rtmw_engine.close()
        if maxine_pose is not None:
            maxine_pose.close_handle()
        if hand_detector is not None:
            hand_detector.close()
        if face_detector is not None:
            face_detector.close()
        if pose_detector is not None:
            pose_detector.close()
        roi_recovery.close()


if __name__ == "__main__":
    main()
