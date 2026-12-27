"""
OnnxWholeBodyEngine — Motore GPU Universale Windows (DirectML / CPU fallback)
per MiMO Eye V3 (Blocco 4.1 & 4.2).

Licenze 100% Commercial-Safe:
- ONNX Runtime DirectML: MIT
- OpenMMLab YOLOX-tiny / RTMW-WholeBody-133pt (COCO-WholeBody): Apache-2.0

Vantaggio chiave anti-scambio:
Predice in un UNICO passaggio top-down Busto, Spalle, Gomiti, Polsi e tutte le 21+21 falangi
di Mano DX e Mano SX nella stessa mappa SimCC: ogni mano nasce gia' collegata al suo braccio,
eliminando alla radice lo scambio DX <-> SX anche in sovrapposizione mano-sopra-mano.
"""

import os
import math
import time
import numpy as np
import cv2


class _OnnxLM:
    __slots__ = ("x", "y", "z")

    def __init__(self, x, y, z=0.0):
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)


def _clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else (hi if v > hi else v)


def _resolve_onnx_model_dir():
    candidates = []
    local_app = os.environ.get("LOCALAPPDATA", "")
    if local_app:
        candidates.append(os.path.join(local_app, "MiMOHub", "Resources", "onnx_models"))
    here = os.path.dirname(os.path.abspath(__file__))
    candidates.append(os.path.join(here, "..", "onnx_models"))
    candidates.append(os.path.join(here, "onnx_models"))
    for c in candidates:
        if os.path.isdir(c):
            return os.path.normpath(c)
    return candidates[0] if candidates else ""


def _nms_xyxy(boxes, scores, iou_thr=0.45):
    if len(boxes) == 0:
        return []
    x1 = boxes[:, 0]
    y1 = boxes[:, 1]
    x2 = boxes[:, 2]
    y2 = boxes[:, 3]
    areas = np.maximum(0.0, x2 - x1) * np.maximum(0.0, y2 - y1)
    order = scores.argsort()[::-1]
    keep = []
    while order.size > 0:
        i = int(order[0])
        keep.append(i)
        if order.size == 1:
            break
        xx1 = np.maximum(x1[i], x1[order[1:]])
        yy1 = np.maximum(y1[i], y1[order[1:]])
        xx2 = np.minimum(x2[i], x2[order[1:]])
        yy2 = np.minimum(y2[i], y2[order[1:]])
        inter = np.maximum(0.0, xx2 - xx1) * np.maximum(0.0, yy2 - yy1)
        union = areas[i] + areas[order[1:]] - inter + 1e-6
        iou = inter / union
        inds = np.where(iou <= iou_thr)[0]
        order = order[inds + 1]
    return keep


def _get_3rd_point(a, b):
    direction = a - b
    return b + np.array([-direction[1], direction[0]], dtype=np.float32)


def _get_warp_matrix(center, scale, output_size):
    src_w = float(scale[0])
    dst_w = float(output_size[0])
    dst_h = float(output_size[1])
    src_dir = np.array([0.0, src_w * -0.5], dtype=np.float32)
    dst_dir = np.array([0.0, dst_w * -0.5], dtype=np.float32)

    src = np.zeros((3, 2), dtype=np.float32)
    src[0, :] = center
    src[1, :] = center + src_dir
    src[2, :] = _get_3rd_point(src[0, :], src[1, :])

    dst = np.zeros((3, 2), dtype=np.float32)
    dst[0, :] = [dst_w * 0.5, dst_h * 0.5]
    dst[1, :] = [dst_w * 0.5, dst_h * 0.5] + dst_dir
    dst[2, :] = _get_3rd_point(dst[0, :], dst[1, :])
    return cv2.getAffineTransform(src, dst)


def _top_down_affine(input_size, bbox_xyxy, img, padding=1.25):
    w_in, h_in = int(input_size[0]), int(input_size[1])
    x1, y1, x2, y2 = float(bbox_xyxy[0]), float(bbox_xyxy[1]), float(bbox_xyxy[2]), float(bbox_xyxy[3])
    center = np.array([(x1 + x2) * 0.5, (y1 + y2) * 0.5], dtype=np.float32)
    bw = max(24.0, (x2 - x1) * padding)
    bh = max(24.0, (y2 - y1) * padding)
    aspect = float(w_in) / float(h_in)
    if bw > bh * aspect:
        scale = np.array([bw, bw / aspect], dtype=np.float32)
    else:
        scale = np.array([bh * aspect, bh], dtype=np.float32)
    warp_mat = _get_warp_matrix(center, scale, (w_in, h_in))
    warped = cv2.warpAffine(img, warp_mat, (w_in, h_in), flags=cv2.INTER_LINEAR)
    return warped, center, scale


