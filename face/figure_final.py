import os
import sys
import warnings
import ctypes
import ctypes.wintypes
import cv2
import numpy as np
from typing import List, Dict, Tuple
from http.server import BaseHTTPRequestHandler, HTTPServer
import threading
import time

# ===================== 全局配置 =====================
# 基础路径
PIC_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource"
# HTTP服务配置
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8000
TIMEOUT_DETECT = 0.5
MAX_FRAME_SIZE = 2 * 1024 * 1024
# 算法切换全局变量（默认LBPH）
g_detect_mode = "lbph"  # 可选值：lbph / arcface
g_mode_lock = threading.Lock()
# 阈值配置
LBPH_DISTANCE_THRESHOLD = 15.0  # LBPH原始距离阈值（越小越匹配）
ARCFACE_MATCH_THRESHOLD = 0.6   # ArcFace相似度阈值（越大越匹配）
# 模型尺寸
CAM_WIDTH = 640
CAM_HEIGHT = 480
MODEL_WIDTH = 640
MODEL_HEIGHT = 640
# ArcFace模型路径
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\antelopev2"

# ===================== 初始化屏蔽警告（ArcFace） =====================
warnings.filterwarnings("ignore")
os.environ["ORT_LOGGING_LEVEL"] = "4"
os.environ["ONNXRUNTIME_VERBOSE"] = "-1"
os.environ["CUDA_MODULE_LOADING"] = "LAZY"
os.environ["CUDA_VISIBLE_DEVICES"] = "0"
os.environ["ONNXRUNTIME_EXECUTION_PROVIDERS"] = "CUDAExecutionProvider,CPUExecutionProvider"

# ===================== Windows stderr重定向（ArcFace） =====================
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

# ===================== 全局初始化 =====================
# LBPH初始化
FACE_CASCADE = cv2.CascadeClassifier(cv2.data.haarcascades + "haarcascade_frontalface_default.xml")
LBPH_RECOGNIZER = cv2.face.LBPHFaceRecognizer_create(radius=1, neighbors=8, grid_x=4, grid_y=4)
g_lbph_label_map = {}
g_lbph_model_loaded = False

# ArcFace初始化
g_arcface_models = {}
g_arcface_gallery_feats = []
g_arcface_gallery_names = []
g_arcface_model_loaded = False

# ===================== ArcFace工具函数 =====================
def normalize_embedding(embedding: np.ndarray) -> np.ndarray:
    embedding = embedding.flatten()
    if len(embedding) != 512:
        embedding = embedding[:512] if len(embedding) > 512 else np.pad(embedding, (0, 512 - len(embedding)))
    norm = np.linalg.norm(embedding)
    return embedding / norm if norm != 0 else embedding

# ===================== 数据集加载 =====================
def load_lbph_dataset() -> Tuple[List[np.ndarray], List[int], Dict[int, str]]:
    """加载LBPH数据集"""
    face_samples = []
    face_labels = []
    label_name_map = {}
    current_label = 0

    if not os.path.exists(PIC_PATH):
        raise FileNotFoundError(f"数据集路径不存在：{PIC_PATH}")
    
    label_folders = [f for f in os.listdir(PIC_PATH) if os.path.isdir(os.path.join(PIC_PATH, f))]
    if not label_folders:
        raise ValueError(f"数据集路径下无有效文件夹：{PIC_PATH}")
    
    print(f"LBPH检测到标签文件夹：{label_folders}")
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
            
            faces = FACE_CASCADE.detectMultiScale(img_gray, scaleFactor=1.1, minNeighbors=5, minSize=(50, 50))
            if len(faces) == 1:
                x, y, w, h = faces[0]
                face_roi = img_gray[y:y+h, x:x+w]
                face_samples.append(face_roi)
                face_labels.append(current_label)
        current_label += 1
    
    if not face_samples:
        raise ValueError("LBPH未加载到任何有效人脸样本")
    print(f"LBPH数据集加载完成：{len(face_samples)} 个有效人脸样本")
    return face_samples, face_labels, label_name_map

