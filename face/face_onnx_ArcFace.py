import os
import sys
import warnings
import ctypes
import ctypes.wintypes
import cv2
import numpy as np
import insightface
from typing import List, Dict, Tuple
from http.server import BaseHTTPRequestHandler, HTTPServer
import threading
import time

# ===================== 1. 全局警告/日志屏蔽（保留ArcFace原有逻辑） =====================
warnings.filterwarnings("ignore")
os.environ["ORT_LOGGING_LEVEL"] = "4"
os.environ["ONNXRUNTIME_VERBOSE"] = "-1"
os.environ["CUDA_MODULE_LOADING"] = "LAZY"

# Windows stderr重定向（临时屏蔽ONNX Runtime警告）
def redirect_stderr_to_null():
    STD_ERROR_HANDLE = -12
    INVALID_HANDLE_VALUE = ctypes.wintypes.HANDLE(-1).value
    NULL = None

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    GetStdHandle = kernel32.GetStdHandle
    GetStdHandle.argtypes = [ctypes.wintypes.DWORD]
    GetStdHandle.restype = ctypes.wintypes.HANDLE

    CreateFileA = kernel32.CreateFileA
    CreateFileA.argtypes = [ctypes.c_char_p, ctypes.wintypes.DWORD, ctypes.wintypes.DWORD, ctypes.c_void_p, ctypes.wintypes.DWORD, ctypes.wintypes.DWORD, ctypes.wintypes.HANDLE]
    CreateFileA.restype = ctypes.wintypes.HANDLE

    SetStdHandle = kernel32.SetStdHandle
    SetStdHandle.argtypes = [ctypes.wintypes.DWORD, ctypes.wintypes.HANDLE]
    SetStdHandle.restype = ctypes.wintypes.BOOL

    original_stderr = GetStdHandle(STD_ERROR_HANDLE)
    null_handle = CreateFileA(b"nul", 0x40000000, 0x00000001, NULL, 0x00000003, 0x00000080, NULL)
    
    if null_handle != INVALID_HANDLE_VALUE:
        SetStdHandle(STD_ERROR_HANDLE, null_handle)
    
    return original_stderr, null_handle, kernel32

original_stderr, null_handle, kernel32 = redirect_stderr_to_null()

# GPU环境配置
os.environ["CUDA_VISIBLE_DEVICES"] = "0"
os.environ["ONNXRUNTIME_EXECUTION_PROVIDERS"] = "CUDAExecutionProvider,CPUExecutionProvider"

# 核心依赖导入（重定向后导入）
from insightface.model_zoo import get_model
from insightface.utils.face_align import norm_crop

# 恢复stderr（保留自定义print）
kernel32.SetStdHandle(-12, original_stderr)
kernel32.CloseHandle(null_handle)

# ===================== 2. 核心配置（对齐LBPH结构，适配MFC） =====================
# 数据集路径和LBPH保持一致
PIC_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource"
# HTTP服务配置（ArcFace用8001端口，对应MFC的PORT_ARCFACE）
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8001
# 检测超时（和LBPH一致）
TIMEOUT_DETECT = 0.5
# 帧大小限制（和LBPH一致）
MAX_FRAME_SIZE = 2 * 1024 * 1024
# ArcFace匹配阈值（相似度≥0.6为匹配）
MATCH_THRESHOLD = 0.6
# 模型/摄像头尺寸配置
CAM_WIDTH = 640    # MFC接收的帧尺寸
CAM_HEIGHT = 480
MODEL_WIDTH = 640  # ArcFace模型最优尺寸
MODEL_HEIGHT = 640

# 本地模型路径
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\antelopev2"
model_paths = {
    "det": os.path.join(LOCAL_MODEL_DIR, "scrfd_10g_bnkps.onnx"),
    "rec": os.path.join(LOCAL_MODEL_DIR, "glintr100.onnx"),
    "landmark": os.path.join(LOCAL_MODEL_DIR, "2d106det.onnx")
}

# ===================== 3. 全局初始化（对齐LBPH的全局变量结构） =====================
# ArcFace模型全局变量
g_det_model = None
g_rec_model = None
g_landmark_model = None
# 数据集特征/标签全局变量（对齐LBPH的g_label_map）
g_gallery_feats = []
g_gallery_names = []
g_model_loaded = False

