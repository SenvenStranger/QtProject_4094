"""
quantize.py - 模型量化脚本（被 Qt QProcess 调用）

支持量化方式：
  - ptq_int8  : Post Training Quantization，权重+激活都映射为 INT8
  - ptq_fp16  : FP16 半精度（TensorRT / ONNX FP16）
  - srt_int8  : Static Range Tuning（校准数据集驱动的静态量化）

输出约定（逐行 JSON）：
  {"type":"quant_progress","step":"calibrating","progress":0.5,"msg":"校准中..."}
  {"type":"quant_done","success":true,"quant_model_path":"...","size_mb":X,"method":"ptq_int8"}
  {"type":"error","msg":"..."}

用法：
  python quantize.py
      --model    <best.pt>
      --method   <ptq_int8|ptq_fp16|srt_int8>
      --data     <dataset.yaml 或数据目录，SRT 时必传>
      --imgsz    640
      --batch    32
      --task_id  N
      --output   <输出目录，默认 runs/quantize>
"""
import argparse
import json
import sys
import os
import io
import traceback
from pathlib import Path

# Windows 控制台 UTF-8 支持
if sys.platform == 'win32':
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8', errors='replace')
    sys.stderr = io.TextIOWrapper(sys.stderr.buffer, encoding='utf-8', errors='replace')


def emit(obj: dict):
    print(json.dumps(obj, ensure_ascii=False), flush=True)


def get_model_size_mb(path: str) -> float:
    try:
        return round(os.path.getsize(path) / 1024 / 1024, 2)
    except Exception:
        return 0.0


def ensure_yaml(data_arg: str) -> str:
    """若传入目录则尝试找到/生成 yaml；若已是 yaml 直接返回。"""
    p = Path(data_arg)
    if p.suffix in ('.yaml', '.yml') and p.exists():
        return str(p)
    # 目录中查找 yaml
    if p.is_dir():
        yamls = list(p.glob('*.yaml')) + list(p.glob('*.yml'))
        if yamls:
            return str(yamls[0])
        # 根据实际目录结构生成 yaml
        yaml_path = p / 'dataset.yaml'
        names_file = p / 'classes.txt'
        names = []
        if names_file.exists():
            names = [l.strip() for l in names_file.read_text(encoding='utf-8').splitlines() if l.strip()]
        if not names:
            names = ['defect']
        import yaml

        # 自动检测 train/val 目录结构
        def _detect_subdir(base, candidates):
            for sub in candidates:
                d = base / sub
                if d.exists() and d.is_dir():
                    imgs = list(d.glob('*.jpg')) + list(d.glob('*.png')) + list(d.glob('*.bmp'))
                    if imgs:
                        return sub
            return None

        train_dir = _detect_subdir(p, ['train/images', 'train', 'images/train']) or 'train/images'
        val_dir   = _detect_subdir(p, ['valid/images', 'val/images', 'valid', 'val', 'test/images', 'test']) or 'valid/images'

        content = {
            'path': str(p.resolve()),
            'train': train_dir,
            'val':   val_dir,
            'nc':    len(names),
            'names': names,
        }
        with open(yaml_path, 'w', encoding='utf-8') as f:
            yaml.dump(content, f, allow_unicode=True)
        return str(yaml_path)
    return data_arg


def quantize_ptq_fp16(model_path: str, output_dir: str, imgsz: int, task_id: int) -> str:
    """FP16 半精度导出（ONNX fp16）"""
    from ultralytics import YOLO
    emit({"type": "quant_progress", "step": "loading", "progress": 0.1, "msg": "加载模型..."})
    model = YOLO(model_path)
    emit({"type": "quant_progress", "step": "exporting", "progress": 0.5, "msg": "导出 FP16 ONNX..."})

    out_name = f"quant_fp16_task{task_id}"
    # 注意：不要提前 mkdir out_name 目录，否则 Ultralytics 会自动加数字后缀
    exported = model.export(
        format='onnx',
        imgsz=imgsz,
        half=True,
        dynamic=False,
        simplify=True,
        project=output_dir,
        name=out_name,
    )
    emit({"type": "quant_progress", "step": "done", "progress": 1.0, "msg": "FP16 导出完成"})
    return str(exported)


