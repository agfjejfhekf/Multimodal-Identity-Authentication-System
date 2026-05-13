import os
import sys
import warnings
import ctypes
import ctypes.wintypes
import numpy as np
import torchaudio
import torch
import torch.nn as nn
import io
from http.server import BaseHTTPRequestHandler, HTTPServer
import threading
from transformers import HubertModel, Wav2Vec2FeatureExtractor

# ===================== 1. 警告/日志屏蔽 =====================
warnings.filterwarnings("ignore")
os.environ["CUDA_MODULE_LOADING"] = "LAZY"
os.environ["TORCH_CUDNN_V8_API_ENABLED"] = "1"
os.environ["HF_HUB_DISABLE_DOWNLOAD"] = "1"

# Windows专用：重定向stderr屏蔽冗余日志
def redirect_stderr_to_null():
    STD_ERROR_HANDLE = -12
    INVALID_HANDLE_VALUE = ctypes.wintypes.HANDLE(-1).value
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    
    original_stderr = kernel32.GetStdHandle(STD_ERROR_HANDLE)
    null_handle = kernel32.CreateFileA(
        b"nul", 0x40000000, 0x00000001, None, 0x00000003, 0x00000080, None
    )
    if null_handle != INVALID_HANDLE_VALUE:
        kernel32.SetStdHandle(STD_ERROR_HANDLE, null_handle)
    return original_stderr, null_handle, kernel32

original_stderr, null_handle, kernel32 = redirect_stderr_to_null()

# ===================== 2. 核心配置 =====================
AUDIO_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource"
MATCH_THRESHOLD = 0.7  
SAMPLE_RATE = 16000
CHUNK_DURATION = 3
CHUNK_SIZE = SAMPLE_RATE * CHUNK_DURATION
DEVICE = torch.device("cuda" if torch.cuda.is_available() else "cpu")

# HuBERT-SV本地模型目录（和测试脚本一致）
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\hubert_sv_pretrain"
# 校验模型文件（强制校验，避免缺失）
required_files = [
    "pytorch_model.bin",       
    "config.json",             
    "preprocessor_config.json"
]
for file in required_files:
    file_path = os.path.join(LOCAL_MODEL_DIR, file)
    assert os.path.exists(file_path), f"本地HuBERT模型文件缺失：{file_path}"

# HTTP服务配置
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8003
MAX_AUDIO_SIZE = 3 * 1024 * 1024  
TIMEOUT_PROCESS = 5.0  # 延长超时时间

# 全局声纹库
g_gallery_feats = []
g_gallery_names = []

# ===================== 3. HuBERT-SV核心模块 =====================
class HubertSV(nn.Module):
    """HuBERT-SV声纹特征提取器：仅保留注意力加权池化"""
    def __init__(self, hubert_model: HubertModel):
        super().__init__()
        self.hubert = hubert_model
        self.feature_dim = 768  # HuBERT-base固定维度
    
    @torch.no_grad()
    def forward(self, input_values: torch.Tensor) -> torch.Tensor:
        # 前向传播获取所有层隐藏状态
        outputs = self.hubert(input_values=input_values, output_hidden_states=True)
        hidden_states = outputs.hidden_states[-1]  # [1, seq_len, 768]
        
        # 注意力加权池化（简化：直接基于帧方差计算权重）
        frame_variance = torch.var(hidden_states, dim=-1, keepdim=True)  # [1, seq_len, 1]
        attention_weights = torch.softmax(frame_variance, dim=1)  # 简化缩放
        embedding = torch.sum(hidden_states * attention_weights, dim=1)  # [1, 768]
        # L2归一化（保证余弦相似度计算准确）
        embedding = torch.nn.functional.normalize(embedding, p=2, dim=-1)
        
        return embedding

# ===================== 4. 模型初始化 =====================
# 全局模型初始化（强制成功，避免返回None）
feature_extractor = Wav2Vec2FeatureExtractor.from_pretrained(LOCAL_MODEL_DIR)
hubert_model = HubertModel.from_pretrained(LOCAL_MODEL_DIR).to(DEVICE)
hubert_model.eval()
speaker_encoder = HubertSV(hubert_model).to(DEVICE)
speaker_encoder.eval()

