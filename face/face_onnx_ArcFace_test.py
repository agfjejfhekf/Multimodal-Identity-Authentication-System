import os
import sys
import warnings
import ctypes
import ctypes.wintypes

# 1. 屏蔽Python层所有警告
warnings.filterwarnings("ignore")

# 2. 禁用ONNX Runtime C++日志（强制级别为FATAL）
os.environ["ORT_LOGGING_LEVEL"] = "4"  # 仅致命错误输出
os.environ["ONNXRUNTIME_VERBOSE"] = "-1"  # 禁用详细日志
os.environ["CUDA_MODULE_LOADING"] = "LAZY"

# 3. Windows专用：重定向stderr（通过Windows API，替代libc）
def redirect_stderr_to_null():
    # Windows API常量
    STD_ERROR_HANDLE = -12
    INVALID_HANDLE_VALUE = ctypes.wintypes.HANDLE(-1).value
    NULL = None

    # 获取当前stderr句柄
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    GetStdHandle = kernel32.GetStdHandle
    GetStdHandle.argtypes = [ctypes.wintypes.DWORD]
    GetStdHandle.restype = ctypes.wintypes.HANDLE

    # 创建空设备文件句柄
    CreateFileA = kernel32.CreateFileA
    CreateFileA.argtypes = [
        ctypes.c_char_p,
        ctypes.wintypes.DWORD,
        ctypes.wintypes.DWORD,
        ctypes.c_void_p,
        ctypes.wintypes.DWORD,
        ctypes.wintypes.DWORD,
        ctypes.wintypes.HANDLE
    ]
    CreateFileA.restype = ctypes.wintypes.HANDLE

    # 重定向句柄
    SetStdHandle = kernel32.SetStdHandle
    SetStdHandle.argtypes = [ctypes.wintypes.DWORD, ctypes.wintypes.HANDLE]
    SetStdHandle.restype = ctypes.wintypes.BOOL

    # 步骤1：保存原始stderr句柄
    original_stderr = GetStdHandle(STD_ERROR_HANDLE)
    
    # 步骤2：打开nul设备
    null_handle = CreateFileA(
        b"nul",
        0x40000000,  # GENERIC_WRITE
        0x00000001,  # FILE_SHARE_READ
        NULL,
        0x00000003,  # OPEN_EXISTING
        0x00000080,  # FILE_ATTRIBUTE_NORMAL
        NULL
    )
    
    # 步骤3：重定向stderr到nul
    if null_handle != INVALID_HANDLE_VALUE:
        SetStdHandle(STD_ERROR_HANDLE, null_handle)
    
    return original_stderr, null_handle, kernel32

# 执行重定向
original_stderr, null_handle, kernel32 = redirect_stderr_to_null()

# GPU环境配置
os.environ["CUDA_VISIBLE_DEVICES"] = "0"
os.environ["ONNXRUNTIME_EXECUTION_PROVIDERS"] = "CUDAExecutionProvider,CPUExecutionProvider"

# 核心依赖导入（重定向后导入，避免警告）
import cv2
import numpy as np
import insightface
from typing import List, Dict, Tuple
import time

# 恢复stderr（保留自定义print输出）
kernel32.SetStdHandle(-12, original_stderr)
kernel32.CloseHandle(null_handle)

# -------------------------- 核心配置 --------------------------
PIC_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource"
CAM_WIDTH = 640    # 摄像头原生分辨率
CAM_HEIGHT = 480
MODEL_WIDTH = 640  # 模型最优输入尺寸（正方形，消除警告）
MODEL_HEIGHT = 640
CAMERA_ID = 0
MATCH_THRESHOLD = 0.6

# ========== 本地模型路径配置 ==========
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\antelopev2"
assert os.path.exists(LOCAL_MODEL_DIR), f"模型路径不存在：{LOCAL_MODEL_DIR}"

