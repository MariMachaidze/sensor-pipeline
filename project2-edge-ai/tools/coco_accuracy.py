#!/usr/bin/env python3
"""Day 3 step 6: accuracy on pictures where people drew the right boxes (labels).

The robot pictures have no labels, so ladder.py can only compare each rung with FP32. Here ultralytics
checks each model against COCO128: 128 labelled COCO pictures (downloaded once, 7 MB, to data/datasets).
mAP50-95 goes from 0 to 1: how well the boxes match the labels, averaged over the classes and over
overlap levels from 0.5 to 0.95.
Careful: these 128 pictures were in YOLO's TRAINING set, so every number is higher than it would be
on new pictures. Use them only to compare the models with each other.

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/coco_accuracy.py results/step6/coco.csv models/yolo11n.onnx models/yolo11n_int8.onnx
"""
import csv
import sys

from ultralytics import YOLO, settings


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    out, models = sys.argv[1], sys.argv[2:]
    settings.update({'datasets_dir': '/work/data/datasets'})   # data/ is not in git
    rows = []
    for model in models:
        result = YOLO(model, task='detect').val(data='coco128.yaml', imgsz=640, batch=1, device='cpu',
                                                plots=False, verbose=False)
        rows.append({'model': model, 'map50_95': round(result.box.map, 3), 'map50': round(result.box.map50, 3)})
        print(f'RESULT {model:34s} mAP50-95 {result.box.map:.3f}   mAP50 {result.box.map50:.3f}')
    with open(out, 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


if __name__ == '__main__':
    main()
