"""Day 3 step 1: tests for detect_onnx.py. Run: python3 -m pytest tools -v

The first tests use made-up numbers, so we know the right answer. The last two compare our
pipeline with two answer keys: the original PyTorch model, and ultralytics' own pipeline.
"""
import pathlib

import numpy as np
import pytest

import detect_onnx as d

HERE = pathlib.Path(__file__).resolve().parent.parent       # the project2-edge-ai folder
MODEL_ONNX = HERE / 'models' / 'yolo11n.onnx'
MODEL_PT = HERE / 'models' / 'yolo11n.pt'
FRAME = HERE / 'results' / 'step1' / 'frame.jpg'
needs_model = pytest.mark.skipif(not (MODEL_ONNX.exists() and FRAME.exists()),
                                 reason='run export_onnx.py and extract_frame.py first')


def test_letterbox_fits_a_wide_picture_without_stretching():
    white = np.full((1200, 1920, 3), 255, dtype=np.uint8)     # height x width, like the r2b HAWK camera
    square, scale, pad = d.letterbox(white)
    assert square.shape == (640, 640, 3)
    assert scale == pytest.approx(1 / 3)
    assert pad == (0, 120)                                   # (640 - 400) / 2 = 120 rows above
    assert (square[:120] == d.GREY).all() and (square[520:] == d.GREY).all()   # grey above and below
    assert (square[120:520] == 255).all()                    # the picture in the middle


def test_a_box_goes_back_to_where_it_was():
    picture_box = np.array([[300.0, 600.0, 900.0, 1100.0]])  # x1, y1, x2, y2 on the 1920x1200 picture
    scale, pad = 1 / 3, (0, 120)
    model_box = picture_box * scale + np.array([pad[0], pad[1], pad[0], pad[1]])   # what the model sees
    assert d.to_original(model_box, scale, pad, 1920, 1200) == pytest.approx(picture_box)


def test_to_tensor_makes_rgb_planes_from_0_to_1():
    bgr = np.zeros((640, 640, 3), dtype=np.uint8)
    bgr[:, :, 2] = 255                                       # pure red, in OpenCV's B-G-R order
    tensor = d.to_tensor(bgr)
    assert tensor.shape == (1, 3, 640, 640) and tensor.dtype == np.float32
    assert (tensor[0, 0] == 1.0).all() and (tensor[0, 1:] == 0.0).all()   # red is plane 0, the others empty


def test_decode_keeps_confident_candidates_and_converts_centres_to_corners():
    output = np.zeros((1, 84, 3), dtype=np.float32)          # 3 candidates instead of 8400
    output[0, :4, 0] = [100, 50, 20, 10]                     # centre (100, 50), 20 wide, 10 high
    output[0, 4 + 0, 0] = 0.9                                # class 0 (person) 0.9
    output[0, 4 + 0, 1] = 0.1                                # too unsure: dropped
    output[0, :4, 2] = [300, 300, 40, 40]
    output[0, 4 + 5, 2] = 0.6                                # class 5 (bus) 0.6 is its best score
    output[0, 4 + 0, 2] = 0.3
    boxes, scores, class_ids = d.decode(output, conf=0.25)
    assert boxes == pytest.approx(np.array([[90, 45, 110, 55], [280, 280, 320, 320]]))
    assert scores == pytest.approx([0.9, 0.6])
    assert list(class_ids) == [0, 5]


def test_iou_known_values():
    box = np.array([0, 0, 10, 10.0])
    others = np.array([[0, 0, 10, 10], [5, 0, 15, 10], [20, 20, 30, 30.0]])
    # same box = 1; half to the right: shared 50, together 150 = 1/3; far away = 0
    assert d.iou(box, others) == pytest.approx([1, 1 / 3, 0], abs=1e-6)


def test_nms_keeps_one_box_per_person():
    boxes = np.array([[0, 0, 100, 200], [2, 3, 101, 204],    # the same person, found twice
                      [300, 0, 400, 200.0]])                 # a second person
    scores = np.array([0.8, 0.9, 0.7])
    class_ids = np.array([0, 0, 0])
    assert list(d.nms(boxes, scores, class_ids)) == [1, 2]   # the better duplicate wins


def test_nms_keeps_overlapping_boxes_of_different_classes():
    boxes = np.array([[0, 0, 100, 200], [0, 0, 100, 200.0]]) # a person and their backpack, same place
    assert list(d.nms(boxes, np.array([0.9, 0.5]), np.array([0, 24]))) == [0, 1]


def test_nothing_confident_means_no_detections():
    boxes, scores, class_ids = d.decode(np.zeros((1, 84, 8400), dtype=np.float32))
    assert len(d.nms(boxes, scores, class_ids)) == 0


@needs_model
def test_onnx_gives_the_same_numbers_as_pytorch():
    """Answer key 1: the export. The same input into both models must give the same 1x84x8400 output."""
    torch = pytest.importorskip('torch')
    ultralytics = pytest.importorskip('ultralytics')
    import cv2
    square, _, _ = d.letterbox(cv2.imread(str(FRAME)))
    tensor = d.to_tensor(square)
    net = ultralytics.YOLO(str(MODEL_PT)).model.float().eval()
    with torch.no_grad():
        pt_out = net(torch.from_numpy(tensor))
    pt_out = (pt_out[0] if isinstance(pt_out, (list, tuple)) else pt_out).numpy()
    onnx_out = d.Detector(MODEL_ONNX).session.run(None, {'images': tensor})[0]
    box_diff = np.abs(pt_out[0, :4] - onnx_out[0, :4]).max()    # in pixels of the 640x640 input
    score_diff = np.abs(pt_out[0, 4:] - onnx_out[0, 4:]).max()
    print(f'\nlargest difference: box {box_diff:.6f} px, score {score_diff:.8f}')
    assert pt_out.shape == onnx_out.shape == (1, 84, 8400)
    assert box_diff < 0.05 and score_diff < 1e-4


@needs_model
def test_we_find_the_same_objects_as_ultralytics():
    """Answer key 2: our pre/postprocess. ultralytics' own pipeline on the same ONNX file must agree."""
    ultralytics = pytest.importorskip('ultralytics')
    import cv2
    img = cv2.imread(str(FRAME))
    ours, _ = d.Detector(MODEL_ONNX)(img)
    result = ultralytics.YOLO(str(MODEL_ONNX), task='detect').predict(img, imgsz=640, conf=0.25, iou=0.7,
                                                                       verbose=False)[0]
    theirs = [(result.names[int(c)], float(s), np.array(b))
              for b, s, c in zip(result.boxes.xyxy.numpy(), result.boxes.conf.numpy(), result.boxes.cls.numpy())]
    print(f'\nours {len(ours)}, ultralytics {len(theirs)}')
    assert len(ours) == len(theirs) > 0
    for det in ours:
        box = np.array([det.x1, det.y1, det.x2, det.y2])
        overlap, name, score = max((d.iou(box, b[None])[0], n, s) for n, s, b in theirs)
        assert overlap > 0.99 and name == det.name and score == pytest.approx(det.score, abs=1e-3)