def load_arcface_dataset() -> Tuple[List[np.ndarray], List[str]]:
    """加载ArcFace数据集"""
    face_features, face_names = [], []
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

            bboxes, kpss = g_arcface_models["det"].detect(img, max_num=1)
            if len(bboxes) != 1:
                continue
            
            from insightface.utils.face_align import norm_crop
            aligned_face = norm_crop(img, kpss[0])
            embedding = g_arcface_models["rec"].get_feat(aligned_face)
            embedding = normalize_embedding(embedding)
            
            face_features.append(embedding)
            face_names.append(person_name)
            total += 1

    if total == 0:
        raise ValueError("ArcFace无有效人脸数据，请检查路径")
    print(f"ArcFace加载完成：{total}张图片 | {len(set(face_names))}人")
    return face_features, face_names

def load_arcface_models():
    """加载ArcFace模型（GPU）"""
    global g_arcface_models
    model_paths = {
        "det": os.path.join(LOCAL_MODEL_DIR, "scrfd_10g_bnkps.onnx"),
        "rec": os.path.join(LOCAL_MODEL_DIR, "glintr100.onnx"),
        "landmark": os.path.join(LOCAL_MODEL_DIR, "2d106det.onnx")
    }
    # 校验模型文件
    for name, path in model_paths.items():
        assert os.path.exists(path), f"{name}模型缺失：{path}"
    
    # 导入insightface（重定向后导入）
    import insightface
    from insightface.model_zoo import get_model
    insightface.utils.ctx_id = 0  # 强制GPU
    
    # 加载检测模型
    det_model = get_model(model_paths["det"])
    det_model.prepare(
        ctx_id=0,
        input_size=(MODEL_WIDTH, MODEL_HEIGHT),
        det_thresh=0.7,
        det_max_scale=1.0,
        providers=["CUDAExecutionProvider", "CPUExecutionProvider"]
    )
    # 加载特征提取模型
    rec_model = get_model(model_paths["rec"])
    rec_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])
    # 加载关键点模型
    landmark_model = get_model(model_paths["landmark"])
    landmark_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])
    
    g_arcface_models = {
        "det": det_model,
        "rec": rec_model,
        "landmark": landmark_model
    }
    print("ArcFace GPU模型加载完成")

# ===================== 人脸检测&识别核心逻辑 =====================
def detect_and_recognize_lbph(frame: np.ndarray) -> List[str]:
    """LBPH检测识别（返回原始格式）"""
    result_list = []
    frame_gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
    
    # 人脸检测（带超时）
    detect_result = None
    def detect_worker():
        nonlocal detect_result
        detect_result = FACE_CASCADE.detectMultiScale(frame_gray, scaleFactor=1.1, minNeighbors=5, minSize=(50, 50))
    t = threading.Thread(target=detect_worker)
    t.start()
    t.join(timeout=TIMEOUT_DETECT)
    if t.is_alive():
        print("LBPH人脸检测超时")
        return []
    faces = detect_result if detect_result is not None else []
    
    # 识别
    for (x, y, w, h) in faces:
        face_roi = frame_gray[y:y+h, x:x+w]
        label, distance = LBPH_RECOGNIZER.predict(face_roi)
        # 判断匹配
        if distance <= LBPH_DISTANCE_THRESHOLD:
            person_name = g_lbph_label_map.get(label, "unknown")
        else:
            person_name = "unknown"
        # 拼接结果：x,y,w,h,name,confidence,algorithm_type,color
        result_list.append(f"{x},{y},{w},{h},{person_name},{round(distance, 2)},haar_lbph,(0,0,255)")
    return result_list

def detect_and_recognize_arcface(frame: np.ndarray) -> List[str]:
    """ArcFace检测识别（GPU，绿色框，onnx_ArcFace算法）"""
    result_list = []
    # 缩放至模型尺寸
    frame_model = cv2.resize(frame, (MODEL_WIDTH, MODEL_HEIGHT), cv2.INTER_LINEAR)
    bboxes, kpss = g_arcface_models["det"].detect(frame_model, max_num=10)
    # 坐标映射比例（模型→摄像头）
    scale_x = CAM_WIDTH / MODEL_WIDTH
    scale_y = CAM_HEIGHT / MODEL_HEIGHT
    
    # 识别
    from insightface.utils.face_align import norm_crop
    for i in range(len(bboxes)):
        bbox = bboxes[i].astype(int)
        kps = kpss[i] if kpss is not None else None
        if kps is None:
            continue
        
        # 坐标映射回原始尺寸
        x1 = int(bbox[0] * scale_x)
        y1 = int(bbox[1] * scale_y)
        w = int((bbox[2] - bbox[0]) * scale_x)
        h = int((bbox[3] - bbox[1]) * scale_y)
        
        # 特征提取&匹配
        aligned_face = norm_crop(frame_model, kps)
        embedding = g_arcface_models["rec"].get_feat(aligned_face)
        embedding = normalize_embedding(embedding)
        
        similarities = np.dot(np.array(g_arcface_gallery_feats), embedding)
        max_idx = np.argmax(similarities)
        max_sim = float(similarities[max_idx])
        
        # 判断匹配
        if max_sim >= ARCFACE_MATCH_THRESHOLD:
            person_name = g_arcface_gallery_names[max_idx]
        else:
            person_name = "unknown"
        
        # 拼接结果：x,y,w,h,name,confidence,algorithm_type,color（绿色：(0,255,0)）
        result_list.append(f"{x1},{y1},{w},{h},{person_name},{round(max_sim, 2)},onnx_ArcFace,(0,255,0)")
    return result_list