model_paths = {
    "det": os.path.join(LOCAL_MODEL_DIR, "scrfd_10g_bnkps.onnx"),
    "rec": os.path.join(LOCAL_MODEL_DIR, "glintr100.onnx"),
    "landmark": os.path.join(LOCAL_MODEL_DIR, "2d106det.onnx")
}

# 校验模型文件
for name, path in model_paths.items():
    assert os.path.exists(path), f"{name}模型缺失：{path}"

# ========== GPU模式加载模型（严格匹配输入尺寸） ==========
from insightface.model_zoo import get_model
from insightface.utils.face_align import norm_crop

insightface.utils.ctx_id = 0  # 强制GPU

# 1. 检测模型（输入尺寸640×640，完全匹配模型训练尺寸）
det_model = get_model(model_paths["det"])
det_model.prepare(
    ctx_id=0,
    input_size=(MODEL_WIDTH, MODEL_HEIGHT),  # 关键：用640×640而非640×480
    det_thresh=0.7,
    det_max_scale=1.0,
    providers=["CUDAExecutionProvider", "CPUExecutionProvider"]
)

# 2. 特征提取模型
rec_model = get_model(model_paths["rec"])
rec_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])

# 3. 关键点模型
landmark_model = get_model(model_paths["landmark"])
landmark_model.prepare(ctx_id=0, providers=["CUDAExecutionProvider", "CPUExecutionProvider"])

print("GPU模型加载完成")

# -------------------------- 特征维度归一化（避免匹配错误） --------------------------
def normalize_embedding(embedding: np.ndarray) -> np.ndarray:
    embedding = embedding.flatten()
    if len(embedding) != 512:
        embedding = embedding[:512] if len(embedding) > 512 else np.pad(embedding, (0, 512 - len(embedding)))
    norm = np.linalg.norm(embedding)
    return embedding / norm if norm != 0 else embedding

# -------------------------- 数据集加载 --------------------------
def load_arcface_dataset() -> Tuple[List[np.ndarray], List[str]]:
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

            bboxes, kpss = det_model.detect(img, max_num=1)
            if len(bboxes) != 1:
                continue
            
            aligned_face = norm_crop(img, kpss[0])
            embedding = rec_model.get_feat(aligned_face)
            embedding = normalize_embedding(embedding)
            
            face_features.append(embedding)
            face_names.append(person_name)
            total += 1

    if total == 0:
        raise ValueError("无有效人脸数据，请检查路径")
    print(f"加载完成：{total}张图片 | {len(set(face_names))}人")
    return face_features, face_names

# -------------------------- 人脸匹配 --------------------------
def match_face(
    embedding: np.ndarray,
    gallery_feats: List[np.ndarray],
    gallery_names: List[str]
) -> Tuple[str, float]:
    if not gallery_feats:
        return "Unknown", 0.0
    
    embedding = normalize_embedding(embedding)
    similarities = np.dot(np.array(gallery_feats), embedding)
    
    max_idx = np.argmax(similarities)
    max_sim = float(similarities[max_idx])
    
    return (gallery_names[max_idx], max_sim) if max_sim >= MATCH_THRESHOLD else ("Unknown", max_sim)