# 固定重采样器
resampler = torchaudio.transforms.Resample(
    orig_freq=44100,
    new_freq=SAMPLE_RATE
).to(DEVICE)

# 恢复stderr
kernel32.SetStdHandle(-12, original_stderr)
kernel32.CloseHandle(null_handle)

# ===================== 5. 特征提取（增加bytes版本） =====================
@torch.no_grad()
def extract_speaker_embedding(audio_path: str) -> np.ndarray:
    # 1. 基础音频处理
    waveform, sr = torchaudio.load(audio_path)
    waveform = waveform.to(DEVICE)
    if waveform.ndim > 1 and waveform.shape[0] > 1:
        waveform = torch.mean(waveform, dim=0, keepdim=True)
    if waveform.ndim == 1:
        waveform = waveform.unsqueeze(0)
    if sr != SAMPLE_RATE:
        waveform = resampler(waveform)
    
    # 2. HuBERT特征预处理
    waveform_np = waveform.squeeze(0).cpu().numpy()
    inputs = feature_extractor(
        waveform_np,
        sampling_rate=SAMPLE_RATE,
        return_tensors="pt",
        padding=True,
        max_length=CHUNK_SIZE,
        truncation=True
    )
    input_values = inputs["input_values"].to(DEVICE)
    
    # 3. 提取声纹嵌入
    embedding = speaker_encoder(input_values)  # [1, 768]
    embedding = embedding.squeeze(0).cpu().numpy()
    
    # 4. 最终归一化
    norm = np.linalg.norm(embedding)
    return embedding / norm if norm != 0 else embedding

@torch.no_grad()
def extract_speaker_embedding_from_bytes(audio_bytes: bytes) -> np.ndarray:
    """适配MFC的bytes版本特征提取（复用测试脚本逻辑）"""
    try:
        audio_io = io.BytesIO(audio_bytes)
        waveform, sr = torchaudio.load(audio_io)
        waveform = waveform.to(DEVICE)
        
        # 复用测试脚本的音频处理逻辑
        if waveform.ndim > 1 and waveform.shape[0] > 1:
            waveform = torch.mean(waveform, dim=0, keepdim=True)
        if waveform.ndim == 1:
            waveform = waveform.unsqueeze(0)
        if sr != SAMPLE_RATE:
            waveform = resampler(waveform)
        
        # HuBERT特征预处理
        waveform_np = waveform.squeeze(0).cpu().numpy()
        inputs = feature_extractor(
            waveform_np,
            sampling_rate=SAMPLE_RATE,
            return_tensors="pt",
            padding=True,
            max_length=CHUNK_SIZE,
            truncation=True
        )
        input_values = inputs["input_values"].to(DEVICE)
        
        # 提取嵌入并归一化
        embedding = speaker_encoder(input_values)
        embedding = embedding.squeeze(0).cpu().numpy()
        norm = np.linalg.norm(embedding)
        return embedding / norm if norm != 0 else embedding
    except Exception as e:
        print(f"特征提取失败：{str(e)}")
        return np.array([])

# ===================== 6. 加载声纹库 =====================
def load_speaker_dataset():
    global g_gallery_feats, g_gallery_names
    speaker_feats, speaker_names = [], []
    total = 0

    if not os.path.exists(AUDIO_PATH):
        raise ValueError(f"声纹库路径不存在：{AUDIO_PATH}")

    for speaker_name in os.listdir(AUDIO_PATH):
        speaker_dir = os.path.join(AUDIO_PATH, speaker_name)
        if not os.path.isdir(speaker_dir):
            continue

        for audio_name in os.listdir(speaker_dir):
            if not audio_name.lower().endswith(".wav"):
                continue
            
            audio_path = os.path.join(speaker_dir, audio_name)
            try:
                embedding = extract_speaker_embedding(audio_path)
                if len(embedding) > 0:  # 过滤空特征
                    speaker_feats.append(embedding)
                    speaker_names.append(speaker_name)
                    total += 1
            except Exception as e:
                print(f"加载声纹库音频失败：{audio_path}，错误：{str(e)}")

    if total == 0:
        raise ValueError("声纹库无有效数据！请检查AUDIO_PATH下的文件结构")
    
    g_gallery_feats = speaker_feats
    g_gallery_names = speaker_names