# ===================== 4. 数据集加载（替换LBPH的load_lbph_dataset） =====================
def load_arcface_dataset() -> bool:
    """加载ArcFace数据集，返回是否成功（对齐LBPH的返回逻辑）"""
    global g_gallery_feats, g_gallery_names, g_model_loaded
    
    g_gallery_feats.clear()
    g_gallery_names.clear()
    
    if not os.path.exists(PIC_PATH):
        print(f"数据集路径不存在：{PIC_PATH}")
        return False
    
    # 校验模型文件
    for name, path in model_paths.items():
        if not os.path.exists(path):
            print(f"{name}模型缺失：{path}")
            return False
    
    # 加载ArcFace模型（GPU模式）
    try:
        global g_det_model, g_rec_model, g_landmark_model
        insightface.utils.ctx_id = 0  # 强制GPU
        
        # 检测模型（匹配输入尺寸）
        g_det_model = get_model(model_paths["det"])
        g_det_model.prepare(
            ctx_id=0,
            input_size=(MODEL_WIDTH, MODEL_HEIGHT),
            det_thresh=0.7,
            det_max_scale=1.0,
            providers=["CUDAExecutionProvider", "CPUExecutionProvider"]
        )
        
        # 特征提取模型
        g_rec_model = get_model(model_paths["rec"])
        g_rec_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])
        
        # 关键点模型
        g_landmark_model = get_model(model_paths["landmark"])
        g_landmark_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])
        
    except Exception as e:
        print(f"模型加载失败：{e}")
        return False
    
    # 加载数据集特征
    total = 0
    for person_name in os.listdir(PIC_PATH):
        person_dir = os.path.join(PIC_PATH, person_name)
        if not os.path.isdir(person_dir):
            continue

        for img_name in os.listdir(person_dir):
            if not img_name.lower().endswith(".jpg"):
                continue
            
            img_path = os.path.join(person_dir, img_name)
            img = cv2.imread(img_path)
            if img is None:
                continue
            img = cv2.resize(img, (MODEL_WIDTH, MODEL_HEIGHT), interpolation=cv2.INTER_CUBIC)

            # 检测人脸
            bboxes, kpss = g_det_model.detect(img, max_num=1)
            if len(bboxes) != 1:
                continue
            
            # 提取特征
            aligned_face = norm_crop(img, kpss[0])
            embedding = g_rec_model.get_feat(aligned_face)
            # 特征归一化
            embedding = embedding.flatten()
            if len(embedding) != 512:
                embedding = embedding[:512] if len(embedding) > 512 else np.pad(embedding, (0, 512 - len(embedding)))
            norm = np.linalg.norm(embedding)
            embedding = embedding / norm if norm != 0 else embedding
            
            g_gallery_feats.append(embedding)
            g_gallery_names.append(person_name)
            total += 1

    if total == 0:
        print("无有效人脸数据")
        return False
    
    print(f"ArcFace数据集加载完成：{total}张图片 | {len(set(g_gallery_names))}人")
    g_model_loaded = True
    return True

# ===================== 5. 特征匹配（内部函数） =====================
def match_face(embedding: np.ndarray) -> Tuple[str, float]:
    """匹配人脸特征，返回(姓名, 相似度)"""
    if not g_gallery_feats:
        return "unknown", 0.0
    
    # 归一化输入特征
    embedding = embedding.flatten()
    if len(embedding) != 512:
        embedding = embedding[:512] if len(embedding) > 512 else np.pad(embedding, (0, 512 - len(embedding)))
    norm = np.linalg.norm(embedding)
    embedding = embedding / norm if norm != 0 else embedding
    
    # 计算余弦相似度
    similarities = np.dot(np.array(g_gallery_feats), embedding)
    max_idx = np.argmax(similarities)
    max_sim = float(similarities[max_idx])
    
    return (g_gallery_names[max_idx], max_sim) if max_sim >= MATCH_THRESHOLD else ("unknown", max_sim)