# -------------------------- 实时摄像头（适配640×480+无警告） --------------------------
def realtime_camera_recognition(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    cap = cv2.VideoCapture(CAMERA_ID)
    if not cap.isOpened():
        print("摄像头打开失败")
        return

    # 摄像头原生分辨率（640×480）
    cap.set(cv2.CAP_PROP_FRAME_WIDTH, CAM_WIDTH)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, CAM_HEIGHT)
    cap.set(cv2.CAP_PROP_FPS, 30)
    cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
    
    # 坐标映射比例（模型尺寸→摄像头尺寸）
    scale_x = CAM_WIDTH / MODEL_WIDTH
    scale_y = CAM_HEIGHT / MODEL_HEIGHT
    
    print("\n实时识别开始（按q退出 | s保存）")
    fps_start, frame_count = time.time(), 0
    fps = 0.0
    
    while True:
        ret, frame = cap.read()
        if not ret:
            break
        
        # 临时resize到模型尺寸（640×640，消除警告）
        frame_model = cv2.resize(frame, (MODEL_WIDTH, MODEL_HEIGHT), cv2.INTER_LINEAR)
        bboxes, kpss = det_model.detect(frame_model, max_num=10)

        # 计算FPS
        frame_count += 1
        elapsed = time.time() - fps_start
        if elapsed >= 1.0:
            fps = frame_count / elapsed
            fps_start, frame_count = time.time(), 0

        # 绘制结果（坐标映射回摄像头原生尺寸）
        if len(bboxes) > 0:
            for i in range(len(bboxes)):
                bbox = bboxes[i].astype(int)
                kps = kpss[i] if kpss is not None else None
                
                # 坐标映射：640×640 → 640×480
                x1 = int(bbox[0] * scale_x)
                y1 = int(bbox[1] * scale_y)
                x2 = int(bbox[2] * scale_x)
                y2 = int(bbox[3] * scale_y)

                if kps is not None:
                    aligned_face = norm_crop(frame_model, kps)
                    embedding = rec_model.get_feat(aligned_face)
                    name, sim = match_face(embedding, gallery_feats, gallery_names)
                else:
                    name, sim = "Unknown", 0.0

                # 绘制框和标签
                color = (0, 255, 0) if name != "Unknown" else (0, 0, 255)
                cv2.rectangle(frame, (x1, y1), (x2, y2), color, 2)
                label = f"{name} ({sim:.2f})"
                cv2.putText(frame, label, (x1, y1-5), cv2.FONT_HERSHEY_SIMPLEX, 0.6, color, 1)

        # 显示FPS
        cv2.putText(frame, f"GPU FPS: {fps:.1f}", (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.8, (255, 0, 0), 2)
        cv2.imshow("Face Recognition (GPU)", frame)

        # 按键处理
        key = cv2.waitKey(1) & 0xFF
        if key == ord('q'):
            break
        elif key == ord('s'):
            save_path = f"frame_{int(time.time())}.jpg"
            cv2.imwrite(save_path, frame)
            print(f"保存成功：{save_path}")

    cap.release()
    cv2.destroyAllWindows()
    print("识别结束")

# -------------------------- 批量测试 --------------------------
def batch_test_arcface(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    total, correct = 0, 0
    print("\n开始批量测试")

    for person_name in os.listdir(PIC_PATH):
        person_dir = os.path.join(PIC_PATH, person_name)
        if not os.path.isdir(person_dir):
            continue

        for img_name in os.listdir(person_dir):
            if img_name.lower().endswith(".jpg"):
                total += 1
                img_path = os.path.join(person_dir, img_name)
                img = cv2.imread(img_path)
                if img is None:
                    continue
                img = cv2.resize(img, (MODEL_WIDTH, MODEL_HEIGHT), cv2.INTER_CUBIC)

                bboxes, kpss = det_model.detect(img, max_num=1)
                if len(bboxes) != 1:
                    pred_name = "unknown"
                else:
                    aligned_face = norm_crop(img, kpss[0])
                    embedding = rec_model.get_feat(aligned_face)
                    pred_name, _ = match_face(embedding, gallery_feats, gallery_names)

                if pred_name == person_name:
                    correct += 1

    accuracy = correct / total if total > 0 else 0.0
    print(f"测试结果：总样本{total} | 正确{correct} | 准确率{accuracy:.2%}")
    return accuracy

# -------------------------- 主程序 --------------------------
if __name__ == "__main__":
    try:
        gallery_feats, gallery_names = load_arcface_dataset()

        choice = input("\n选择模式（1=实时摄像头 | 2=批量测试）：").strip()
        if choice == "1":
            realtime_camera_recognition(gallery_feats, gallery_names)
        elif choice == "2":
            batch_test_arcface(gallery_feats, gallery_names)
        else:
            print("默认运行实时摄像头模式")
            realtime_camera_recognition(gallery_feats, gallery_names)

    except Exception as e:
        print(f"程序错误：{str(e)}")