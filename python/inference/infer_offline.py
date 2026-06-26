"""
infer_offline.py - 离线推理脚本（被 Qt QProcess 调用）

支持单张图片或文件夹批量推理。
输出约定（每行一个 JSON）：
  {"type":"infer_progress","progress":0.1-0.9,"step":"...","msg":"..."}
  {"type":"infer_result","image_path":"...","infer_time_ms":T,"model_path":"...","boxes":[...]}
  {"type":"batch_summary","total":N,"total_time_ms":T,"avg_time_ms":A}

用法：
  python infer_offline.py --image <path_or_dir> --model <path> [--image_id N] [--conf 0.25] [--iou 0.45]
"""
import argparse
import json
import sys
import time
from pathlib import Path


SUFFIXES = {".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".webp"}


def emit(obj):
    print(json.dumps(obj, ensure_ascii=False), flush=True)


def emit_progress(progress, step, msg):
    emit({"type": "infer_progress", "progress": progress, "step": step, "msg": msg})


def parse_single_image(r, model):
    """从单个 Results 对象解析检测框"""
    img_h, img_w = r.orig_shape
    path = Path(r.path).as_posix()
    boxes = []
    for box in r.boxes:
        x1, y1, x2, y2 = box.xyxy[0].tolist()
        cls_id = int(box.cls[0])
        label = model.names.get(cls_id, str(cls_id))
        conf = float(box.conf[0])
        boxes.append({
            "label": label,
            "confidence": round(conf, 4),
            "x": round(x1 / img_w, 6),
            "y": round(y1 / img_h, 6),
            "w": round((x2 - x1) / img_w, 6),
            "h": round((y2 - y1) / img_h, 6),
        })
    return path, boxes


def run(args):
    try:
        from ultralytics import YOLO
    except ImportError as e:
        emit({"type": "error", "msg": str(e)})
        sys.exit(1)

    # 检查模型文件是否存在
    model_path = Path(args.model)
    if not model_path.exists():
        emit({"type": "error", "msg": f"模型文件不存在: {model_path}"})
        sys.exit(1)

    src = Path(args.image)

    # 收集待推理图片列表
    if src.is_dir():
        images = sorted(p for p in src.iterdir() if p.suffix.lower() in SUFFIXES)
        if not images:
            emit({"type": "error", "msg": f"文件夹中没有图片: {src}"})
            sys.exit(1)
        total = len(images)
    elif src.is_file():
        images = [src]
        total = 1
    else:
        emit({"type": "error", "msg": f"路径不存在: {src}"})
        sys.exit(1)

    emit_progress(0.05, "loading", f"加载模型... (共 {total} 张图片)")
    t_start = time.perf_counter()

    try:
        model = YOLO(args.model)
    except Exception as e:
        emit({"type": "error", "msg": f"模型加载失败: {e}"})
        sys.exit(1)
    emit_progress(0.15, "loaded", "模型加载完成")

    # 逐张推理
    batch_all = 0.0
    for i, img_path in enumerate(images):
        frac = 0.15 + 0.80 * (i + 1) / total
        emit_progress(frac, "predicting", f"推理中 {i+1}/{total}  {img_path.name}")
        sys.stdout.flush()

        try:
            t0 = time.perf_counter()
            results = model.predict(
                source=str(img_path),
                conf=args.conf,
                iou=args.iou,
                imgsz=640,
                verbose=False,
            )
            elapsed = (time.perf_counter() - t0) * 1000
            batch_all += elapsed

            if results:
                path, boxes = parse_single_image(results[0], model)
            else:
                path, boxes = img_path.as_posix(), []

            emit({
                "type": "infer_result",
                "image_path": path,
                "image_id": args.image_id,
                "infer_time_ms": round(elapsed, 2),
                "model_path": args.model,
                "boxes": boxes,
            })
            sys.stdout.flush()
        except Exception as e:
            import traceback
            emit({"type": "error", "msg": f"推理第 {i+1} 张图片失败: {e}"})
            sys.stderr.write(traceback.format_exc())
            sys.stderr.flush()
            sys.exit(1)

    total_ms = (time.perf_counter() - t_start) * 1000
    avg_ms = batch_all / total if total > 0 else 0
    emit_progress(1.0, "done", f"全部完成  共 {total} 张  平均 {avg_ms:.0f}ms/张")

    # 汇总行
    emit({
        "type": "batch_summary",
        "total": total,
        "total_time_ms": round(total_ms, 2),
        "avg_time_ms": round(avg_ms, 2),
    })


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--image",    required=True)
    parser.add_argument("--model",    required=True)
    parser.add_argument("--image_id", type=int, default=-1)
    parser.add_argument("--conf",     type=float, default=0.25)
    parser.add_argument("--iou",      type=float, default=0.45)
    args = parser.parse_args()
    try:
        run(args)
    except Exception as e:
        emit({"type": "error", "msg": f"未捕获异常: {type(e).__name__}: {e}"})
        sys.exit(1)
