import os  
import sys
import warnings
import numpy as np
import torchaudio
import torch
import torch.nn as nn
import io
from http.server import BaseHTTPRequestHandler, HTTPServer
import threading

# ===================== 1. 基础配置（适配MFC） =====================
warnings.filterwarnings("ignore")
os.environ["CUDA_MODULE_LOADING"] = "LAZY"
os.environ["TORCH_CUDNN_V8_API_ENABLED"] = "1"
os.environ["HF_HUB_DISABLE_DOWNLOAD"] = "1"

AUDIO_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource"
MATCH_THRESHOLD = 0.75
SAMPLE_RATE = 16000
DEVICE = torch.device("cuda" if torch.cuda.is_available() else "cpu")

LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\ecapa_tdnn_pretrain\\spkrec-ecapa-voxceleb"
required_files = ["embedding_model.ckpt", "mean_var_norm_emb.ckpt"]

HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8002
MAX_AUDIO_SIZE = 3 * 1024 * 1024  
TIMEOUT_PROCESS = 5.0  

g_gallery_feats = []
g_gallery_names = []

# ===================== 2. 核心模块 =====================
class MeanVarNorm(nn.Module):
    def __init__(self, norm_vars=True, eps=1e-6):
        super().__init__()
        self.norm_vars = norm_vars
        self.eps = eps
        self.mean = nn.Parameter(torch.zeros(80), requires_grad=False)
        self.var = nn.Parameter(torch.ones(80), requires_grad=False)
    
    def forward(self, x, lengths=None):
        mean = self.mean.to(x.device)
        var = self.var.to(x.device)
        x = (x - mean) / torch.sqrt(var + self.eps)
        return x

def extract_fbank_torchaudio(waveform: torch.Tensor, sample_rate: int = 16000, n_mels: int = 80) -> torch.Tensor:
    fbank_transform = torchaudio.transforms.MelSpectrogram(
        sample_rate=sample_rate,
        n_fft=512,
        hop_length=160,
        win_length=400,
        window_fn=torch.hamming_window,
        n_mels=n_mels,
        mel_scale="htk",
        norm="slaney",
        center=False
    ).to(waveform.device)
    mel_spec = fbank_transform(waveform)
    fbank = torchaudio.transforms.AmplitudeToDB(top_db=80)(mel_spec)
    return fbank.transpose(1, 2)

from speechbrain.lobes.models.ECAPA_TDNN import ECAPA_TDNN

# ===================== 3. 模型初始化 =====================
def init_model():
    for file in required_files:
        file_path = os.path.join(LOCAL_MODEL_DIR, file)
        if not os.path.exists(file_path):
            return None, None, None
    
    embedding_model = ECAPA_TDNN(
        input_size=80,
        channels=[1024, 1024, 1024, 1024, 3072],
        kernel_sizes=[5, 3, 3, 3, 1],
        dilations=[1, 2, 3, 4, 1],
        attention_channels=128,
        res2net_scale=8,
        se_channels=128,
        global_context=True,
    ).to(DEVICE)

    embedding_ckpt = torch.load(os.path.join(LOCAL_MODEL_DIR, "embedding_model.ckpt"), map_location=DEVICE)
    if "module." in list(embedding_ckpt.keys())[0]:
        embedding_ckpt = {k.replace("module.", ""): v for k, v in embedding_ckpt.items()}
    embedding_model.load_state_dict(embedding_ckpt)
    embedding_model.eval()

    mean_var_norm = MeanVarNorm(norm_vars=True, eps=1e-6).to(DEVICE)
    norm_ckpt = torch.load(os.path.join(LOCAL_MODEL_DIR, "mean_var_norm_emb.ckpt"), map_location=DEVICE)
    norm_ckpt = {
        "mean": norm_ckpt.get("mean", norm_ckpt.get("running_mean", torch.zeros(80))),
        "var": norm_ckpt.get("var", norm_ckpt.get("running_var", torch.ones(80)))
    }
    mean_var_norm.load_state_dict(norm_ckpt, strict=False)
    mean_var_norm.eval()
    
    return embedding_model, mean_var_norm, None

# 初始化模型（全局生效）
embedding_model, mean_var_norm, _ = init_model()

# ===================== 4. 特征提取 =====================
@torch.no_grad()
def extract_speaker_embedding(audio_path: str) -> np.ndarray:
    if not embedding_model:
        return np.array([])
    waveform, sr = torchaudio.load(audio_path)
    waveform = waveform.to(DEVICE)
    
    if waveform.ndim > 1 and waveform.shape[0] > 1:
        waveform = torch.mean(waveform, dim=0, keepdim=True)
    if waveform.ndim == 1:
        waveform = waveform.unsqueeze(0)
    
    if sr != SAMPLE_RATE:
        resampler = torchaudio.transforms.Resample(orig_freq=sr, new_freq=SAMPLE_RATE).to(DEVICE)
        waveform = resampler(waveform)
    
    feats = extract_fbank_torchaudio(waveform, sample_rate=SAMPLE_RATE)
    feats = mean_var_norm(feats)
    embedding = embedding_model(feats).flatten().cpu().numpy()
    
    norm = np.linalg.norm(embedding)
    return embedding / norm if norm != 0 else embedding

