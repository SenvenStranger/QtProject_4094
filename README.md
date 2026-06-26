# AutoLabelSystem

> 基于 **Qt6 + Python + YOLOv8** 的电子设备图像自动标注与训练系统  
> 架构：**MVVM** | 后端通信：**QProcess + HTTP** | 推理：**ONNX / TensorRT**

---

## 目录结构

```
F:/Qt_20260403/
├── CMakeLists.txt
├── resources/
│   ├── resources.qrc
│   └── qss/dark.qss          # 深色主题样式表
├── src/
│   ├── main.cpp
│   ├── model/                 # M 层：数据库、图像、标注、推理结果
│   │   ├── DatabaseManager.*
│   │   ├── ImageDataModel.*
│   │   ├── AnnotationModel.*
│   │   ├── TrainModelData.*
│   │   └── InferenceResult.*
│   ├── viewmodel/             # VM 层：命令封装、状态管理
│   │   ├── BaseViewModel.h
│   │   ├── MainViewModel.*
│   │   ├── AutoLabelViewModel.*
│   │   ├── EditViewModel.*
│   │   ├── ManageViewModel.*
│   │   ├── TrainViewModel.*
│   │   └── InferenceViewModel.*
│   ├── view/                  # V 层：界面控件
│   │   ├── MainWindow.*
│   │   ├── ImageCanvas.*      # 核心：带标注框的图像画布
│   │   ├── AutoLabelWidget.*
│   │   ├── EditWidget.*
│   │   ├── ManageWidget.*
│   │   ├── TrainWidget.*
│   │   ├── InferenceWidget.*
│   │   └── StatusBarWidget.*
│   ├── bridge/                # Qt ↔ Python 通信
│   │   ├── PythonBridge.*     # QProcess 调用 Python 脚本
│   │   └── InferenceClient.*  # HTTP 客户端（在线推理）
│   └── utils/
│       ├── Logger.*
│       ├── Settings.*
│       └── FileUtils.*
├── python/
│   ├── requirements.txt
│   ├── dataset/
│   │   └── preprocess.py      # 预处理：letterbox/增强/COCO→YOLO/拆分
│   ├── train/
│   │   └── train.py           # YOLOv8 训练，逐行输出 JSON 进度
│   ├── inference/
│   │   ├── infer_offline.py   # 单张离线推理
│   │   └── export_onnx.py     # 模型量化导出（ONNX/TRT/OpenVINO）
│   └── server/
│       └── server.py          # FastAPI 在线推理服务
└── data/
    ├── images/
    ├── annotations/
    ├── models/
    └── db/                    # SQLite 数据库（自动生成）
```

---

## 快速开始

### 1. 环境依赖

#### Qt（C++ 前端）
- Qt 6.5+（Widgets / Network / Sql / Charts）
- CMake 3.20+
- MSVC 2022 或 MinGW 13+

#### Python 后端
```bash
pip install -r python/requirements.txt
```

### 2. 编译

```bash
cd F:/Qt_20260403
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH="C:/Qt/6.5.0/msvc2022_64"
cmake --build . --config Release
```

### 3. 运行

```bash
./Release/AutoLabelSystem.exe
```

启动后点击 **文件 → 打开项目目录**，选择 `F:/Qt_20260403` 或任意工作目录即可初始化数据库。

---

## 功能说明

| 模块 | 功能 |
|------|------|
| 🏷️ 自动打标 | 导入图片 → 选择模型 → 一键批量推理标注 → 导出 YOLO/COCO |
| ✏️ 编辑标注 | 手动绘制/修改/删除标注框，支持撤销/重做，快捷键 Del |
| 📂 数据管理 | 数据集列表、统计已标注数量、按数据集筛选 |
| 🧠 训练模型 | 配置 YOLOv8 训练参数，实时日志，历史任务管理 |
| 🔍 推理结果 | 离线推理（本地模型）+ 在线推理（FastAPI 服务），结果可视化 |

---

## MVVM 架构说明

```
View ──(用户事件)──► ViewModel ──(业务调用)──► Model
 ▲                      │                       │
 └──(信号/属性变更)──────┘◄──(数据变更通知)──────┘
```

