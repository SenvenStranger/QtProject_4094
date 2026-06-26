"""
preprocess.py - 数据集预处理工具

功能：
  1. 图片缩放 / 填充到指定尺寸（letterbox）
  2. 数据增强（翻转、亮度、对比度、随机裁剪）
  3. 按比例拆分 train/val/test
  4. 转换标注格式（COCO JSON → YOLO txt）

用法：
  python preprocess.py --src <dataset_dir> --dst <output_dir> [--imgsz 640]
                        [--split 0.8 0.1 0.1] [--augment] [--from_coco coco.json]
"""
import argparse
import json
import os
import random
import shutil
from pathlib import Path


def letterbox(img, target=640):
    """Resize + pad to square."""
    import cv2, numpy as np
    h, w = img.shape[:2]
    scale = target / max(h, w)
    nh, nw = int(h * scale), int(w * scale)
    resized = cv2.resize(img, (nw, nh))
    canvas = np.full((target, target, 3), 114, dtype=np.uint8)
    pad_top  = (target - nh) // 2
    pad_left = (target - nw) // 2
    canvas[pad_top:pad_top+nh, pad_left:pad_left+nw] = resized
    return canvas, scale, pad_left, pad_top


def augment_image(img):
    """简单数据增强（水平翻转、亮度扰动）。"""
    import cv2, numpy as np
    # 水平翻转（50%）
    if random.random() < 0.5:
        img = cv2.flip(img, 1)
    # 亮度 / 对比度
    alpha = random.uniform(0.7, 1.3)
    beta  = random.randint(-30, 30)
    img = cv2.convertScaleAbs(img, alpha=alpha, beta=beta)
    return img


def coco_to_yolo(coco_json: str, output_dir: str):
    """将 COCO JSON 标注转换为 YOLO txt 格式。"""
    with open(coco_json) as f:
        coco = json.load(f)
    cat_map = {c["id"]: i for i, c in enumerate(coco["categories"])}
    img_map = {img["id"]: img for img in coco["images"]}
    os.makedirs(output_dir, exist_ok=True)

    # 写 classes.txt
    with open(os.path.join(output_dir, "classes.txt"), "w") as f:
        for c in coco["categories"]:
            f.write(c["name"] + "\n")

    annos_by_img = {}
    for anno in coco["annotations"]:
        iid = anno["image_id"]
        annos_by_img.setdefault(iid, []).append(anno)

    for img_id, img_info in img_map.items():
        W, H = img_info["width"], img_info["height"]
        lines = []
        for anno in annos_by_img.get(img_id, []):
            cls = cat_map[anno["category_id"]]
            x, y, w, h = anno["bbox"]
            cx = (x + w / 2) / W
            cy = (y + h / 2) / H
            nw = w / W
            nh = h / H
            lines.append(f"{cls} {cx:.6f} {cy:.6f} {nw:.6f} {nh:.6f}")
        fname = Path(img_info["file_name"]).stem + ".txt"
        with open(os.path.join(output_dir, fname), "w") as f:
            f.write("\n".join(lines))
    print(f"[OK] COCO → YOLO 转换完成，输出到 {output_dir}")


def split_dataset(src: str, dst: str, splits=(0.8, 0.1, 0.1), imgsz=640, augment=False):
    """扫描 src，缩放图片，拆分到 dst/images/{train,val,test} 及 dst/labels/."""
    import cv2
    src_p = Path(src)
    img_files = list(src_p.rglob("*.jpg")) + list(src_p.rglob("*.jpeg")) \
              + list(src_p.rglob("*.png")) + list(src_p.rglob("*.bmp"))
    random.shuffle(img_files)
    n = len(img_files)
    splits_n = [int(n * splits[0]), int(n * (splits[0] + splits[1]))]
    subsets = {
        "train": img_files[:splits_n[0]],
        "val":   img_files[splits_n[0]:splits_n[1]],
        "test":  img_files[splits_n[1]:],
    }
    for subset, files in subsets.items():
        img_out = Path(dst) / "images" / subset
        lbl_out = Path(dst) / "labels" / subset
        img_out.mkdir(parents=True, exist_ok=True)
        lbl_out.mkdir(parents=True, exist_ok=True)
        for fp in files:
            img = cv2.imread(str(fp))
            if img is None:
                continue
            img_lb, *_ = letterbox(img, imgsz)
            if augment and subset == "train":
                img_lb = augment_image(img_lb)
            cv2.imwrite(str(img_out / fp.name), img_lb)
            # 复制对应标注
            lbl_src = fp.with_suffix(".txt")
            if lbl_src.exists():
                shutil.copy(str(lbl_src), str(lbl_out / lbl_src.name))
    print(f"[OK] 数据集预处理完成，共 {n} 张，输出到 {dst}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--src",        required=True)
    parser.add_argument("--dst",        required=True)
    parser.add_argument("--imgsz",      type=int, default=640)
    parser.add_argument("--split",      nargs=3, type=float, default=[0.8, 0.1, 0.1])
    parser.add_argument("--augment",    action="store_true")
    parser.add_argument("--from_coco",  default=None)
    args = parser.parse_args()

    if args.from_coco:
        lbl_dir = str(Path(args.dst) / "labels_yolo")
        coco_to_yolo(args.from_coco, lbl_dir)

    split_dataset(args.src, args.dst, tuple(args.split), args.imgsz, args.augment)