# ===================== 7. 声纹匹配（余弦相似度） =====================
def match_speaker(embedding):
    if len(embedding) == 0 or len(g_gallery_feats) == 0:
        return "unknown", 0.0
    
    # 转换为numpy数组
    gallery_feats_np = np.array(g_gallery_feats)
    embedding_np = embedding.reshape(1, -1)
    
    # 核心：计算纯余弦相似度（点积，因为特征已L2归一化）
    cos_sim = np.dot(gallery_feats_np, embedding_np.T).squeeze()  # 范围[-1,1]
    
    # 按用户分组计算平均相似度
    unique_names = list(set(g_gallery_names))
    avg_sims = {}
    for name in unique_names:
        # 提取该用户所有音频的相似度
        name_sims = cos_sim[np.array(g_gallery_names) == name]
        avg_sims[name] = float(np.median(name_sims)) if len(name_sims) > 0 else 0.0
    
    # 找到最高平均相似度的用户
    max_name = max(avg_sims, key=avg_sims.get)
    max_sim = avg_sims[max_name]
    
    # 对比阈值判断是否匹配
    return (max_name, max_sim) if max_sim >= MATCH_THRESHOLD else ("unknown", max_sim)

# ===================== 8. HTTP服务处理器 =====================
class MFCRequestHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return  # 屏蔽默认日志
    
    def do_POST(self):
        if self.path != "/detect_voice":
            self.send_response(404)
            self.end_headers()
            return
        
        try:
            content_length = int(self.headers.get('Content-Length', 0))
            if content_length <= 0 or content_length > MAX_AUDIO_SIZE:
                self.send_response(400)
                self.end_headers()
                return
            
            # 读取MFC发送的音频数据
            audio_data = self.rfile.read(content_length)
            result = ["unknown", 0.0]
            embedding = np.array([])
            
            # 执行特征提取和匹配（复用测试脚本逻辑）
            def process():
                nonlocal result, embedding
                embedding = extract_speaker_embedding_from_bytes(audio_data)
                result = list(match_speaker(embedding))
            
            # 延长超时时间，确保推理完成
            t = threading.Thread(target=process)
            t.start()
            t.join(timeout=TIMEOUT_PROCESS)
            
            # 构造MFC所需响应（格式和ECAPA-TDNN一致）
            is_human = "1" if (result[0] != "unknown" and result[1] >= MATCH_THRESHOLD) else "0"
            speaker = result[0]
            confidence = result[1]
            algorithm_type = "hubert_sv"
            # 特征向量转字符串
            if len(embedding) > 0:
                voice_feature = '|'.join([f"{x:.6f}" for x in embedding])
            else:
                voice_feature = ""
            
            # 响应格式：is_human,speaker,confidence,algorithm_type,voice_feature
            response_str = f"{is_human},{speaker},{confidence},{algorithm_type},{voice_feature}"
            
            # 发送响应（UTF-8编码，和ECAPA-TDNN一致）
            self.send_response(200)
            self.send_header('Content-Type', 'text/plain; charset=utf-8')
            self.end_headers()
            self.wfile.write(response_str.encode('utf-8'))
            
        except Exception as e:
            # 异常时返回兜底响应，避免MFC解析失败
            self.send_response(200)
            self.send_header('Content-Type', 'text/plain; charset=utf-8')
            self.end_headers()
            self.wfile.write(f"0,unknown,0.0,hubert_sv,".encode('utf-8'))

# ===================== 9. 启动HTTP服务 =====================
def start_http_server():
    # 先加载声纹库（强制成功）
    try:
        load_speaker_dataset()
    except Exception as e:
        sys.exit(1)
    
    # 启动HTTP服务
    server = HTTPServer((HTTP_HOST, HTTP_PORT), MFCRequestHandler)

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        server.server_close()
        

