#!/usr/bin/env python3
"""Day 3 step 1: download the small YOLO11n model (PyTorch) and save it as an ONNX file.

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/export_onnx.py models
"""
import argparse
import os
import pathlib

import onnx
from ultralytics import YOLO


def shape(value):
    """The size of an input or output, e.g. [1, 3, 640, 640]."""
    return [d.dim_value or d.dim_param for d in value.type.tensor_type.shape.dim]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('out_dir')
    parser.add_argument('--model', default='yolo11n.pt')
    parser.add_argument('--imgsz', type=int, default=640)
    args = parser.parse_args()

    out_dir = pathlib.Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    os.chdir(out_dir)                           # ultralytics downloads the .pt into the current folder

    model = YOLO(args.model)                    # first time: downloads yolo11n.pt (~5 MB)
    weights = sum(p.numel() for p in model.model.parameters())

    # dynamic=False: the input size is fixed at 1 x 3 x 640 x 640. Fixed sizes let the runtime
    # plan memory once, and edge runtimes (TensorRT, CoreML) like them best.
    # simplify=True: remove steps that always give the same answer (e.g. "shape of a fixed-size tensor").
    path = model.export(format='onnx', imgsz=args.imgsz, dynamic=False, simplify=True)

    graph = onnx.load(path)
    onnx.checker.check_model(graph)             # is the file well-formed? raises if not
    print()
    print(f'ONNX file   {path}')
    for value in graph.graph.input:
        print(f'  input     {value.name} {shape(value)}')
    for value in graph.graph.output:
        print(f'  output    {value.name} {shape(value)}')
    print(f'  opset     {graph.opset_import[0].version}  (version of the ONNX list of math operations)')
    print(f'  steps     {len(graph.graph.node)} math operations')
    size = pathlib.Path(path).stat().st_size
    print(f'  size      {weights / 1e6:.2f} M weights x 4 bytes = {weights * 4 / 1e6:.1f} MB expected, '
          f'file is {size / 1e6:.1f} MB')


if __name__ == '__main__':
    main()