@torch.no_grad()
def extract_speaker_embedding_from_bytes(audio_bytes: bytes) -> np.ndarray:
    if not embedding_model:
        return np.array([])
    try:
        audio_io = io.BytesIO(audio_bytes)
        waveform, sr = torchaudio.load(audio_io)
        waveform = waveform.to(DEVICE)
        
        if waveform.ndim > 1 and waveform.shape[0] > 1:
            waveform = torch.mean(waveform, dim=0, keepdim=True)
        if waveform.ndim == 1:
            waveform = waveform.unsqueeze(0)
            
        if sr != SAMPLE_RATE:
            resampler = torchaudio.transforms.Resample(orig_freq=sr, new_freq=SAMPLE_RATE).to(DEVICE)
            waveform = resampler(waveform)
        
        feats = extract_fbank_torchaudio(waveform, sample_rate=SAMPLE_RATE)
        feats = mean_var_norm(feats)
        embedding = embedding_model(feats).flatten().cpu().numpy()
        
        norm = np.linalg.norm(embedding)
        return embedding / norm if norm != 0 else embedding
    except Exception:
        return np.array([])

# ===================== 5. 加载声纹库 =====================
def load_speaker_dataset():
    global g_gallery_feats, g_gallery_names
    speaker_feats, speaker_names = [], []
    total = 0

    if not os.path.exists(AUDIO_PATH):
        g_gallery_feats = []
        g_gallery_names = []
        return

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
                speaker_feats.append(embedding)
                speaker_names.append(speaker_name)
                total += 1
            except Exception:
                continue

    if total == 0:
        g_gallery_feats = []
        g_gallery_names = []
        return
    g_gallery_feats = speaker_feats
    g_gallery_names = speaker_names

# ===================== 6. 声纹匹配 =====================
def match_speaker(embedding):
    if len(embedding) == 0 or len(g_gallery_feats) == 0:
        return "unknown", 0.0
    
    gallery_feats_np = np.array(g_gallery_feats)
    embedding_np = embedding.reshape(1, -1)
    similarities = np.dot(gallery_feats_np, embedding_np.T).squeeze()
    
    unique_names = list(set(g_gallery_names))
    avg_sims = {}
    for name in unique_names:
        name_sims = similarities[np.array(g_gallery_names) == name]
        # 将 np.mean 改为 np.median（中位数）
        avg_sims[name] = float(np.median(name_sims))
    
    max_name = max(avg_sims, key=avg_sims.get)
    max_sim = avg_sims[max_name]
    return (max_name, round(max_sim, 4)) if max_sim >= MATCH_THRESHOLD else ("unknown", round(max_sim, 4))

# ===================== 7. HTTP服务处理器 =====================
class MFCRequestHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return
    
    def do_POST(self):
        if self.path != "/detect_voice":
            self.send_response(404)
            self.end_headers()
            return
        
        content_length = int(self.headers.get('Content-Length', 0))
        if content_length <= 0 or content_length > MAX_AUDIO_SIZE:
            self.send_response(400)
            self.end_headers()
            return
        
        audio_data = self.rfile.read(content_length)
        result = ["unknown", 0.0]
        embedding = np.array([])  # 保存特征向量
        
        def process():
            nonlocal result, embedding
            embedding = extract_speaker_embedding_from_bytes(audio_data)  # 提取特征向量
            result = list(match_speaker(embedding))
        
        t = threading.Thread(target=process)
        t.start()
        t.join(timeout=TIMEOUT_PROCESS)
        
        # 构造MFC所需字段
        is_human = "1" if (result[0] != "unknown" and result[1] >= MATCH_THRESHOLD) else "0"
        speaker = result[0]
        confidence = result[1]
        algorithm_type = "ecapa_tdnn"
        # 特征向量转逗号分隔字符串（保留6位小数，空则返回空字符串）
        if len(embedding) > 0:
            voice_feature = '|'.join([f"{x:.6f}" for x in embedding])
        else:
            voice_feature = ""
        
        # 响应格式：is_human,speaker,confidence,algorithm_type,voice_feature
        response_str = f"{is_human},{speaker},{confidence},{algorithm_type},{voice_feature}"
        
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        self.wfile.write(response_str.encode('utf-8'))

# ===================== 8. 启动HTTP服务 =====================
def start_http_server():
    server = HTTPServer((HTTP_HOST, HTTP_PORT), MFCRequestHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        server.server_close()

# ===================== 程序启动 =====================
if __name__ == "__main__":
    load_speaker_dataset()
    start_http_server()          