# ===================== 主程序 =====================
if __name__ == "__main__":
    start_http_server()


# import os
# import sys
# import warnings
# import ctypes
# import ctypes.wintypes
# import numpy as np
# import torchaudio
# import torch
# import torch.nn as nn
# import io
# import time
# from http.server import BaseHTTPRequestHandler, HTTPServer, ThreadingHTTPServer
# import threading
# from collections import defaultdict
# from transformers import HubertModel, Wav2Vec2FeatureExtractor

# # ===================== 1. 全局配置集中管理（便于维护，不改变原有值） =====================
# CONFIG = {
#     # 路径配置
#     "AUDIO_PATH": r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource",
#     "LOCAL_MODEL_DIR": r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\hubert_sv_pretrain",
#     # 模型配置
#     "MATCH_THRESHOLD": 0.7,
#     "SAMPLE_RATE": 16000,
#     "CHUNK_DURATION": 3,
#     "CHUNK_SIZE": 16000 * 3,
#     "DEVICE": torch.device("cuda" if torch.cuda.is_available() else "cpu"),
#     "FP16_ENABLE": False,  # 临时关闭FP16避免梯度问题（核心修复点1）
#     # HTTP服务配置
#     "HTTP_HOST": "127.0.0.1",
#     "HTTP_PORT": 8003,
#     "MAX_AUDIO_SIZE": 3 * 1024 * 1024,
#     "TIMEOUT_PROCESS": 5.0,
#     # 容错配置
#     "MIN_AUDIO_DURATION": 0.5,  # 最小有效音频长度（秒）
#     "VALID_SIM_RANGE": (0.0, 1.0)  # 有效相似度范围
# }

# # ===================== 2. 警告/日志屏蔽（保留原有逻辑，优化实现） =====================
# warnings.filterwarnings("ignore")
# os.environ.update({
#     "CUDA_MODULE_LOADING": "LAZY",
#     "TORCH_CUDNN_V8_API_ENABLED": "1",
#     "HF_HUB_DISABLE_DOWNLOAD": "1",
#     "TORCH_NO_CUDA_MEMORY_CACHING": "1"  # 减少CUDA显存占用
# })

# # Windows stderr重定向（优化资源释放）
# def redirect_stderr_to_null():
#     STD_ERROR_HANDLE = -12
#     INVALID_HANDLE_VALUE = ctypes.wintypes.HANDLE(-1).value
#     kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    
#     original_stderr = kernel32.GetStdHandle(STD_ERROR_HANDLE)
#     null_handle = kernel32.CreateFileA(
#         b"nul", 0x40000000, 0x00000001, None, 0x00000003, 0x00000080, None
#     )
#     if null_handle != INVALID_HANDLE_VALUE:
#         kernel32.SetStdHandle(STD_ERROR_HANDLE, null_handle)
    
#     # 注册资源释放
#     def cleanup():
#         if null_handle != INVALID_HANDLE_VALUE:
#             kernel32.SetStdHandle(STD_ERROR_HANDLE, original_stderr)
#             kernel32.CloseHandle(null_handle)
    
#     import atexit
#     atexit.register(cleanup)
#     return original_stderr, null_handle, kernel32

# original_stderr, null_handle, kernel32 = redirect_stderr_to_null()

# # ===================== 3. 核心模型类（优化推理效率，保留原有逻辑） =====================
# class HubertSV(nn.Module):
#     """HuBERT-SV声纹特征提取器：优化推理速度，保留注意力加权池化"""
#     def __init__(self, hubert_model: HubertModel):
#         super().__init__()
#         self.hubert = hubert_model
#         self.feature_dim = 768
#         # 预编译前向传播（加速推理）
#         self.forward_jit = None

#     def compile(self):
#         """JIT编译加速推理"""
#         if not self.forward_jit and CONFIG["DEVICE"].type == "cuda":
#             dummy_input = torch.randn(1, CONFIG["CHUNK_SIZE"], device=CONFIG["DEVICE"])
#             self.forward_jit = torch.jit.trace(self.forward, dummy_input)
#             self.forward_jit.eval()

