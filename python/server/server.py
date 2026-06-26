"""
server.py - 在线推理服务（FastAPI）

启动后向 stdout 输出：
  {"type":"server_ready","url":"http://0.0.0.0:<port>"}

接口：
  POST /infer   multipart/form-data  file=<image>
  返回：{"type":"infer_result","image_id":-1,"infer_time_ms":T,"boxes":[...]}

用法：
  python server.py --model best.pt --port 8765
"""
import argparse
import json
import sys
import time
import io

import uvicorn
from fastapi import FastAPI, File, UploadFile
from fastapi.responses import JSONResponse


app = FastAPI(title="AutoLabel Inference Server")
_model = None


@app.on_event("startup")
async def startup():
    global _model
    try:
        from ultralytics import YOLO
        _model = YOLO(app.state.model_path)
        msg = {"type": "server_ready", "url": f"http://0.0.0.0:{app.state.port}"}
        print(json.dumps(msg), flush=True)
    except Exception as e:
        print(json.dumps({"type": "error", "msg": str(e)}), flush=True)
        sys.exit(1)


@app.post("/infer")
async def infer(file: UploadFile = File(...)):
    if _model is None:
        return JSONResponse({"error": "模型未加载"}, status_code=503)
    data = await file.read()
    import numpy as np, cv2
    nparr = np.frombuffer(data, np.uint8)
    img   = cv2.imdecode(nparr, cv2.IMREAD_COLOR)
    t0    = time.perf_counter()
    results = _model.predict(source=img, verbose=False)
    elapsed = (time.perf_counter() - t0) * 1000
    boxes = []
    for r in results:
        h, w = r.orig_shape
        for box in r.boxes:
            x1,y1,x2,y2 = box.xyxy[0].tolist()
            cls_id = int(box.cls[0])
            label  = _model.names.get(cls_id, str(cls_id))
            boxes.append({
                "label": label,
                "confidence": round(float(box.conf[0]), 4),
                "x": round(x1/w, 6), "y": round(y1/h, 6),
                "w": round((x2-x1)/w, 6), "h": round((y2-y1)/h, 6),
            })
    return {
        "type": "infer_result",
        "image_id": -1,
        "infer_time_ms": round(elapsed, 2),
        "boxes": boxes,
    }


@app.get("/health")
def health():
    return {"status": "ok", "model": str(app.state.model_path)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--model", required=True)
    parser.add_argument("--port",  type=int, default=8765)
    parser.add_argument("--host",  default="0.0.0.0")
    args = parser.parse_args()

    app.state.model_path = args.model
    app.state.port       = args.port
    uvicorn.run(app, host=args.host, port=args.port, log_level="warning")