- **Model**：纯数据操作，不依赖 Qt Widgets，可单独测试
- **ViewModel**：通过 `Command` 对象封装操作，`emit propertyChanged()` 通知 View
- **View**：只负责显示和用户输入转发，不含业务逻辑

---

## 数据集来源

以下公开数据集适合用于电子设备目标检测训练：

### PCB 缺陷检测
| 数据集 | 地址 | 说明 |
|--------|------|------|
| **PCB Defect Dataset** | https://robotics.pkusz.edu.cn/resources/dataset/ | 北大汇智，6 类 PCB 缺陷，1386 张 |
| **DeepPCB** | https://github.com/tangsanli5201/DeepPCB | 二值化 PCB 缺陷对，9 类 |
| **HRIPCB** | https://www.kaggle.com/datasets/akhatova/pcb-defects | Kaggle，含 bounding box 标注 |

### 电子元器件识别
| 数据集 | 地址 | 说明 |
|--------|------|------|
| **Electronic Components Dataset** | https://universe.roboflow.com/components/electronic-components | Roboflow，含电阻/电容/LED 等 |
| **SMD Components** | https://universe.roboflow.com/smd/smd-components | 贴片元件检测，YOLO 格式 |
| **PASCAL VOC Electronics** | 通过 Open Images v7 筛选 | 谷歌 Open Images，含电子产品类别 |

### 通用目标检测（可迁移学习）
| 数据集 | 地址 | 说明 |
|--------|------|------|
| **COCO 2017** | https://cocodataset.org | 80 类，330K 张，最常用预训练基础 |
| **Open Images v7** | https://storage.googleapis.com/openimages | 600 类，900 万张 |

### 推荐下载工具
```bash
# Roboflow（支持直接导出 YOLO 格式）
pip install roboflow
python -c "from roboflow import Roboflow; rf=Roboflow(api_key='YOUR_KEY'); ..."

# 或使用 fiftyone 从 Open Images 筛选电子设备类别
pip install fiftyone
python -c "import fiftyone.zoo as foz; ds=foz.load_zoo_dataset('open-images-v7', split='train', label_types=['detections'], classes=['Electronics'])"
```

---

## 模型说明

系统默认支持以下模型（均来自 [Ultralytics YOLOv8](https://docs.ultralytics.com/)）：

| 模型 | 参数量 | mAP (COCO) | 适用场景 |
|------|--------|-----------|---------|
| yolov8n | 3.2M | 37.3 | 嵌入式/实时 |
| yolov8s | 11.2M | 44.9 | 平衡速度/精度 |
| yolov8m | 25.9M | 50.2 | 高精度 |
| yolov8l | 43.7M | 52.9 | 服务器推理 |
| rtdetr-l | 32M | 53.0 | Transformer检测 |

**自动下载**：首次训练时 `ultralytics` 会自动从官网下载预训练权重：
```
https://github.com/ultralytics/assets/releases/download/v0.0.0/yolov8n.pt
```

---

## Qt ↔ Python 通信协议

### 离线推理
Qt 调用：`python infer_offline.py --image <path> --model <path> --image_id N`  
Python 输出（stdout JSON 行）：
```json
{"type":"infer_result","image_id":1,"infer_time_ms":45.2,"boxes":[
  {"label":"PCB","confidence":0.92,"x":0.1,"y":0.2,"w":0.5,"h":0.4}
]}
```

### 训练进度
```json
{"type":"train_progress","epoch":10,"total":100,"loss":0.0432,"map50":0.721}
{"type":"train_done","success":true,"model_path":"runs/detect/task_1/weights/best.pt"}
```

### 在线服务
服务启动后输出：`{"type":"server_ready","url":"http://0.0.0.0:8765"}`  
Qt HTTP POST `/infer` → 返回同 infer_result 格式。

---

## 模型量化与部署

```bash
# 导出 ONNX（跨平台）
python python/inference/export_onnx.py --model best.pt --format onnx --half

# 导出 TensorRT（需要 NVIDIA GPU + TRT）
python python/inference/export_onnx.py --model best.pt --format engine --half

# 导出 OpenVINO（Intel 设备）
python python/inference/export_onnx.py --model best.pt --format openvino
```

导出后的模型可直接在 UI 的"推理结果"页面选择使用。

---

## License
MIT License
