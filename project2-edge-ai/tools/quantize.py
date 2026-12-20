#!/usr/bin/env python3
"""Day 3 step 6: make the INT8 versions of the model (the FP32 file stays as it is).

INT8 stores each number in 1 byte (256 possible values) instead of 4. A layer's real numbers are
mapped onto those 256 steps:   real value ~ scale x (int8 value - zero_point)
e.g. a layer whose numbers go from 0 to 6:  scale = 6 / 255 = 0.0235,  so 3.14 -> 134 -> 3.15.

  yolo11n_int8_dynamic.onnx  "dynamic": only the weights are stored as INT8. While running, each layer
                             measures its input's range and converts it, on every picture.
  yolo11n_int8_all.onnx      "static": weights AND the numbers flowing between layers are INT8. Each
                             layer's range is learned beforehand by running calibration pictures.
                             Every step is quantized, the very last one too.
  yolo11n_int8.onnx          the same, but the last 24 steps (raw numbers -> box corners + scores)
                             stay FP32: they are cheap, and the last one mixes pixels (0-640) with
                             scores (0-1) in one tensor, which one INT8 range can't hold.

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/quantize.py models/yolo11n.onnx data/step6/calibration models
"""
import argparse
import glob
import pathlib
import tempfile

import cv2
import onnx
from onnxruntime.quantization import (CalibrationDataReader, QuantFormat, QuantType, quantize_dynamic,
                                      quantize_static)
from onnxruntime.quantization.shape_inference import quant_pre_process

from detect_onnx import letterbox, to_tensor   # EXACTLY the robot's preprocessing (step 1)


class Pictures(CalibrationDataReader):
    """Hands the calibration pictures to the quantizer one by one, as model inputs."""

    def __init__(self, folder):
        self.files = iter(sorted(glob.glob(f'{folder}/*.jpg')))

    def get_next(self):
        path = next(self.files, None)
        return None if path is None else {'images': to_tensor(letterbox(cv2.imread(path))[0])}


def decode_steps(model_path):
    """The last steps of YOLO's head that turn raw numbers into boxes and scores (no learned weights).
    In the ultralytics export they are the '/model.23/...' steps outside the cv2/cv3 conv branches."""
    names = [n.name for n in onnx.load(model_path).graph.node
             if n.name.startswith('/model.23/') and '/cv2.' not in n.name and '/cv3.' not in n.name]
    if not names:
        raise SystemExit('found no decode steps: was the model exported by ultralytics (step 1)?')
    return names


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('fp32_model')
    parser.add_argument('calibration_dir')
    parser.add_argument('out_dir')
    args = parser.parse_args()
    out = pathlib.Path(args.out_dir)
    count = len(glob.glob(f'{args.calibration_dir}/*.jpg'))

    with tempfile.TemporaryDirectory() as tmp:
        # ONNX Runtime's advice before quantizing: work out every tensor's shape, tidy the graph.
        prepared = f'{tmp}/prepared.onnx'
        quant_pre_process(args.fp32_model, prepared)

        quantize_dynamic(prepared, out / 'yolo11n_int8_dynamic.onnx', weight_type=QuantType.QInt8)
        print('INT8 dynamic: weights only, ranges measured on every picture -> yolo11n_int8_dynamic.onnx')

        # QDQ = put "quantize, dequantize" pairs around each step; ONNX Runtime then swaps
        # dequantize -> Conv -> quantize for one INT8 Conv. Per channel: every filter gets its own range.
        # Activations unsigned (U8), weights signed (S8): what ONNX Runtime's CPU kernels expect.
        static = dict(quant_format=QuantFormat.QDQ, per_channel=True,
                      activation_type=QuantType.QUInt8, weight_type=QuantType.QInt8)
        quantize_static(prepared, out / 'yolo11n_int8_all.onnx', Pictures(args.calibration_dir), **static)
        print(f'INT8 static, every step: ranges learned from {count} calibration pictures -> yolo11n_int8_all.onnx')

        keep_fp32 = decode_steps(prepared)
        quantize_static(prepared, out / 'yolo11n_int8.onnx', Pictures(args.calibration_dir),
                        nodes_to_exclude=keep_fp32, **static)
        print(f'INT8 static, last {len(keep_fp32)} steps kept FP32 -> yolo11n_int8.onnx')

    for f in ('yolo11n.onnx', 'yolo11n_int8_dynamic.onnx', 'yolo11n_int8_all.onnx', 'yolo11n_int8.onnx'):
        path = out / f if f != 'yolo11n.onnx' else pathlib.Path(args.fp32_model)
        print(f'  {path.name:28s} {path.stat().st_size / 1e6:5.1f} MB')


if __name__ == '__main__':
    main()
