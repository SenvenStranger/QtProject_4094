"""
train.py - 训练脚本（被 Qt QProcess 调用）

输出约定（逐行 JSON）：
  {"type":"train_progress","epoch":E,"total":T,"loss":L,"map50":M}
  {"type":"train_done","success":true,"model_path":"..."}

用法：
  python train.py --dataset <yaml_or_dir> --model <yolov8n|...> [--config '{"epochs":100,...}'] [--task_id N]
"""
import argparse
import json
import sys
import os
import io
from pathlib import Path

# Windows 控制台 UTF-8 支持
if sys.platform == 'win32':
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8', errors='replace')
    sys.stderr = io.TextIOWrapper(sys.stderr.buffer, encoding='utf-8', errors='replace')


def build_yaml(dataset_path: str, train_dir: str = "", val_dir: str = "") -> str:
    """若 dataset_path 已经是 yaml 文件则直接返回，否则自动生成。

    train_dir / val_dir: 用户在界面上指定的训练集/验证集目录（绝对路径或相对路径），
    若非空则优先使用，否则自动扫描目录结构推断。
    """
    p = Path(dataset_path)
    if p.suffix in (".yaml", ".yml"):
        return str(p)
    # 自动扫描目录结构 dataset/train, dataset/val, dataset/train/images 等
    yaml_path = p / "dataset.yaml"
    names_file = p / "classes.txt"
    names = []
    if names_file.exists():
        names = [l.strip() for l in names_file.read_text().splitlines() if l.strip()]
    else:
        names = ["PCB", "chip", "resistor", "capacitor", "connector",
                 "LED", "transistor", "IC", "battery", "switch"]

    # 用户指定路径优先
    if train_dir and val_dir:
        # 若是绝对路径则直接用，若是相对路径则相对于 dataset_path 拼接
        train_path = train_dir if Path(train_dir).is_absolute() else str(Path(dataset_path) / train_dir)
        val_path   = val_dir   if Path(val_dir).is_absolute()   else str(Path(dataset_path) / val_dir)
    elif train_dir:
        train_path = train_dir if Path(train_dir).is_absolute() else str(Path(dataset_path) / train_dir)
        # 验证集自动检测
        if (p / "valid" / "images").exists():
            val_path = "valid/images"
        elif (p / "val" / "images").exists():
            val_path = "val/images"
        elif (p / "valid").exists():
            val_path = "valid"
        else:
            val_path = "valid/images"
    else:
        # 检测目录结构：DeepPCB 格式是 train/images, valid/images
        if (p / "train" / "images").exists():
            train_path = "train/images"
        elif (p / "images" / "train").exists():
            train_path = "images/train"
        elif (p / "train").exists():
            train_path = "train"
        else:
            train_path = "train/images"

        if (p / "valid" / "images").exists():
            val_path = "valid/images"
        elif (p / "val" / "images").exists():
            val_path = "val/images"
        elif (p / "images" / "val").exists():
            val_path = "images/val"
        elif (p / "valid").exists():
            val_path = "valid"
        else:
            val_path = "valid/images"

    content = {
        "path": str(p.resolve()),
        "train": train_path,
        "val":   val_path,
        "nc":    len(names),
        "names": names,
    }
    import yaml
    with open(yaml_path, "w") as f:
        yaml.dump(content, f, allow_unicode=True)
    return str(yaml_path)


class ProgressCallback:
    def __init__(self, total_epochs):
        self.total = total_epochs
        self.best_mAP50 = 0.0          # 训练过程中最佳的 mAP50
        self.last_box_loss = 0.0       # 最后一个 epoch 的 box_loss
        self.last_cls_loss = 0.0       # 最后一个 epoch 的 cls_loss
        self.last_dfl_loss = 0.0       # 最后一个 epoch 的 dfl_loss

    def on_train_epoch_end(self, trainer):
        epoch = trainer.epoch + 1
        total_loss = float(trainer.loss) if hasattr(trainer, "loss") else 0.0

        # 分项 loss（Ultralytics trainer.loss_items 是 Tensor: [box, cls, dfl]）
        box_loss = 0.0
        cls_loss = 0.0
        dfl_loss = 0.0
        if hasattr(trainer, "loss_items") and trainer.loss_items is not None:
            items = trainer.loss_items
            if len(items) >= 3:
                box_loss = float(items[0])
                cls_loss = float(items[1])
                dfl_loss = float(items[2])

        # 验证指标 mAP50（大写键名，与 Qt 端正则匹配）
        mAP50 = 0.0
        if hasattr(trainer, "metrics") and trainer.metrics:
            mAP50 = float(trainer.metrics.get("metrics/mAP50(B)", 0.0))

        # 跟踪最佳 mAP50 和最终分项 loss（供 train_done 使用）
        if mAP50 > self.best_mAP50:
            self.best_mAP50 = mAP50
        self.last_box_loss = box_loss
        self.last_cls_loss = cls_loss
        self.last_dfl_loss = dfl_loss

        msg = {
            "type": "train_progress",
            "epoch": epoch,
            "total": self.total,
            "loss": round(total_loss, 4),
            "box_loss": round(box_loss, 4),
            "cls_loss": round(cls_loss, 4),
            "dfl_loss": round(dfl_loss, 4),
            "mAP50": round(mAP50, 4)
        }
        print(json.dumps(msg), flush=True)


def run(args):
    try:
        from ultralytics import YOLO
        import yaml
    except ImportError as e:
        print(json.dumps({"type": "error", "msg": str(e)}), flush=True)
        sys.exit(1)

    cfg = {}
    if args.config:
        try:
            cfg = json.loads(args.config)
        except Exception:
            pass

    epochs   = int(cfg.get("epochs", 100))
    imgsz    = int(cfg.get("imgsz", 640))
    batch    = int(cfg.get("batch", 16))
    device   = cfg.get("device", "0")
    project  = cfg.get("project", "runs/detect")
    name     = cfg.get("name", f"task_{args.task_id}")

    data_yaml = build_yaml(args.dataset, args.train_dir, args.val_dir)

    model_name = args.model if args.model.endswith(".pt") else args.model + ".pt"
    model = YOLO(model_name)

    cb = ProgressCallback(epochs)
    model.add_callback("on_train_epoch_end", cb.on_train_epoch_end)

    try:
        results = model.train(
            data=data_yaml,
            epochs=epochs,
            imgsz=imgsz,
            batch=batch,
            device=device,
            project=project,
            name=name,
            exist_ok=True,
            verbose=False,
        )
        best_model = str(Path(project) / name / "weights" / "best.pt")
        print(json.dumps({
            "type": "train_done",
            "success": True,
            "model_path": best_model,
            "best_mAP50": round(cb.best_mAP50, 4),
            "final_box_loss": round(cb.last_box_loss, 4),
            "final_cls_loss": round(cb.last_cls_loss, 4),
            "final_dfl_loss": round(cb.last_dfl_loss, 4),
        }), flush=True)
    except Exception as e:
        print(json.dumps({"type": "train_done", "success": False, "error": str(e)}), flush=True)
        sys.exit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--dataset",    required=True)
    parser.add_argument("--model",      default="yolov8n")
    parser.add_argument("--config",     default="{}")
    parser.add_argument("--task_id",    type=int, default=0)
    parser.add_argument("--train_dir",  default="", help="训练集目录路径（绝对或相对）")
    parser.add_argument("--val_dir",    default="", help="验证集目录路径（绝对或相对）")
    run(parser.parse_args())
