#!/usr/bin/env python3
"""Day 3 step 1, learning aid: show what happens inside detect_onnx.py, with pictures.

Saves:
    results/step1/a_model_input.jpg   what the model sees: 640x640, grey bars, the squares that spoke up
    results/step1/b_before_nms.jpg    every guess above 0.25 on the real picture: kept (green) and deleted (orange)
Prints one pixel's journey, one raw guess (a row of 84 numbers), and what NMS did to each guess.

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/show_steps.py models/yolo11n.onnx results/step1/frame.jpg results/step1
"""
import pathlib
import sys

import cv2
import numpy as np

import detect_onnx as d

NETS = [(80, 8), (40, 16), (20, 32)]          # (squares per side, square size in pixels), in output order
NET_COLOURS = {8: (0, 165, 255), 16: (255, 0, 255), 32: (255, 255, 0)}   # BGR: orange, pink, light blue


def which_square(index):
    """Guess number 0-8399 -> (square size, column, row). Guesses 0-6399 come from the 80x80 net, and so on."""
    start = 0
    for n, size in NETS:
        if index < start + n * n:
            k = index - start
            return size, k % n, k // n
        start += n * n
    raise IndexError(index)


def main(model, image, out_dir):
    out_dir = pathlib.Path(out_dir)
    img = cv2.imread(image)
    detector = d.Detector(model)
    square, scale, (left, top) = d.letterbox(img)
    tensor = d.to_tensor(square)

    print('=== 1. One pixel of the red sweater, before and after preprocessing')
    x, y = 1040, 300
    b, g, r = img[y, x]
    mx, my = round(x * scale) + left, round(y * scale) + top
    print(f'camera picture, pixel ({x}, {y}):  OpenCV stores it as  B={b}  G={g}  R={r}')
    print(f'after letterbox it is pixel ({mx}, {my}) of 640x640 (x/3, then y/3 + {top} grey rows)')
    print(f'in the tensor: R={tensor[0, 0, my, mx]:.2f}  G={tensor[0, 1, my, mx]:.2f}  '
          f'B={tensor[0, 2, my, mx]:.2f}   (= {r}/255, {g}/255, {b}/255, red first)')

    output = detector.session.run(None, {detector.input_name: tensor})[0]
    rows = output[0].T                                         # 8400 x 84
    best_score = rows[:, 4:].max(axis=1)
    best_class = rows[:, 4:].argmax(axis=1)
    sure = np.where(best_score > detector.conf)[0]
    sure = sure[np.argsort(-best_score[sure], kind='stable')]  # best first, like NMS

    print(f'\n=== 2. The model answers with {rows.shape[0]} guesses of {rows.shape[1]} numbers each')
    top_guess = rows[sure[0]]
    size, col, row = which_square(sure[0])
    top3 = np.argsort(-top_guess[4:])[:3]
    print(f'the best guess is #{sure[0]}, from the {640 // size}x{640 // size} net, square column {col} row {row}:')
    print(f'  box: centre ({top_guess[0]:.0f}, {top_guess[1]:.0f}), {top_guess[2]:.0f} wide, {top_guess[3]:.0f} high'
          f'  (in 640x640 pixels)')
    print('  scores: ' + ', '.join(f'{detector.names[int(c)]} {top_guess[4 + c]:.2f}' for c in top3)
          + ', ... (80 scores in all)')
    print(f'{len(sure)} of the 8400 guesses have a best score above {detector.conf}. The rest say "nothing here".')

    boxes, scores, class_ids = d.decode(output, detector.conf)  # same guesses, same order as `sure` once sorted
    order = np.argsort(-scores, kind='stable')
    boxes, scores, class_ids = boxes[order], scores[order], class_ids[order]
    keep = set(d.nms(boxes, scores, class_ids).tolist())

    print(f'\n=== 3. NMS: {len(sure)} guesses -> {len(keep)}')
    print('  guess   net     score  box centre    result')
    for i, index in enumerate(sure):
        size, col, row = which_square(index)
        cx, cy = (boxes[i, 0] + boxes[i, 2]) / 2, (boxes[i, 1] + boxes[i, 3]) / 2
        if i in keep:
            result = 'KEPT'
        else:
            kept = [k for k in keep if k < i and class_ids[k] == class_ids[i]]
            overlaps = d.iou(boxes[i], boxes[kept])
            result = f'deleted: overlaps kept guess #{sure[kept[overlaps.argmax()]]} by IoU {overlaps.max():.2f}'
        print(f'  #{index:<5d} {640 // size:2d}x{640 // size:<2d}  {scores[i]:.2f}   ({cx:3.0f}, {cy:3.0f})    {result}')

    # Picture a: the model's 640x640 view, the 32-pixel squares, and every square that made a confident guess.
    view = square.copy()
    for k in range(0, 641, 32):
        cv2.line(view, (k, 0), (k, 640), (190, 190, 190), 1)
        cv2.line(view, (0, k), (640, k), (190, 190, 190), 1)
    for index in sure:
        size, col, row = which_square(index)
        cv2.rectangle(view, (col * size, row * size), (col * size + size - 1, row * size + size - 1),
                      NET_COLOURS[size], 2)
    cv2.putText(view, 'squares that found something:', (8, 22), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (255, 255, 255), 1)
    for i, (n, size) in enumerate(NETS):
        cv2.putText(view, f'{n}x{n} net ({size} px)', (8, 46 + 22 * i), cv2.FONT_HERSHEY_SIMPLEX, 0.55,
                    NET_COLOURS[size], 2)
    cv2.imwrite(str(out_dir / 'a_model_input.jpg'), view, [cv2.IMWRITE_JPEG_QUALITY, 92])

    # Picture b: all confident guesses on the real picture. Deleted ones thin orange, kept ones thick green.
    real = d.to_original(boxes, scale, (left, top), img.shape[1], img.shape[0])
    picture = img.copy()
    for i in sorted(range(len(real)), key=lambda i: i in keep):       # draw kept ones last, on top
        x1, y1, x2, y2 = map(int, real[i])
        colour, width = ((0, 200, 0), 5) if i in keep else ((0, 140, 255), 2)
        cv2.rectangle(picture, (x1, y1), (x2, y2), colour, width)
    cv2.rectangle(picture, (0, 0), (picture.shape[1], 75), (40, 40, 40), -1)      # dark band behind the title
    cv2.putText(picture, f'{len(sure)} guesses above 0.25: orange = deleted by NMS, green = kept',
                (20, 50), cv2.FONT_HERSHEY_SIMPLEX, 1.3, (255, 255, 255), 3)
    cv2.imwrite(str(out_dir / 'b_before_nms.jpg'), picture, [cv2.IMWRITE_JPEG_QUALITY, 90])
    print(f'\nsaved {out_dir / "a_model_input.jpg"} and {out_dir / "b_before_nms.jpg"}')


if __name__ == '__main__':
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