#     @torch.no_grad()
#     def forward(self, input_values: torch.Tensor) -> torch.Tensor:
#         # 启用FP16混合精度（CUDA下）
#         if CONFIG["FP16_ENABLE"]:
#             with torch.autocast(device_type="cuda", dtype=torch.float16):
#                 outputs = self.hubert(input_values=input_values, output_hidden_states=True)
#                 hidden_states = outputs.hidden_states[-1]
#         else:
#             outputs = self.hubert(input_values=input_values, output_hidden_states=True)
#             hidden_states = outputs.hidden_states[-1]
        
#         # 原有注意力加权池化逻辑（保持不变）
#         frame_variance = torch.var(hidden_states, dim=-1, keepdim=True)
#         attention_weights = torch.softmax(frame_variance, dim=1)
#         embedding = torch.sum(hidden_states * attention_weights, dim=1)
#         embedding = torch.nn.functional.normalize(embedding, p=2, dim=-1)
        
#         return embedding.float()  # 确保输出float32，避免精度问题

# # ===================== 4. 声纹库管理器（优化加载和匹配效率） =====================
# class SpeakerGallery:
#     """声纹库管理器：预缓存特征矩阵，优化匹配效率"""
#     def __init__(self):
#         self.feats_matrix = None  # 预缓存的特征矩阵 (N, 768)
#         self.names = []           # 特征对应的说话人名称
#         self.name_groups = None   # 预计算的说话人分组索引
#         self.feature_extractor = None
#         self.speaker_encoder = None
#         self.resampler = None

#     def init_components(self, feature_extractor, speaker_encoder, resampler):
#         """初始化依赖组件"""
#         self.feature_extractor = feature_extractor
#         self.speaker_encoder = speaker_encoder
#         self.resampler = resampler

#     def load_dataset(self):
#         """加载声纹库：优化效率，增加音频有效性校验"""
#         if not os.path.exists(CONFIG["AUDIO_PATH"]):
#             raise ValueError(f"声纹库路径不存在：{CONFIG['AUDIO_PATH']}")

#         feats_list = []
#         names_list = []
#         total = 0
#         invalid_count = 0

#         for speaker_name in os.listdir(CONFIG["AUDIO_PATH"]):
#             speaker_dir = os.path.join(CONFIG["AUDIO_PATH"], speaker_name)
#             if not os.path.isdir(speaker_dir):
#                 continue

#             for audio_name in os.listdir(speaker_dir):
#                 if not audio_name.lower().endswith(".wav"):
#                     continue
                
#                 audio_path = os.path.join(speaker_dir, audio_name)
#                 try:
#                     embedding = self._extract_embedding(audio_path)
#                     # 过滤无效特征（空/全零）
#                     if len(embedding) > 0 and np.linalg.norm(embedding) > 1e-6:
#                         feats_list.append(embedding)
#                         names_list.append(speaker_name)
#                         total += 1
#                     else:
#                         invalid_count += 1
#                 except Exception as e:
#                     print(f"加载音频失败：{audio_path}，错误：{str(e)}")
#                     invalid_count += 1

#         if total == 0:
#             raise ValueError("声纹库无有效数据！请检查AUDIO_PATH下的WAV文件")
        
#         # 预缓存特征矩阵（优化匹配速度）
#         self.feats_matrix = np.array(feats_list, dtype=np.float32)
#         self.names = names_list
#         # 预计算说话人分组索引（避免每次匹配重复计算）
#         self.name_groups = defaultdict(list)
#         for idx, name in enumerate(names_list):
#             self.name_groups[name].append(idx)
        
#         print(f"声纹库加载完成：有效特征{total}个，无效{invalid_count}个，说话人{len(self.name_groups)}个")

#     def _extract_embedding(self, audio_path: str) -> np.ndarray:
#         """内部特征提取：优化音频处理逻辑 + 修复梯度问题"""
#         # 加载音频（优化设备分配）
#         waveform, sr = torchaudio.load(audio_path)
#         waveform = waveform.to(CONFIG["DEVICE"], non_blocking=True)
        