class OnnxWholeBodyEngine:
    """Motore GPU DirectML / ONNX Runtime con YOLOX-tiny + RTMW WholeBody 133 keypoints."""

    MEAN = np.array([123.675, 116.28, 103.53], dtype=np.float32)
    STD = np.array([58.395, 57.12, 57.375], dtype=np.float32)

    def __init__(self, model_dir=None):
        self.model_dir = model_dir or _resolve_onnx_model_dir()
        self.det_path = os.path.join(self.model_dir, "det_person.onnx")
        self.pose_path = os.path.join(self.model_dir, "rtmw_wholebody.onnx")
        self.available = False
        self.provider_name = "Unavailable"
        self.is_gpu = False
        self.err = ""

        self._det_sess = None
        self._pose_sess = None
        self._det_in_name = ""
        self._pose_in_name = ""
        self._det_size = (416, 416)    # (H, W)
        self._pose_size = (192, 256)   # (W, H)
        self._yolox_grids = None
        self._yolox_strides = None

        self._tracked_bbox = None
        self._frame_idx = 0
        self._miss_frames = 0
        self._last_det_ms = 0.0
        self._last_pose_ms = 0.0

        self._init_sessions()

    def _init_sessions(self):
        if not os.path.isfile(self.det_path) or not os.path.isfile(self.pose_path):
            self.err = f"Modelli ONNX mancanti in {self.model_dir}"
            return
        try:
            import onnxruntime as ort
        except Exception as e:
            self.err = f"onnxruntime non installato: {e}"
            return

        avail = ort.get_available_providers()
        providers = []
        if "DmlExecutionProvider" in avail:
            providers.append("DmlExecutionProvider")
        if "CUDAExecutionProvider" in avail:
            providers.append("CUDAExecutionProvider")
        providers.append("CPUExecutionProvider")

        so = ort.SessionOptions()
        so.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_ALL
        so.execution_mode = ort.ExecutionMode.ORT_SEQUENTIAL
        # DirectML richiede enable_mem_pattern=False per evitare errori di allocazione dinamica
        so.enable_mem_pattern = False

        try:
            self._det_sess = ort.InferenceSession(self.det_path, sess_options=so, providers=providers)
            self._pose_sess = ort.InferenceSession(self.pose_path, sess_options=so, providers=providers)
            self._det_in_name = self._det_sess.get_inputs()[0].name
            self._pose_in_name = self._pose_sess.get_inputs()[0].name

            d_shape = self._det_sess.get_inputs()[0].shape
            if len(d_shape) == 4 and isinstance(d_shape[2], int) and isinstance(d_shape[3], int):
                self._det_size = (int(d_shape[2]), int(d_shape[3]))  # (H, W)
            p_shape = self._pose_sess.get_inputs()[0].shape
            if len(p_shape) == 4 and isinstance(p_shape[2], int) and isinstance(p_shape[3], int):
                self._pose_size = (int(p_shape[3]), int(p_shape[2]))  # (W, H)

            active_provs = self._pose_sess.get_providers()
            if "DmlExecutionProvider" in active_provs:
                self.provider_name = "DirectML GPU"
                self.is_gpu = True
            elif "CUDAExecutionProvider" in active_provs:
                self.provider_name = "CUDA GPU"
                self.is_gpu = True
            else:
                self.provider_name = "ONNX CPU"
                self.is_gpu = False

            self._build_yolox_grids()

            # Warm-up singolo per compilare shader DirectML prima del primo frame live
            dummy = np.zeros((360, 640, 3), dtype=np.uint8)
            self._detect_person_bbox(dummy)
            self._run_rtmw_crop(dummy, np.array([120.0, 40.0, 520.0, 340.0], dtype=np.float32))

            self.available = True
            self.err = ""
        except Exception as e:
            self.available = False
            self.err = f"Errore init ONNX WholeBody: {e}"
            self._det_sess = None
            self._pose_sess = None

    def _build_yolox_grids(self):
        dh, dw = self._det_size
        grids = []
        expanded = []
        for stride in (8, 16, 32):
            hs = dh // stride
            ws = dw // stride
            xv, yv = np.meshgrid(np.arange(ws), np.arange(hs))
            g = np.stack((xv, yv), axis=2).reshape(1, -1, 2).astype(np.float32)
            grids.append(g)
            expanded.append(np.full((1, g.shape[1], 1), float(stride), dtype=np.float32))
        self._yolox_grids = np.concatenate(grids, axis=1)
        self._yolox_strides = np.concatenate(expanded, axis=1)

    def _detect_person_bbox(self, bgr, score_thr=0.38):
        if self._det_sess is None:
            return None
        t0 = time.perf_counter()
        dh, dw = self._det_size
        ih, iw = bgr.shape[:2]
        padded = np.full((dh, dw, 3), 114, dtype=np.uint8)
        ratio = min(float(dh) / float(ih), float(dw) / float(iw))
        nw = max(1, int(iw * ratio))
        nh = max(1, int(ih * ratio))
        resized = cv2.resize(bgr, (nw, nh), interpolation=cv2.INTER_LINEAR)
        padded[:nh, :nw] = resized

        inp = padded.transpose(2, 0, 1)[None, ...].astype(np.float32)
        out = self._det_sess.run(None, {self._det_in_name: np.ascontiguousarray(inp)})[0]
        self._last_det_ms = (time.perf_counter() - t0) * 1000.0

        if out.ndim == 3 and out.shape[-1] == 5:
            dets = out[0]
            scores = dets[:, 4]
            mask = scores > score_thr
            if not np.any(mask):
                return None
            boxes = dets[mask, :4] / ratio
            scores = scores[mask]
        else:
            preds = out[0].copy()
            preds[:, :2] = (preds[:, :2] + self._yolox_grids[0]) * self._yolox_strides[0]
            preds[:, 2:4] = np.exp(np.clip(preds[:, 2:4], -8.0, 8.0)) * self._yolox_strides[0]
            obj = preds[:, 4]
            person_cls = preds[:, 5] if preds.shape[1] > 5 else 1.0
            scores = obj * person_cls
            mask = scores > score_thr
            if not np.any(mask):
                return None
            cxcywh = preds[mask, :4]
            scores = scores[mask]
            boxes = np.empty_like(cxcywh)
            boxes[:, 0] = (cxcywh[:, 0] - cxcywh[:, 2] * 0.5) / ratio
            boxes[:, 1] = (cxcywh[:, 1] - cxcywh[:, 3] * 0.5) / ratio
            boxes[:, 2] = (cxcywh[:, 0] + cxcywh[:, 2] * 0.5) / ratio
            boxes[:, 3] = (cxcywh[:, 1] + cxcywh[:, 3] * 0.5) / ratio

        boxes[:, 0] = np.clip(boxes[:, 0], 0.0, float(iw - 1))
        boxes[:, 1] = np.clip(boxes[:, 1], 0.0, float(ih - 1))
        boxes[:, 2] = np.clip(boxes[:, 2], 1.0, float(iw))
        boxes[:, 3] = np.clip(boxes[:, 3], 1.0, float(ih))

        keep = _nms_xyxy(boxes, scores, iou_thr=0.45)
        if not keep:
            return None

        # Scegli la persona principale piu' grande/sicura
        best_i = max(keep, key=lambda i: (boxes[i, 2] - boxes[i, 0]) * (boxes[i, 3] - boxes[i, 1]) * (0.4 + 0.6 * float(scores[i])))
        return boxes[best_i].astype(np.float32)

    def _run_rtmw_crop(self, bgr, bbox_xyxy):
        t0 = time.perf_counter()
        warped, center, scale = _top_down_affine(self._pose_size, bbox_xyxy, bgr, padding=1.25)
        norm = (warped.astype(np.float32) - self.MEAN) / self.STD
        inp = np.ascontiguousarray(norm.transpose(2, 0, 1)[None, ...], dtype=np.float32)
        simcc_x, simcc_y = self._pose_sess.run(None, {self._pose_in_name: inp})
        self._last_pose_ms = (time.perf_counter() - t0) * 1000.0

        sx = simcc_x[0]  # (K, Wx)
        sy = simcc_y[0]  # (K, Wy)
        xi = np.argmax(sx, axis=1)
        yi = np.argmax(sy, axis=1)
        x_locs = xi.astype(np.float32)
        y_locs = yi.astype(np.float32)
        # Raffinamento sub-pixel parabolico a 3 punti sui picchi SimCC
        wx_n = sx.shape[1]
        wy_n = sy.shape[1]
        for k in range(sx.shape[0]):
            bx = int(xi[k])
            if 0 < bx < wx_n - 1:
                l_v, c_v, r_v = float(sx[k, bx - 1]), float(sx[k, bx]), float(sx[k, bx + 1])
                denom = l_v - 2.0 * c_v + r_v
                if abs(denom) > 1e-5:
                    x_locs[k] += _clamp(0.5 * (l_v - r_v) / denom, -0.5, 0.5)
            by = int(yi[k])
            if 0 < by < wy_n - 1:
                l_v, c_v, r_v = float(sy[k, by - 1]), float(sy[k, by]), float(sy[k, by + 1])
                denom = l_v - 2.0 * c_v + r_v
                if abs(denom) > 1e-5:
                    y_locs[k] += _clamp(0.5 * (l_v - r_v) / denom, -0.5, 0.5)

        max_x = np.amax(sx, axis=1)
        max_y = np.amax(sy, axis=1)
        scores = 0.5 * (max_x + max_y)

        # Decode SimCC (split_ratio = 2.0) back to image pixels
        w_in, h_in = float(self._pose_size[0]), float(self._pose_size[1])
        kx = (x_locs * 0.5) / w_in * float(scale[0]) + float(center[0]) - float(scale[0]) * 0.5
        ky = (y_locs * 0.5) / h_in * float(scale[1]) + float(center[1]) - float(scale[1]) * 0.5
        kpts = np.stack((kx, ky), axis=-1)
        return kpts, scores.astype(np.float32)

    def _bbox_from_keypoints(self, kpts, scores, iw, ih):
        # Usa solo corpo + mani per un crop stabile
        body_hand_idx = list(range(17)) + list(range(91, min(133, len(kpts))))
        pts = kpts[body_hand_idx]
        sc = scores[body_hand_idx]
        good = sc >= 0.30
        if int(np.sum(good)) < 4:
            return None
        gx = pts[good, 0]
        gy = pts[good, 1]
        x1, x2 = float(np.min(gx)), float(np.max(gx))
        y1, y2 = float(np.min(gy)), float(np.max(gy))
        bw = max(60.0, x2 - x1)
        bh = max(60.0, y2 - y1)
        cx = 0.5 * (x1 + x2)
        cy = 0.5 * (y1 + y2)
        # Margine 1.32x per includere mani che accelerano fuori dal busto
        hw = bw * 0.66
        hh = bh * 0.66
        nx1 = _clamp(cx - hw, 0.0, float(iw - 1))
        ny1 = _clamp(cy - hh, 0.0, float(ih - 1))
        nx2 = _clamp(cx + hw, 1.0, float(iw))
        ny2 = _clamp(cy + hh, 1.0, float(ih))
        if (nx2 - nx1) < 40.0 or (ny2 - ny1) < 40.0:
            return None
        return np.array([nx1, ny1, nx2, ny2], dtype=np.float32)

    def reset(self):
        self._tracked_bbox = None
        self._miss_frames = 0
        self._frame_idx = 0

    def infer(self, rgb, mirror=True, invert_sides=False):
        if not self.available or rgb is None or rgb.size == 0:
            return None

        ih, iw = rgb.shape[:2]
        if ih < 32 or iw < 32:
            return None

        bgr = cv2.cvtColor(rgb, cv2.COLOR_RGB2BGR)
        self._frame_idx += 1

        # Smart BBox Tracking: esegue YOLOX su frame 0, se persi, o ogni 6 frame
        need_det = (self._tracked_bbox is None) or (self._frame_idx % 6 == 1) or (self._miss_frames >= 2)
        if need_det:
            det_box = self._detect_person_bbox(bgr)
            if det_box is not None:
                self._tracked_bbox = det_box
                self._miss_frames = 0
            elif self._tracked_bbox is None:
                # Fallback full-frame per mani vicine alla webcam
                self._tracked_bbox = np.array([0.0, 0.0, float(iw), float(ih)], dtype=np.float32)

        bbox = self._tracked_bbox
        kpts_px, scores = self._run_rtmw_crop(bgr, bbox)
        if len(kpts_px) < 133:
            return None

        inv_w = 1.0 / float(max(1, iw))
        inv_h = 1.0 / float(max(1, ih))
        kpts_n = np.empty_like(kpts_px)
        kpts_n[:, 0] = np.clip(kpts_px[:, 0] * inv_w, 0.0, 1.0)
        kpts_n[:, 1] = np.clip(kpts_px[:, 1] * inv_h, 0.0, 1.0)

        # Aggiorna bbox dai keypoint per i prossimi 5 frame (salta YOLOX!)
        new_box = self._bbox_from_keypoints(kpts_px, scores, iw, ih)
        if new_box is not None:
            self._tracked_bbox = new_box
            self._miss_frames = 0
        else:
            self._miss_frames += 1

        swap_lr = (bool(mirror) != bool(invert_sides))
        # COCO-WholeBody: 91..111 = Left anatomical, 112..132 = Right anatomical
        if swap_lr:
            hand_map = (("Right", 91), ("Left", 112))
            dx_map = (5, 7, 9, 11, 13, 15, 17, 3)
            sx_map = (6, 8, 10, 12, 14, 16, 20, 4)
        else:
            hand_map = (("Right", 112), ("Left", 91))
            dx_map = (6, 8, 10, 12, 14, 16, 20, 4)
            sx_map = (5, 7, 9, 11, 13, 15, 17, 3)

        hands_out = []
        for side, start_i in hand_map:
            h_kps = kpts_n[start_i:start_i + 21]
            h_sc = scores[start_i:start_i + 21]
            mean_sc = float(np.mean(h_sc))
            good_cnt = int(np.sum(h_sc >= 0.28))
            if mean_sc < 0.32 or good_cnt < 9:
                continue
            cx = float((h_kps[0, 0] + h_kps[5, 0] + h_kps[9, 0] + h_kps[17, 0]) * 0.25)
            cy = float((h_kps[0, 1] + h_kps[5, 1] + h_kps[9, 1] + h_kps[17, 1]) * 0.25)
            if cx < 0.01 or cx > 0.99 or cy < 0.01 or cy > 0.99:
                continue
            hs = max(
                math.hypot(float(h_kps[9, 0] - h_kps[0, 0]), float(h_kps[9, 1] - h_kps[0, 1])),
                math.hypot(float(h_kps[5, 0] - h_kps[17, 0]), float(h_kps[5, 1] - h_kps[17, 1])) * 1.2,
            )
            if hs < 0.032:
                continue
            raw_lms = [_OnnxLM(h_kps[i, 0], h_kps[i, 1], 0.0) for i in range(21)]
            hands_out.append({
                "raw_lms": raw_lms,
                "world_lms": None,
                "pos": (cx, cy),
                "native_side": side,
                "side": side,
                "score": _clamp(mean_sc, 0.0, 1.0),
                "hand_scale": hs,
                "arm_anchored": True,
            })

        # Soppressione sovrapposizione dual-head (DX e SX duplicate sulla stessa mano fisica)
        if len(hands_out) == 2:
            hr, hl = hands_out[0], hands_out[1]
            palm_d = math.hypot(hr["pos"][0] - hl["pos"][0], hr["pos"][1] - hl["pos"][1])
            wri_d = math.hypot(hr["raw_lms"][0].x - hl["raw_lms"][0].x, hr["raw_lms"][0].y - hl["raw_lms"][0].y)
            min_sc = max(0.036, min(hr["hand_scale"], hl["hand_scale"]))
            if palm_d < 0.62 * min_sc and wri_d < 0.65 * min_sc:
                winner = hr if hr["score"] >= hl["score"] else hl
                hands_out = [winner]

        # Estrai 17 giunti canonici Pose nel formato MiMO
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
        pose_joints = [
            (float(kpts_n[idx, 0]), float(kpts_n[idx, 1]), _clamp(float(scores[idx]), 0.0, 1.0))
            for idx in idx_order
        ]
        sh_vis = min(pose_joints[1][2], pose_joints[2][2])
        pose_detected = bool(sh_vis > 0.28 or pose_joints[0][2] > 0.35)

        return {
            "hands": hands_out,
            "pose_joints": pose_joints,
            "pose_detected": pose_detected,
            "provider": self.provider_name,
            "det_ms": round(self._last_det_ms, 1),
            "pose_ms": round(self._last_pose_ms, 1),
        }

    def close(self):
        self._det_sess = None
        self._pose_sess = None
        self.available = False