def quantize_ptq_int8(model_path: str, output_dir: str, imgsz: int, task_id: int) -> str:
    """
    PTQ INT8：Post Training Dynamic Quantization
    先导出 FP32 ONNX，再用 onnxruntime.quantize_dynamic 做动态 INT8 量化。
    动态量化不需要校准数据集，速度快，精度损失比静态量化略大。
    """
    try:
        import onnxruntime
        from onnxruntime.quantization import quantize_dynamic, QuantType
    except ImportError as e:
        emit({"type": "error", "msg": f"缺少依赖: {e}。请安装 onnxruntime"})
        sys.exit(1)

    from ultralytics import YOLO

    # 第1步：导出 FP32 ONNX
    emit({"type": "quant_progress", "step": "loading", "progress": 0.1, "msg": "加载模型并导出 FP32 ONNX..."})
    model = YOLO(model_path)
    fp32_name = f"quant_ptq_fp32_task{task_id}"
    fp32_path = str(model.export(
        format='onnx',
        imgsz=imgsz,
        half=False,
        simplify=True,
        project=output_dir,
        name=fp32_name,
    ))

    # 第2步：动态量化
    emit({"type": "quant_progress", "step": "quantizing", "progress": 0.6,
          "msg": "PTQ INT8 动态量化中..."})

    out_dir = Path(output_dir) / f"quant_ptq_int8_task{task_id}"
    out_dir.mkdir(parents=True, exist_ok=True)
    int8_path = str(out_dir / "model_ptq_int8.onnx")

    quantize_dynamic(
        model_input=fp32_path,
        model_output=int8_path,
        weight_type=QuantType.QInt8,
    )

    emit({"type": "quant_progress", "step": "done", "progress": 1.0, "msg": "PTQ INT8 动态量化完成"})
    return int8_path


def quantize_srt_int8(model_path: str, data_yaml: str, output_dir: str,
                      imgsz: int, batch: int, task_id: int) -> str:
    """
    SRT（Static Range Tuning）量化：
    用校准数据集统计激活值的 min/max，生成量化参数，再用 onnxruntime / onnx_quantize 做静态量化。
    流程：
      1. 导出 FP32 ONNX
      2. 使用 onnxruntime 收集校准数据
      3. 调用 onnxruntime.quantization.quantize_static 做 INT8 静态量化
    """
    try:
        import onnx
        import onnxruntime
        from onnxruntime.quantization import quantize_static, CalibrationDataReader, QuantType
    except ImportError as e:
        emit({"type": "error", "msg": f"缺少依赖: {e}。请安装 onnx onnxruntime-tools"})
        sys.exit(1)

    from ultralytics import YOLO
    import numpy as np
    import yaml

    emit({"type": "quant_progress", "step": "export_fp32", "progress": 0.1,
          "msg": "第1步：导出 FP32 ONNX..."})
    model = YOLO(model_path)
    fp32_name = f"quant_srt_fp32_task{task_id}"
    fp32_path = str(model.export(
        format='onnx',
        imgsz=imgsz,
        half=False,
        simplify=True,
        project=output_dir,
        name=fp32_name,
    ))

    emit({"type": "quant_progress", "step": "collect_data", "progress": 0.3,
          "msg": "第2步：收集校准数据..."})

    # 读取校准图片列表
    yaml_file = Path(data_yaml).resolve()
    with open(yaml_file, 'r', encoding='utf-8') as f:
        cfg = yaml.safe_load(f)

    # yaml 中 path 若为相对路径，基于 yaml 文件所在目录解析
    raw_path = cfg.get('path', '.')
    data_root = Path(raw_path)
    if not data_root.is_absolute():
        data_root = (yaml_file.parent / data_root).resolve()

    # 按优先级尝试多个验证集目录
    val_rel = cfg.get('val', 'valid/images')
    candidates = [
        data_root / val_rel,                  # yaml 中 val 字段
        data_root / 'valid' / 'images',       # 默认 valid/images
        data_root / 'val' / 'images',         # val/images
        data_root / 'valid',                   # valid/
        data_root / 'val',                     # val/
        data_root / 'test' / 'images',        # test/images
        data_root / 'test',                    # test/
        data_root,                             # 数据根目录本身
    ]
    val_dir = None
    for c in candidates:
        if c.exists() and c.is_dir():
            # 检查目录中是否有图片
            test_imgs = list(c.glob('*.jpg')) + list(c.glob('*.png')) + list(c.glob('*.bmp'))
            if test_imgs:
                val_dir = c
                break

    # 若仍未找到，递归搜索数据根目录
    if val_dir is None:
        emit({"type": "quant_progress", "step": "collect_data", "progress": 0.35,
              "msg": f"未在标准目录找到图片，递归搜索 {data_root} ..."})
        image_paths = list(data_root.rglob('*.jpg')) + list(data_root.rglob('*.png')) + \
                      list(data_root.rglob('*.bmp'))
    else:
        image_paths = list(val_dir.glob('*.jpg')) + list(val_dir.glob('*.png')) + \
                      list(val_dir.glob('*.bmp'))

    image_paths = image_paths[:200]   # 最多取 200 张做校准

    if not image_paths:
        searched = [str(c) for c in candidates]
        emit({"type": "error",
              "msg": f"校准数据集为空！yaml={data_yaml}, data_root={data_root}, "
                     f"已搜索路径: {searched}。请确认数据集目录中包含图片文件。"})
        sys.exit(1)

    class PCBCalibReader(CalibrationDataReader):
        def __init__(self, paths, sz):
            import cv2
            self.paths = paths
            self.sz    = sz
            self.idx   = 0
            self._cv2  = cv2

        def get_next(self):
            if self.idx >= len(self.paths):
                return None
            img = self._cv2.imread(str(self.paths[self.idx]))
            if img is None:
                self.idx += 1
                return self.get_next()
            img = self._cv2.resize(img, (self.sz, self.sz))
            img = img[:, :, ::-1].astype(np.float32) / 255.0
            img = np.transpose(img, (2, 0, 1))[np.newaxis]  # 1,3,H,W
            self.idx += 1
            return {"images": img}

    calib = PCBCalibReader(image_paths, imgsz)

    emit({"type": "quant_progress", "step": "quantizing", "progress": 0.6,
          "msg": f"第3步：SRT INT8 量化（校准集 {len(image_paths)} 张）..."})

    out_dir  = Path(output_dir) / f"quant_srt_int8_task{task_id}"
    out_dir.mkdir(parents=True, exist_ok=True)
    int8_path = str(out_dir / "model_srt_int8.onnx")

    try:
        quantize_static(
            model_input=fp32_path,
            model_output=int8_path,
            calibration_data_reader=calib,
            quant_type=QuantType.QInt8,
        )
    except Exception as e:
        emit({"type": "error", "msg": f"SRT 量化失败: {e}"})
        sys.exit(1)

    emit({"type": "quant_progress", "step": "done", "progress": 1.0,
          "msg": "SRT INT8 量化完成"})
    return int8_path