#         # 音频预处理（保留原有逻辑，增加detach修复梯度问题）
#         if waveform.ndim > 1 and waveform.shape[0] > 1:
#             waveform = torch.mean(waveform, dim=0, keepdim=True)
#         if waveform.ndim == 1:
#             waveform = waveform.unsqueeze(0)
        
#         # 校验音频长度（过滤过短音频）
#         audio_duration = waveform.shape[1] / sr
#         if audio_duration < CONFIG["MIN_AUDIO_DURATION"]:
#             return np.array([])
        
#         # 重采样（优化设备一致性）
#         if sr != CONFIG["SAMPLE_RATE"]:
#             waveform = self.resampler(waveform)
        
#         # 处理音频长度（不足补零，超过截断，保持3秒）
#         if waveform.shape[1] < CONFIG["CHUNK_SIZE"]:
#             pad_len = CONFIG["CHUNK_SIZE"] - waveform.shape[1]
#             waveform = torch.nn.functional.pad(waveform, (0, pad_len))
#         else:
#             waveform = waveform[:, :CONFIG["CHUNK_SIZE"]]
        
#         # 核心修复点2：转numpy前先detach()，避免梯度追踪
#         waveform_np = waveform.squeeze(0).detach().cpu().numpy()
#         inputs = self.feature_extractor(
#             waveform_np,
#             sampling_rate=CONFIG["SAMPLE_RATE"],
#             return_tensors="pt",
#             padding=False,  # 已手动处理长度，无需padding
#             truncation=False
#         )
#         input_values = inputs["input_values"].to(CONFIG["DEVICE"], non_blocking=True)
        
#         # 推理（优先使用JIT编译版本）
#         if self.speaker_encoder.forward_jit:
#             embedding = self.speaker_encoder.forward_jit(input_values)
#         else:
#             embedding = self.speaker_encoder(input_values)
        
#         # 归一化（确保数值稳定性）
#         embedding = embedding.squeeze(0).detach().cpu().numpy()  # 核心修复点3：detach()
#         norm = np.linalg.norm(embedding)
#         return embedding / norm if norm > 1e-6 else np.array([])

#     def extract_embedding_from_bytes(self, audio_bytes: bytes) -> np.ndarray:
#         """从bytes提取特征：优化容错性 + 修复梯度问题"""
#         try:
#             audio_io = io.BytesIO(audio_bytes)
#             waveform, sr = torchaudio.load(audio_io)
#             waveform = waveform.to(CONFIG["DEVICE"], non_blocking=True)
            
#             # 音频预处理（和文件版本保持一致）
#             if waveform.ndim > 1 and waveform.shape[0] > 1:
#                 waveform = torch.mean(waveform, dim=0, keepdim=True)
#             if waveform.ndim == 1:
#                 waveform = waveform.unsqueeze(0)
            
#             # 长度校验
#             audio_duration = waveform.shape[1] / sr
#             if audio_duration < CONFIG["MIN_AUDIO_DURATION"]:
#                 return np.array([])
            
#             # 重采样
#             if sr != CONFIG["SAMPLE_RATE"]:
#                 waveform = self.resampler(waveform)
            
#             # 长度处理
#             if waveform.shape[1] < CONFIG["CHUNK_SIZE"]:
#                 pad_len = CONFIG["CHUNK_SIZE"] - waveform.shape[1]
#                 waveform = torch.nn.functional.pad(waveform, (0, pad_len))
#             else:
#                 waveform = waveform[:, :CONFIG["CHUNK_SIZE"]]
            
#             # 核心修复点4：detach()
#             waveform_np = waveform.squeeze(0).detach().cpu().numpy()
#             inputs = self.feature_extractor(
#                 waveform_np,
#                 sampling_rate=CONFIG["SAMPLE_RATE"],
#                 return_tensors="pt",
#                 padding=False,
#                 truncation=False
#             )
#             input_values = inputs["input_values"].to(CONFIG["DEVICE"], non_blocking=True)
            
