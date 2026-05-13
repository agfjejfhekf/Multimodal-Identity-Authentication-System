import cv2
import os
import numpy as np
from typing import List, Dict, Tuple
from http.server import BaseHTTPRequestHandler, HTTPServer
import threading
import time
import sys

# ===================== 核心配置 =====================
PIC_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource"
DISTANCE_THRESHOLD = 15.0  # 原始距离阈值（越小匹配度越高）
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8000  # LBPH固定8000端口
TIMEOUT_DETECT = 0.5
MAX_FRAME_SIZE = 2 * 1024 * 1024

# ===================== 全局初始化 =====================
FACE_CASCADE = cv2.CascadeClassifier(cv2.data.haarcascades + "haarcascade_frontalface_default.xml")
LBPH_RECOGNIZER = cv2.face.LBPHFaceRecognizer_create(
    radius=1,
    neighbors=8,
    grid_x=4,
    grid_y=4
)
g_label_map = {}
g_model_loaded = False

# ===================== 数据集加载 =====================
def load_lbph_dataset() -> Tuple[List[np.ndarray], List[int], Dict[int, str]]:
    face_samples = []
    face_labels = []
    label_name_map = {}
    current_label = 0

    if not os.path.exists(PIC_PATH):
        raise FileNotFoundError(f"数据集路径不存在：{PIC_PATH}")
    
    label_folders = [f for f in os.listdir(PIC_PATH) if os.path.isdir(os.path.join(PIC_PATH, f))]
    if not label_folders:
        raise ValueError(f"数据集路径下无有效文件夹：{PIC_PATH}")
    
    print(f"检测到标签文件夹：{label_folders}")
    
    for folder_name in label_folders:
        folder_path = os.path.join(PIC_PATH, folder_name)
        label_name_map[current_label] = folder_name
        
        img_files = [f for f in os.listdir(folder_path) if f.lower().endswith(".jpg")]
        if not img_files:
            print(f"警告：{folder_name} 文件夹内无JPG图片，跳过")
            continue
        
        for img_name in img_files:
            img_path = os.path.join(folder_path, img_name)
            img_gray = cv2.imread(img_path, cv2.IMREAD_GRAYSCALE)
            if img_gray is None:
                continue
            
            faces = FACE_CASCADE.detectMultiScale(
                img_gray,
                scaleFactor=1.1,
                minNeighbors=5,
                minSize=(50, 50)
            )
            
            if len(faces) == 1:
                x, y, w, h = faces[0]
                face_roi = img_gray[y:y+h, x:x+w]
                face_samples.append(face_roi)
                face_labels.append(current_label)
        
        current_label += 1
    
    if not face_samples:
        raise ValueError("未加载到任何有效人脸样本")
    
    print(f"数据集加载完成：{len(face_samples)} 个有效人脸样本")
    return face_samples, face_labels, label_name_map

# ===================== 单帧人脸检测+识别（补全8字段返回） =====================
def detect_and_recognize_face(frame_data: bytes) -> str:
    global g_model_loaded, g_label_map
    
    # 1. 解码JPG帧
    try:
        nparr = np.frombuffer(frame_data, np.uint8)
        frame = cv2.imdecode(nparr, cv2.IMREAD_COLOR)
        if frame is None:
            print("帧解码失败：空帧")
            return ""
    except Exception as e:
        print(f"帧解码失败：{e}")
        return ""
    
    # 2. 转换灰度图
    frame_gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
    
    # 3. 人脸检测（带超时控制）
    result_list = []
    try:
        detect_result = None
        def detect_worker():
            nonlocal detect_result
            detect_result = FACE_CASCADE.detectMultiScale(
                frame_gray,
                scaleFactor=1.1,
                minNeighbors=5,
                minSize=(50, 50)
            )
        
        t = threading.Thread(target=detect_worker)
        t.start()
        t.join(timeout=TIMEOUT_DETECT)
        if t.is_alive():
            print("人脸检测超时")
            return ""
        faces = detect_result if detect_result is not None else []
        
        # 4. 人脸识别（补全algorithm_type和color字段）
        for (x, y, w, h) in faces:
            face_roi = frame_gray[y:y+h, x:x+w]
            label, distance = LBPH_RECOGNIZER.predict(face_roi)
            
            # 判断匹配
            if distance <= DISTANCE_THRESHOLD:
                person_name = g_label_map.get(label, "unknown")
                color = "(0,255,0)"  # 匹配：绿色
            else:
                person_name = "unknown"
                color = "(0,0,255)"  # 不匹配：红色
            
            # 核心修复：返回8字段（x,y,w,h,name,conf,algorithm_type,color）
            result_list.append(
                f"{x},{y},{w},{h},{person_name},{round(distance, 2)},lbph,{color}"
            )
        print(f"LBPH检测到{len(result_list)}个人脸，返回：{result_list}")
        
    except Exception as e:
        print(f"检测/识别失败：{e}")
        return ""
    
    # 5. 返回结果（多个人脸用|分隔）
    return "|".join(result_list)

# ===================== HTTP请求处理器 =====================
class FaceDetectHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return  # 禁用日志
    
    def do_POST(self):
        if self.path != "/detect_face":
            self.send_response(404)
            self.end_headers()
            return
        
        content_length = int(self.headers.get('Content-Length', 0))
        if content_length <= 0 or content_length > MAX_FRAME_SIZE:
            self.send_response(400)
            self.end_headers()
            return
        
        frame_data = self.rfile.read(content_length)
        result = detect_and_recognize_face(frame_data)
        
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        self.wfile.write(result.encode('utf-8'))

# ===================== 启动HTTP服务 =====================
def run_http_server():
    global g_model_loaded, g_label_map
    try:
        samples, labels, label_map = load_lbph_dataset()
        LBPH_RECOGNIZER.train(samples, np.array(labels))
        g_label_map = label_map
        g_model_loaded = True
        print("LBPH模型训练完成，HTTP服务启动中...")
    except Exception as e:
        print(f"LBPH模型初始化失败：{e}")
        sys.exit(1)
    
    server = HTTPServer((HTTP_HOST, HTTP_PORT), FaceDetectHandler)
    server.timeout = 1
    print(f"LBPH HTTP服务已启动：http://{HTTP_HOST}:{HTTP_PORT}")
    try:
        server.serve_forever(poll_interval=0.1)
    except KeyboardInterrupt:
        pass
    server.server_close()
    print("LBPH HTTP服务已停止")

if __name__ == "__main__":
    run_http_server()