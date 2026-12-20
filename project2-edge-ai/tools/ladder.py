#!/usr/bin/env python3
"""Day 3 step 6: the optimization ladder. Every rung runs the same 100 robot pictures with 4 threads
(the detector node's setting, step 4) and is compared with FP32 + graph optimizations (what step 5 ran):

  speed     inference time per picture (median and p95)
  memory    model file size, and the peak memory of a fresh process that loads the model and runs it
  accuracy  the robot pictures have no labels, so: how many of FP32's boxes this rung finds again
            (same class, overlap >= 0.5), how many extra boxes it adds, how well the boxes overlap

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/ladder.py data/step6/test results/step6/ladder.csv
"""
import argparse
import csv
import glob
import os
import statistics
import subprocess
import sys
import time

import cv2
import numpy as np
import onnxruntime as ort

from detect_onnx import decode, iou, letterbox, nms, to_tensor

THREADS = 4
RUNGS = [   # (name, model file, graph optimizations on?)
    ('FP32, graph optimizations off', 'models/yolo11n.onnx', False),
    ('FP32 + graph optimizations', 'models/yolo11n.onnx', True),          # what steps 4-5 ran
    ('INT8 dynamic', 'models/yolo11n_int8_dynamic.onnx', True),
    ('INT8 static, every step', 'models/yolo11n_int8_all.onnx', True),
    ('INT8 static, decode in FP32', 'models/yolo11n_int8.onnx', True),
]
REFERENCE = 1


def session(model, graph_opt):
    options = ort.SessionOptions()
    options.intra_op_num_threads = THREADS
    # Graph optimizations = ONNX Runtime rewrites the model before running it: works out constant
    # parts once, joins small steps into one (x * sigmoid(x) -> QuickGelu, Conv + Add -> one Conv).
    options.graph_optimization_level = (ort.GraphOptimizationLevel.ORT_ENABLE_ALL if graph_opt
                                        else ort.GraphOptimizationLevel.ORT_DISABLE_ALL)
    return ort.InferenceSession(model, options, providers=['CPUExecutionProvider'])


def memory_of(model, graph_opt, picture):
    """Runs in a FRESH process (see peak_memory), so one rung's memory is not counted for the next."""
    s = session(model, graph_opt)
    x = to_tensor(letterbox(cv2.imread(picture))[0])
    for _ in range(5):
        s.run(None, {s.get_inputs()[0].name: x})
    # VmHWM = this process's peak memory ("high water mark"). Not ru_maxrss: on Linux that one keeps
    # the parent's peak (100 pictures in memory) across the start of a new program.
    with open('/proc/self/status') as status:
        kib = next(int(line.split()[1]) for line in status if line.startswith('VmHWM:'))
    print(kib * 1024 / 1e6)


def peak_memory(model, graph_opt, picture):
    out = subprocess.run([sys.executable, __file__, '--memory-of', model, str(int(graph_opt)), picture],
                         capture_output=True, text=True, check=True)
    return float(out.stdout.split()[-1])


def run(model, graph_opt, squares):
    s = session(model, graph_opt)
    name = s.get_inputs()[0].name
    for square in squares[:3]:                            # warm-up
        s.run(None, {name: to_tensor(square)})
    times, found = [], []
    for square in squares:
        x = to_tensor(square)                             # not timed: the same for every rung
        start = time.perf_counter()
        output = s.run(None, {name: x})[0]
        times.append((time.perf_counter() - start) * 1e3)
        boxes, scores, class_ids = decode(output)
        keep = nms(boxes, scores, class_ids)
        found.append((boxes[keep], scores[keep], class_ids[keep]))
    return times, found


def compare(reference, other):
    """For every reference box, best first: does `other` have a box of the same class overlapping it
    by at least 0.5? Each box of `other` can be used once. The ones never used are extra boxes."""
    total = matched = extra = 0
    overlaps = []
    for (ref_boxes, ref_scores, ref_ids), (boxes, _, ids) in zip(reference, other):
        total += len(ref_boxes)
        used = set()
        for i in np.argsort(-ref_scores):
            free = [j for j in range(len(boxes)) if j not in used and ids[j] == ref_ids[i]]
            if not free:
                continue
            overlap = iou(ref_boxes[i], boxes[free])
            best = int(np.argmax(overlap))
            if overlap[best] >= 0.5:
                used.add(free[best])
                matched += 1
                overlaps.append(float(overlap[best]))
        extra += len(boxes) - len(used)
    return total, matched, extra, (statistics.mean(overlaps) if overlaps else 0.0)


def main():
    if len(sys.argv) == 5 and sys.argv[1] == '--memory-of':
        return memory_of(sys.argv[2], sys.argv[3] == '1', sys.argv[4])
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('test_dir')
    parser.add_argument('out_csv')
    args = parser.parse_args()

    files = sorted(glob.glob(f'{args.test_dir}/*.jpg'))
    squares = [letterbox(cv2.imread(f))[0] for f in files]   # 640x640 bytes, 1.2 MB each
    print(f'{len(files)} robot pictures, {THREADS} threads, compared with "{RUNGS[REFERENCE][0]}"\n')

    results = [run(model, graph_opt, squares) for _, model, graph_opt in RUNGS]
    reference = results[REFERENCE][1]
    rows = []
    for (name, model, graph_opt), (times, found) in zip(RUNGS, results):
        total, matched, extra, overlap = compare(reference, found)
        rows.append({'rung': name, 'model': model,
                     'file_mb': round(os.path.getsize(model) / 1e6, 1),
                     'peak_mb': round(peak_memory(model, graph_opt, files[0])),
                     'inference_ms': round(statistics.median(times), 1),
                     'p95_ms': round(float(np.percentile(times, 95)), 1),
                     'fp32_boxes': total, 'found_again': matched, 'extra': extra,
                     'overlap': round(overlap, 3)})

    print(f'{"rung":31s} {"file":>7s} {"memory":>8s} {"inference":>10s} {"p95":>6s}   {"FP32 boxes found again":>22s} '
          f'{"extra":>6s} {"overlap":>8s}')
    for r in rows:
        print(f'{r["rung"]:31s} {r["file_mb"]:5.1f} MB {r["peak_mb"]:5d} MB {r["inference_ms"]:7.1f} ms {r["p95_ms"]:6.1f}   '
              f'{r["found_again"]:9d} of {r["fp32_boxes"]:3d} ({r["found_again"] / r["fp32_boxes"]:4.0%}) '
              f'{r["extra"]:6d} {r["overlap"]:8.3f}')
    with open(args.out_csv, 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f'\nsaved {args.out_csv}')


if __name__ == '__main__':
    main()
