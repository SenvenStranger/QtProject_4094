"""
下载电子元件数据集
需要先安装: pip install roboflow
运行: python download_dataset.py
"""

from roboflow import Roboflow

# 如果没有 API Key，去 https://app.roboflow.com/ 注册免费账户获取
API_KEY = "YOUR_API_KEY_HERE"

def download_electronics_dataset():
    rf = Roboflow(api_key=API_KEY)
    
    # Electronics components 数据集 (141张图片)
    # 包含: resistor, capacitor, led 等电子元件
    workspace = rf.workspace()
    project = rf.project("electronics-components")
    
    version = project.version(1)
    
    # 下载 YOLO 格式
    print("正在下载 Electronics Components 数据集 (YOLO 格式)...")
    dataset = version.download("yolov8", 
                                location="F:/Qt_20260403/data")
    
    print(f"下载完成！数据保存在: {dataset.location}")
    print(f"- 训练集: train/ 目录")
    print(f"- 验证集: valid/ 目录")
    print(f"- 测试集: test/ 目录")

if __name__ == "__main__":
    if API_KEY == "YOUR_API_KEY_HERE":
        print("请先设置你的 Roboflow API KEY!")
        print("去 https://app.roboflow.com/ 注册获取免费 API Key")
    else:
        download_electronics_dataset()