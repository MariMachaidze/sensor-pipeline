#!/usr/bin/env python3
"""Day 3 step 1: find objects in one picture with the YOLO11n ONNX model and ONNX Runtime.

No PyTorch and no ultralytics here: only numpy, OpenCV and onnxruntime, the small set the robot
will run in step 4. So we write the "before" (preprocess) and the "after" (postprocess) ourselves:

    picture --letterbox--> 640x640 --to_tensor--> 1x3x640x640 --model--> 1x84x8400
            --decode--> confident boxes --nms--> one box per object --to_original--> boxes on the picture

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/detect_onnx.py models/yolo11n.onnx results/step1/frame.jpg --out results/step1/detections.jpg
"""
import argparse
import ast
import dataclasses
import statistics
import time

import cv2
import numpy as np
import onnxruntime as ort

SIZE = 640          # the model's input is 640 x 640 pixels
GREY = 114          # the colour ultralytics fills empty borders with when it trains, so we do the same


def letterbox(img, size=SIZE):
    """Shrink the picture to fit in size x size WITHOUT stretching it, and fill the rest with grey.

    1920x1200 -> scale 1/3 -> 640x400, plus 120 grey rows above and 120 below.
    Returns the square picture, the scale and the (left, top) border, to move boxes back later.
    """
    h, w = img.shape[:2]
    scale = min(size / w, size / h)
    new_w, new_h = round(w * scale), round(h * scale)
    left, top = (size - new_w) // 2, (size - new_h) // 2
    square = np.full((size, size, 3), GREY, dtype=np.uint8)
    square[top:top + new_h, left:left + new_w] = cv2.resize(img, (new_w, new_h),
                                                            interpolation=cv2.INTER_LINEAR)
    return square, scale, (left, top)


def to_tensor(square_bgr):
    """640x640x3 bytes 0-255 in BGR order -> 1x3x640x640 floats 0-1 in RGB order (what the model learned on)."""
    rgb = square_bgr[:, :, ::-1]                  # OpenCV stores Blue-Green-Red, the model expects Red-Green-Blue
    planes = rgb.transpose(2, 0, 1)               # height x width x colour -> colour x height x width
    return np.ascontiguousarray(planes, dtype=np.float32)[np.newaxis] / 255.0   # add the batch of 1


def decode(output, conf=0.25):
    """Raw model output 1x84x8400 -> the candidates confident enough, as corner boxes.

    Each of the 8400 candidates has 84 numbers: 4 for the box (centre x, centre y, width, height,
    in 640x640 pixels) and 80 scores, one per class. Its class = its highest score.
    """
    rows = output[0].T                            # 8400 x 84: one row per candidate
    class_scores = rows[:, 4:]
    class_ids = class_scores.argmax(axis=1)
    scores = class_scores.max(axis=1)
    keep = scores > conf
    cx, cy, w, h = rows[keep, :4].T
    boxes = np.stack([cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2], axis=1)   # x1, y1, x2, y2
    return boxes, scores[keep], class_ids[keep]


def iou(box, boxes):
    """Overlap of one box with many: shared area / area covered by both. 0 = apart, 1 = the same box."""
    x1 = np.maximum(box[0], boxes[:, 0])
    y1 = np.maximum(box[1], boxes[:, 1])
    x2 = np.minimum(box[2], boxes[:, 2])
    y2 = np.minimum(box[3], boxes[:, 3])
    shared = np.clip(x2 - x1, 0, None) * np.clip(y2 - y1, 0, None)
    area_one = (box[2] - box[0]) * (box[3] - box[1])
    area_many = (boxes[:, 2] - boxes[:, 0]) * (boxes[:, 3] - boxes[:, 1])
    return shared / (area_one + area_many - shared + 1e-9)


def nms(boxes, scores, class_ids, iou_limit=0.7):
    """Non-maximum suppression. Many candidates cover the same person: keep the best one, delete the
    ones of the SAME class that overlap it more than iou_limit, then repeat with the best one left."""
    order = np.argsort(-scores, kind='stable')    # best first
    keep = []
    while order.size:
        best, rest = order[0], order[1:]
        keep.append(best)
        duplicate = (class_ids[rest] == class_ids[best]) & (iou(boxes[best], boxes[rest]) > iou_limit)
        order = rest[~duplicate]
    return np.array(keep, dtype=int)