# ===================== 6. 单帧检测识别（完全对齐LBPH的detect_and_recognize_face） =====================
def detect_and_recognize_face(frame_data: bytes) -> str:
    """
    处理MFC发送的JPG帧，返回格式：x,y,w,h,name,conf,algorithm_type,color|...
    完全对齐LBPH的返回逻辑，适配MFC的解析
    """
    global g_model_loaded
    
    # 1. 校验模型状态
    if not g_model_loaded:
        print("模型未加载完成")
        return ""
    
    # 2. 解码JPG帧
    try:
        nparr = np.frombuffer(frame_data, np.uint8)
        frame = cv2.imdecode(nparr, cv2.IMREAD_COLOR)
        if frame is None:
            return ""
    except Exception as e:
        print(f"帧解码失败：{e}")
        return ""
    
    # 3. 人脸检测（带超时控制，和LBPH一致）
    result_list = []
    try:
        detect_result = None
        
        def detect_worker():
            """检测子线程（避免阻塞）"""
            nonlocal detect_result
            # 缩放帧到模型尺寸
            frame_model = cv2.resize(frame, (MODEL_WIDTH, MODEL_HEIGHT), cv2.INTER_LINEAR)
            # ArcFace检测
            detect_result = g_det_model.detect(frame_model, max_num=10)
        
        # 启动检测线程并设置超时
        t = threading.Thread(target=detect_worker)
        t.start()
        t.join(timeout=TIMEOUT_DETECT)
        if t.is_alive():
            print("ArcFace检测超时")
            return ""
        
        bboxes, kpss = detect_result if detect_result is not None else (None, None)
        if bboxes is None or len(bboxes) == 0:
            return ""
        
        # 坐标映射比例（模型尺寸→MFC接收的640x480）
        scale_x = CAM_WIDTH / MODEL_WIDTH
        scale_y = CAM_HEIGHT / MODEL_HEIGHT
        
        # 4. 逐个识别人脸
        for i in range(len(bboxes)):
            bbox = bboxes[i].astype(int)
            kps = kpss[i] if kpss is not None else None
            
            # 坐标映射（640x640 → 640x480）
            x1 = int(bbox[0] * scale_x)
            y1 = int(bbox[1] * scale_y)
            x2 = int(bbox[2] * scale_x)
            y2 = int(bbox[3] * scale_y)
            w = x2 - x1
            h = y2 - y1
            
            # 提取特征并匹配
            if kps is not None:
                frame_model = cv2.resize(frame, (MODEL_WIDTH, MODEL_HEIGHT), cv2.INTER_LINEAR)
                aligned_face = norm_crop(frame_model, kps)
                embedding = g_rec_model.get_feat(aligned_face)
                name, sim = match_face(embedding)
                # 保留2位小数（和LBPH的距离格式一致）
                conf = round(sim, 2)
            else:
                name = "unknown"
                conf = 0.0
            
            # 算法类型（MFC解析用）
            algorithm_type = "onnx_ArcFace"
            # 颜色（匹配MFC绘制逻辑：匹配为绿色，未知为红色）
            color = "(0,255,0)" if name != "unknown" else "(0,0,255)"
            
            # 拼接结果（完全对齐MFC的解析格式）
            result_list.append(f"{x1},{y1},{w},{h},{name},{conf},{algorithm_type},{color}")
        
    except Exception as e:
        print(f"检测/识别失败：{e}")
        return ""
    
    # 5. 返回多个人脸结果（用|分隔，和LBPH一致）
    return "|".join(result_list)

# ===================== 7. HTTP请求处理器（完全复用LBPH的逻辑） =====================
class FaceDetectHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return  # 禁用HTTP日志
    
    def do_POST(self):
        # 仅处理/detect_face接口（和LBPH一致）
        if self.path != "/detect_face":
            self.send_response(404)
            self.end_headers()
            return
        
        # 校验帧大小
        content_length = int(self.headers.get('Content-Length', 0))
        if content_length <= 0 or content_length > MAX_FRAME_SIZE:
            self.send_response(400)
            self.end_headers()
            return
        
        # 读取帧数据并处理
        frame_data = self.rfile.read(content_length)
        result = detect_and_recognize_face(frame_data)
        
        # 返回结果（UTF-8编码，和LBPH一致）
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        self.wfile.write(result.encode('utf-8'))

# ===================== 8. 启动HTTP服务（对齐LBPH的run_http_server） =====================
def run_http_server():
    """启动ArcFace HTTP服务（和LBPH的启动逻辑完全一致）"""
    global g_model_loaded
    
    # 加载数据集和模型
    if not load_arcface_dataset():
        print("ArcFace模型初始化失败")
        sys.exit(1)
    
    # 启动HTTP服务
    server = HTTPServer((HTTP_HOST, HTTP_PORT), FaceDetectHandler)
    server.timeout = 1
    print(f"ArcFace HTTP服务已启动：http://{HTTP_HOST}:{HTTP_PORT}")
    try:
        server.serve_forever(poll_interval=0.1)
    except KeyboardInterrupt:
        pass
    server.server_close()
    print("ArcFace HTTP服务已停止")

# ===================== 9. 主函数（对齐LBPH的入口） =====================
if __name__ == "__main__":
    run_http_server()