#             # 推理
#             if self.speaker_encoder.forward_jit:
#                 embedding = self.speaker_encoder.forward_jit(input_values)
#             else:
#                 embedding = self.speaker_encoder(input_values)
            
#             # 归一化（detach修复）
#             embedding = embedding.squeeze(0).detach().cpu().numpy()  # 核心修复点5：detach()
#             norm = np.linalg.norm(embedding)
#             return embedding / norm if norm > 1e-6 else np.array([])
#         except Exception as e:
#             print(f"Bytes特征提取失败：{str(e)}")
#             return np.array([])

#     def match(self, embedding: np.ndarray):
#         """声纹匹配：优化效率和鲁棒性，保留原有逻辑"""
#         # 有效性校验
#         if len(embedding) == 0 or self.feats_matrix is None:
#             return "unknown", 0.0
        
#         # 余弦相似度计算（向量化操作，优化速度）
#         embedding = embedding.reshape(1, -1).astype(np.float32)
#         cos_sim = np.dot(self.feats_matrix, embedding.T).squeeze()
        
#         # 过滤无效相似度（只保留0~1范围）
#         cos_sim = np.clip(cos_sim, CONFIG["VALID_SIM_RANGE"][0], CONFIG["VALID_SIM_RANGE"][1])
        
#         # 按说话人分组计算相似度（改回原逻辑的均值，保持100%兼容）
#         name_sims = {}
#         for name, indices in self.name_groups.items():
#             group_sims = cos_sim[indices]
#             if len(group_sims) > 0:
#                 # 改回原代码的均值，确保100%兼容
#                 name_sims[name] = float(np.mean(group_sims))
#             else:
#                 name_sims[name] = 0.0
        
#         # 找到最优匹配
#         max_name = max(name_sims, key=name_sims.get)
#         max_sim = name_sims[max_name]
        
#         # 阈值判断（保留原有逻辑）
#         return (max_name, max_sim) if max_sim >= CONFIG["MATCH_THRESHOLD"] else ("unknown", max_sim)

# # ===================== 5. HTTP请求处理器（优化并发和响应） =====================
# class MFCRequestHandler(BaseHTTPRequestHandler):
#     """优化后的HTTP处理器：支持并发，优化响应速度"""
#     gallery = None  # 全局声纹库实例
    
#     def log_message(self, format, *args):
#         return  # 屏蔽默认日志
    
#     def do_POST(self):
#         start_time = time.time()
#         # 路径校验
#         if self.path != "/detect_voice":
#             self._send_response(404, "0,unknown,0.0,hubert_sv,")
#             return
        
#         try:
#             # 内容长度校验
#             content_length = int(self.headers.get('Content-Length', 0))
#             if content_length <= 0 or content_length > CONFIG["MAX_AUDIO_SIZE"]:
#                 self._send_response(400, "0,unknown,0.0,hubert_sv,")
#                 return
            
#             # 读取音频数据（非阻塞）
#             audio_data = self.rfile.read(content_length)
            
#             # 特征提取和匹配（带超时控制）
#             def process():
#                 nonlocal result, embedding
#                 embedding = self.gallery.extract_embedding_from_bytes(audio_data)
#                 result = self.gallery.match(embedding)
            
#             result = ("unknown", 0.0)
#             embedding = np.array([])
#             t = threading.Thread(target=process)
#             t.start()
#             t.join(timeout=CONFIG["TIMEOUT_PROCESS"])
            
#             # 构造响应（保持原有格式）
#             is_human = "1" if (result[0] != "unknown" and result[1] >= CONFIG["MATCH_THRESHOLD"]) else "0"
#             speaker = result[0]
#             confidence = round(result[1], 6)  # 保留6位小数，提升精度
#             algorithm_type = "hubert_sv"
#             voice_feature = '|'.join([f"{x:.6f}" for x in embedding]) if len(embedding) > 0 else ""
            
#             response_str = f"{is_human},{speaker},{confidence},{algorithm_type},{voice_feature}"
#             self._send_response(200, response_str)
            