def run(args):
    output_dir = args.output or "runs/quantize"
    Path(output_dir).mkdir(parents=True, exist_ok=True)

    method = args.method.lower()
    data_yaml = ensure_yaml(args.data) if args.data else ""

    try:
        if method == "ptq_fp16":
            out_path = quantize_ptq_fp16(args.model, output_dir, args.imgsz, args.task_id)
        elif method == "ptq_int8":
            # PTQ INT8（动态量化）不需要校准数据集
            out_path = quantize_ptq_int8(args.model, output_dir,
                                         args.imgsz, args.task_id)
        elif method == "srt_int8":
            if not data_yaml:
                emit({"type": "error", "msg": "SRT INT8 需要 --data 参数指定校准数据集"})
                sys.exit(1)
            out_path = quantize_srt_int8(args.model, data_yaml, output_dir,
                                          args.imgsz, args.batch, args.task_id)
        else:
            emit({"type": "error", "msg": f"不支持的量化方式: {method}"})
            sys.exit(1)

        size_mb = get_model_size_mb(out_path)
        emit({
            "type":             "quant_done",
            "success":          True,
            "quant_model_path": out_path,
            "size_mb":          size_mb,
            "method":           method,
            "task_id":          args.task_id,
        })

    except Exception as e:
        import traceback as _tb_mod
        tb = _tb_mod.format_exc()
        emit({"type": "quant_done", "success": False, "error": str(e),
              "traceback": tb, "task_id": args.task_id})
        # 同时输出到 stderr 供 QProcess MergedChannels 捕获
        print(tb, file=sys.stderr, flush=True)
        sys.exit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--model",   required=True, help="原始 .pt 模型路径")
    parser.add_argument("--method",  default="ptq_fp16",
                        choices=["ptq_fp16", "ptq_int8", "srt_int8"])
    parser.add_argument("--data",    default="",   help="数据集目录或 yaml（INT8 时必传）")
    parser.add_argument("--imgsz",   type=int, default=640)
    parser.add_argument("--batch",   type=int, default=32)
    parser.add_argument("--task_id", type=int, default=0)
    parser.add_argument("--output",  default="runs/quantize")
    run(parser.parse_args())