def process_frame(frame_data: bytes) -> str:
    """统一帧处理入口：判断指令/检测帧，切换模式/执行检测"""
    global g_detect_mode, g_arcface_model_loaded, g_lbph_model_loaded
    
    # 1. 判断是否是模式切换指令（指令格式：mode:arcface 或 mode:lbph）
    try:
        # 尝试解码为字符串（指令），失败则为图片帧
        cmd = frame_data.decode('utf-8').strip()
        if cmd.startswith("mode:"):
            new_mode = cmd.split(":")[1].strip()
            if new_mode in ["lbph", "arcface"]:
                with g_mode_lock:
                    g_detect_mode = new_mode
                    # 懒加载模型（首次切换时加载）
                    if new_mode == "arcface" and not g_arcface_model_loaded:
                        load_arcface_models()
                        g_arcface_gallery_feats, g_arcface_gallery_names = load_arcface_dataset()
                        g_arcface_model_loaded = True
                    print(f"切换检测模式为：{g_detect_mode}")
                return f"ok:mode_{new_mode}"  # 返回切换成功标识
            else:
                return "error:invalid_mode"
    except UnicodeDecodeError:
        # 不是指令，是图片帧
        pass
    
    # 2. 图片帧解码
    try:
        nparr = np.frombuffer(frame_data, np.uint8)
        frame = cv2.imdecode(nparr, cv2.IMREAD_COLOR)
        if frame is None:
            return ""
    except Exception as e:
        print(f"帧解码失败：{e}")
        return ""
    
    # 3. 根据当前模式执行检测
    with g_mode_lock:
        current_mode = g_detect_mode
    
    if current_mode == "lbph":
        if not g_lbph_model_loaded:
            return "error:lbph_model_not_loaded"
        result_list = detect_and_recognize_lbph(frame)
    elif current_mode == "arcface":
        if not g_arcface_model_loaded:
            return "error:arcface_model_not_loaded"
        result_list = detect_and_recognize_arcface(frame)
    else:
        return "error:unknown_mode"
    
    # 4. 返回结果（多个人脸用|分隔）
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
        
        # 读取帧数据/指令
        frame_data = self.rfile.read(content_length)
        # 处理帧/指令
        result = process_frame(frame_data)
        
        # 返回响应
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        self.wfile.write(result.encode('utf-8'))

# ===================== 启动HTTP服务 =====================
def run_http_server():
    global g_lbph_model_loaded, g_lbph_label_map
    # 初始化LBPH模型（默认加载）
    try:
        samples, labels, label_map = load_lbph_dataset()
        LBPH_RECOGNIZER.train(samples, np.array(labels))
        g_lbph_label_map = label_map
        g_lbph_model_loaded = True
        print("LBPH模型训练完成")
    except Exception as e:
        print(f"LBPH模型初始化失败：{e}")
        sys.exit(1)
    
    # 恢复stderr（ArcFace）
    kernel32.SetStdHandle(-12, original_stderr)
    kernel32.CloseHandle(null_handle)
    
    # 启动HTTP服务
    server = HTTPServer((HTTP_HOST, HTTP_PORT), FaceDetectHandler)
    server.timeout = 1
    print(f"HTTP服务已启动：http://{HTTP_HOST}:{HTTP_PORT}")
    print(f"默认检测模式：{g_detect_mode}")
    try:
        server.serve_forever(poll_interval=0.1)
    except KeyboardInterrupt:
        pass
    server.server_close()
    print("HTTP服务已停止")

if __name__ == "__main__":
    run_http_server()