def to_original(boxes, scale, pad, width, height):
    """Undo the letterbox: remove the grey border, scale back up, keep the boxes inside the picture."""
    left, top = pad
    out = boxes.copy()
    out[:, [0, 2]] = ((out[:, [0, 2]] - left) / scale).clip(0, width)
    out[:, [1, 3]] = ((out[:, [1, 3]] - top) / scale).clip(0, height)
    return out


@dataclasses.dataclass(frozen=True)
class Detection:
    name: str
    score: float
    x1: float
    y1: float
    x2: float
    y2: float


class Detector:
    def __init__(self, model_path, conf=0.25, iou_limit=0.7):
        self.session = ort.InferenceSession(str(model_path), providers=['CPUExecutionProvider'])
        self.input_name = self.session.get_inputs()[0].name
        # ultralytics saves the 80 class names inside the .onnx file: "{0: 'person', 1: 'bicycle', ...}"
        self.names = ast.literal_eval(self.session.get_modelmeta().custom_metadata_map['names'])
        self.conf, self.iou_limit = conf, iou_limit

    def __call__(self, img):
        """Returns (detections, info). info has the time of each stage in ms and the candidate counts."""
        t0 = time.perf_counter()
        square, scale, pad = letterbox(img)
        tensor = to_tensor(square)
        t1 = time.perf_counter()
        output = self.session.run(None, {self.input_name: tensor})[0]
        t2 = time.perf_counter()
        boxes, scores, class_ids = decode(output, self.conf)
        keep = nms(boxes, scores, class_ids, self.iou_limit)
        boxes = to_original(boxes[keep], scale, pad, img.shape[1], img.shape[0])
        detections = [Detection(self.names[int(c)], float(s), *map(float, b))
                      for b, s, c in zip(boxes, scores[keep], class_ids[keep])]
        t3 = time.perf_counter()
        info = {'preprocess': (t1 - t0) * 1e3, 'inference': (t2 - t1) * 1e3, 'postprocess': (t3 - t2) * 1e3,
                'output_shape': output.shape, 'confident': len(scores), 'kept': len(keep),
                'scale': scale, 'pad': pad}
        return detections, info


def draw(img, detections):
    out = img.copy()
    for d in detections:
        corner = (int(d.x1), int(d.y1))
        cv2.rectangle(out, corner, (int(d.x2), int(d.y2)), (0, 200, 0), 3)
        cv2.putText(out, f'{d.name} {d.score:.2f}', (corner[0] + 4, max(corner[1] - 10, 30)),
                    cv2.FONT_HERSHEY_SIMPLEX, 1.2, (0, 200, 0), 3)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('model')
    parser.add_argument('image')
    parser.add_argument('--out', help='save the picture with boxes here')
    parser.add_argument('--runs', type=int, default=20, help='timed runs after one warm-up run')
    args = parser.parse_args()

    img = cv2.imread(args.image)
    if img is None:
        raise SystemExit(f'cannot read {args.image}')
    detector = Detector(args.model)
    detector(img)                                 # warm-up: the first run prepares memory and is slower
    timings = [detector(img)[1] for _ in range(args.runs)]
    detections, info = detector(img)

    h, w = img.shape[:2]
    print(f'picture {w}x{h} -> model input 1x3x{SIZE}x{SIZE} '
          f'(scale {info["scale"]:.3f}, grey border left {info["pad"][0]} top {info["pad"][1]})')
    print(f'raw output {"x".join(map(str, info["output_shape"]))}: '
          f'{info["output_shape"][2]} candidates, {info["confident"]} above {detector.conf}, '
          f'{info["kept"]} left after NMS')
    for d in detections:
        print(f'  {d.name:12s} {d.score:.2f}   x {d.x1:6.0f} to {d.x2:6.0f}   y {d.y1:6.0f} to {d.y2:6.0f}'
              f'   ({d.x2 - d.x1:.0f} x {d.y2 - d.y1:.0f} px)')
    stages = ('preprocess', 'inference', 'postprocess')
    print(f'time per stage, median of {args.runs} runs: ' +
          ' | '.join(f'{s} {statistics.median(t[s] for t in timings):.1f} ms' for s in stages))
    if args.out:
        cv2.imwrite(args.out, draw(img, detections), [cv2.IMWRITE_JPEG_QUALITY, 90])
        print(f'saved {args.out}')


if __name__ == '__main__':
    main()
