"""
export_onnx.py - 模型量化与导出（PT → ONNX → TensorRT / OpenVINO）

用法：
  # 导出 ONNX
  python export_onnx.py --model best.pt --format onnx [--imgsz 640] [--half]
  # 导出 TensorRT engine（需要 TensorRT 环境）
  python export_onnx.py --model best.pt --format engine [--half]
  # 导出 OpenVINO
  python export_onnx.py --model best.pt --format openvino
"""
import argparse
import json
import sys


def run(args):
    try:
        from ultralytics import YOLO
    except ImportError:
        print(json.dumps({"type": "error", "msg": "请安装 ultralytics: pip install ultralytics"}))
        sys.exit(1)

    model = YOLO(args.model)
    kwargs = dict(
        format=args.format,
        imgsz=args.imgsz,
        half=args.half,
        dynamic=args.dynamic,
        simplify=True,
    )
    # TensorRT 额外参数
    if args.format == "engine":
        kwargs["workspace"] = 4  # GB

    print(json.dumps({"type": "export_start", "format": args.format}), flush=True)
    exported = model.export(**kwargs)
    print(json.dumps({"type": "export_done", "output": str(exported)}), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--model",   required=True)
    parser.add_argument("--format",  default="onnx",
                        choices=["onnx", "engine", "openvino", "coreml", "tflite"])
    parser.add_argument("--imgsz",   type=int, default=640)
    parser.add_argument("--half",    action="store_true")
    parser.add_argument("--dynamic", action="store_true")
    run(parser.parse_args())