#             # 可选：打印处理耗时（便于调试）
#             # print(f"处理耗时：{time.time() - start_time:.3f}s，说话人：{speaker}，相似度：{confidence}")
            
#         except Exception as e:
#             print(f"请求处理异常：{str(e)}")
#             self._send_response(200, "0,unknown,0.0,hubert_sv,")
    
#     def _send_response(self, status_code, response_str):
#         """统一响应发送逻辑"""
#         self.send_response(status_code)
#         self.send_header('Content-Type', 'text/plain; charset=utf-8')
#         self.send_header('Connection', 'close')  # 关闭连接，避免长连接占用
#         self.end_headers()
#         self.wfile.write(response_str.encode('utf-8'))
#         self.wfile.flush()

# # ===================== 6. 初始化和启动（优化流程） =====================
# def init_model():
#     """初始化模型：增加校验，优化加载"""
#     # 校验模型文件
#     required_files = ["pytorch_model.bin", "config.json", "preprocessor_config.json"]
#     for file in required_files:
#         file_path = os.path.join(CONFIG["LOCAL_MODEL_DIR"], file)
#         assert os.path.exists(file_path), f"模型文件缺失：{file_path}"
    
#     # 加载特征提取器和模型
#     feature_extractor = Wav2Vec2FeatureExtractor.from_pretrained(CONFIG["LOCAL_MODEL_DIR"])
#     hubert_model = HubertModel.from_pretrained(CONFIG["LOCAL_MODEL_DIR"]).to(CONFIG["DEVICE"])
#     hubert_model.eval()
    
#     # 初始化声纹编码器
#     speaker_encoder = HubertSV(hubert_model).to(CONFIG["DEVICE"])
#     speaker_encoder.eval()
    
#     # JIT编译（CUDA下）
#     if CONFIG["DEVICE"].type == "cuda" and not CONFIG["FP16_ENABLE"]:
#         speaker_encoder.compile()
#         print("JIT编译模型完成（关闭FP16避免梯度问题）")
    
#     # 初始化重采样器（优化设备）
#     resampler = torchaudio.transforms.Resample(
#         orig_freq=44100,
#         new_freq=CONFIG["SAMPLE_RATE"],
#         dtype=torch.float32  # 固定精度，避免转换问题
#     ).to(CONFIG["DEVICE"])
    
#     return feature_extractor, speaker_encoder, resampler

# def start_server():
#     """启动HTTP服务：改用多线程服务器"""
#     # 初始化模型
#     feature_extractor, speaker_encoder, resampler = init_model()
    
#     # 初始化声纹库
#     gallery = SpeakerGallery()
#     gallery.init_components(feature_extractor, speaker_encoder, resampler)
#     gallery.load_dataset()
    
#     # 绑定声纹库到HTTP处理器
#     MFCRequestHandler.gallery = gallery
    
#     # 启动多线程HTTP服务器（支持并发请求）
#     server = ThreadingHTTPServer((CONFIG["HTTP_HOST"], CONFIG["HTTP_PORT"]), MFCRequestHandler)
#     # 设置服务器超时（避免空闲连接占用）
#     server.timeout = 10
#     server.request_queue_size = 100  # 增大请求队列
    
#     print(f"HTTP服务启动成功：http://{CONFIG['HTTP_HOST']}:{CONFIG['HTTP_PORT']}")
#     print(f"设备：{CONFIG['DEVICE']}，FP16加速：{CONFIG['FP16_ENABLE']}")
#     print(f"匹配阈值：{CONFIG['MATCH_THRESHOLD']}，声纹库说话人数量：{len(gallery.name_groups)}")
    
#     try:
#         server.serve_forever()
#     except KeyboardInterrupt:
#         print("\n服务正在关闭...")
#         server.server_close()
#         sys.exit(0)

# if __name__ == "__main__":
#     # 恢复stderr（保留原有逻辑）
#     kernel32.SetStdHandle(-12, original_stderr)
#     kernel32.CloseHandle(null_handle)
    
#     # 启动服务
#     start_server()