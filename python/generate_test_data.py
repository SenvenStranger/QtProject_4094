"""
生成测试数据集 - 电子元件模拟图像
运行: python generate_test_data.py
"""

import os
import random
from PIL import Image, ImageDraw, ImageFont

# 数据目录
DATA_DIR = "F:/Qt_20260403/data"
TRAIN_IMAGES = os.path.join(DATA_DIR, "train", "images")
TRAIN_LABELS = os.path.join(DATA_DIR, "train", "labels")
VAL_IMAGES = os.path.join(DATA_DIR, "valid", "images")
VAL_LABELS = os.path.join(DATA_DIR, "valid", "labels")

# 类别定义 (YOLO 格式: class_id x_center y_center width height)
CLASSES = ["resistor", "capacitor", "led", "ic", "diode"]

# 生成随机电子元件图像
def generate_component_image(width=640, height=640):
    img = Image.new('RGB', (width, height), color=(240, 240, 245))
    draw = ImageDraw.Draw(img)
    
    annotations = []
    
    # 随机生成 3-8 个元件
    num_components = random.randint(3, 8)
    
    for i in range(num_components):
        cls = random.randint(0, len(CLASSES) - 1)
        
        # 随机位置和大小
        x = random.randint(50, width - 150)
        y = random.randint(50, height - 150)
        w = random.randint(40, 100)
        h = random.randint(30, 80)
        
        # 颜色根据类别
        colors = {
            "resistor": (80, 70, 60),    # 棕色
            "capacitor": (40, 40, 200),   # 蓝色
            "led": (200, 0, 0),           # 红色
            "ic": (30, 30, 30),           # 黑色
            "diode": (200, 180, 100),     # 金色
        }
        fill_color = colors[CLASSES[cls]]
        
        # 绘制元件形状
        if CLASSES[cls] == "resistor":
            # 电阻：矩形带条纹
            draw.rectangle([x, y + h//3, x + w, y + 2*h//3], fill=fill_color)
            for j in range(5):
                draw.line([x + j*w//6, y, x + j*w//6, y + h], fill=(0,0,0), width=2)
        elif CLASSES[cls] == "capacitor":
            # 电容：圆形
            draw.ellipse([x, y, x + w, y + h], fill=fill_color, outline=(0,0,0), width=2)
        elif CLASSES[cls] == "led":
            # LED：圆形带引脚
            draw.ellipse([x + 20, y, x + w - 20, y + h], fill=fill_color, outline=(0,0,0), width=2)
            draw.line([x, y + h//2, x + 20, y + h//2], fill=(100,100,100), width=3)
            draw.line([x + w - 20, y + h//2, x + w, y + h//2], fill=(100,100,100), width=3)
        elif CLASSES[cls] == "ic":
            # IC：带引脚的矩形
            draw.rectangle([x + 10, y + 10, x + w - 10, y + h - 10], fill=fill_color, outline=(0,0,0), width=2)
            # 引脚
            for j in range(8):
                draw.line([x + 10, y + j*h//8, x, y + j*h//8], fill=(100,100,100), width=2)
                draw.line([x + w - 10, y + j*h//8, x + w, y + j*h//8], fill=(100,100,100), width=2)
        else:
            # 二极管：三角形+线
            draw.polygon([(x + w//2, y), (x + w, y + h), (x, y + h)], fill=fill_color, outline=(0,0,0))
        
        # YOLO 格式标注 (归一化)
        x_center = (x + w/2) / width
        y_center = (y + h/2) / height
        norm_w = w / width
        norm_h = h / height
        
        annotations.append(f"{cls} {x_center:.6f} {y_center:.6f} {norm_w:.6f} {norm_h:.6f}")
    
    return img, annotations

def create_dataset():
    # 创建目录
    for d in [TRAIN_IMAGES, TRAIN_LABELS, VAL_IMAGES, VAL_LABELS]:
        os.makedirs(d, exist_ok=True)
    
    print("正在生成训练集 (100 张)...")
    for i in range(100):
        img, annotations = generate_component_image()
        img_path = os.path.join(TRAIN_IMAGES, f"img_{i:04d}.jpg")
        label_path = os.path.join(TRAIN_LABELS, f"img_{i:04d}.txt")
        
        img.save(img_path, quality=95)
        with open(label_path, 'w') as f:
            f.write('\n'.join(annotations))
        
        if (i + 1) % 20 == 0:
            print(f"  已生成 {i+1}/100 张")
    
    print("正在生成验证集 (20 张)...")
    for i in range(20):
        img, annotations = generate_component_image()
        img_path = os.path.join(VAL_IMAGES, f"img_{i:04d}.jpg")
        label_path = os.path.join(VAL_LABELS, f"img_{i:04d}.txt")
        
        img.save(img_path, quality=95)
        with open(label_path, 'w') as f:
            f.write('\n'.join(annotations))
    
    # 创建 data.yaml 配置文件
    yaml_content = f"""# 电子元件检测数据集配置
path: {DATA_DIR}
train: train/images
val: valid/images

names:
  0: resistor
  1: capacitor
  2: led
  3: ic
  4: diode
"""
    with open(os.path.join(DATA_DIR, "data.yaml"), 'w', encoding='utf-8') as f:
        f.write(yaml_content)
    
    print(f"\n完成！数据集结构:")
    print(f"  训练集: {TRAIN_IMAGES} (100张)")
    print(f"  验证集: {VAL_IMAGES} (20张)")
    print(f"  配置文件: {os.path.join(DATA_DIR, 'data.yaml')}")
    print(f"\n类别: {CLASSES}")

if __name__ == "__main__":
    create_dataset()