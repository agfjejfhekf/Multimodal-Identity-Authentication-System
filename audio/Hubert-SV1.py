import os
import sys
import warnings
import ctypes
import ctypes.wintypes
import numpy as np
import sounddevice as sd
import torchaudio
import torch
import torch.nn as nn
import time
from typing import List, Dict, Tuple
import soundfile as sf
# 替换为兼容的特征提取器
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

# ===================== 2. 核心配置（恢复余弦相似度策略） =====================
AUDIO_PATH = r"C:\\Users\luhao\\Desktop\\DataOnMfc\\SoundSource"
# 余弦相似度阈值（声纹识别合理值：0.7）
MATCH_THRESHOLD = 0.7
SAMPLE_RATE = 16000
CHUNK_DURATION = 3
CHUNK_SIZE = SAMPLE_RATE * CHUNK_DURATION
DEVICE = torch.device("cuda" if torch.cuda.is_available() else "cpu")

# HuBERT-SV本地模型目录
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\hubert_sv_pretrain"
# 校验模型文件
required_files = [
    "pytorch_model.bin",       
    "config.json",             
    "preprocessor_config.json"
]
for file in required_files:
    file_path = os.path.join(LOCAL_MODEL_DIR, file)
    assert os.path.exists(file_path), f"本地HuBERT模型文件缺失：{file_path}"
print(f"✅ 本地HuBERT-SV模型文件校验通过（路径：{LOCAL_MODEL_DIR}）")

# ===================== 3. HuBERT-SV核心模块（保留注意力加权，简化缩放） =====================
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
        
        # 注意力加权池化（简化：直接基于帧方差计算权重，无温度系数）
        frame_variance = torch.var(hidden_states, dim=-1, keepdim=True)  # [1, seq_len, 1]
        attention_weights = torch.softmax(frame_variance, dim=1)  # 简化缩放
        embedding = torch.sum(hidden_states * attention_weights, dim=1)  # [1, 768]
        # L2归一化（保证余弦相似度计算准确）
        embedding = torch.nn.functional.normalize(embedding, p=2, dim=-1)
        
        return embedding

# ===================== 4. 模型初始化 =====================
feature_extractor = Wav2Vec2FeatureExtractor.from_pretrained(LOCAL_MODEL_DIR)
hubert_model = HubertModel.from_pretrained(LOCAL_MODEL_DIR).to(DEVICE)
hubert_model.eval()
speaker_encoder = HubertSV(hubert_model).to(DEVICE)
speaker_encoder.eval()

# 重采样器
resampler = torchaudio.transforms.Resample(
    orig_freq=44100,
    new_freq=SAMPLE_RATE
).to(DEVICE)

# 恢复stderr
kernel32.SetStdHandle(-12, original_stderr)
kernel32.CloseHandle(null_handle)

print(f"✅ 本地HuBERT-SV模型加载完成（设备：{DEVICE}）")
print(f"📚 匹配策略：纯余弦相似度 + 注意力加权特征提取")

# ===================== 5. 特征提取（逻辑不变） =====================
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

# ===================== 6. 加载声纹库（移除协方差矩阵计算） =====================
def load_speaker_dataset() -> Tuple[List[np.ndarray], List[str]]:
    speaker_feats, speaker_names = [], []
    total = 0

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
            except Exception as e:
                print(f"⚠️  跳过无效音频 {audio_path}：{str(e)}")

    if total == 0:
        raise ValueError("声纹库无有效数据！请检查AUDIO_PATH下的文件结构")
    
    print(f"\n📌 声纹库加载完成：共{total}条录音 | {len(set(speaker_names))}个已注册用户")
    print(f"🔧 声纹特征维度：768维（HuBERT注意力加权）")
    return speaker_feats, speaker_names

# ===================== 7. 声纹匹配（恢复纯余弦相似度策略） =====================
def match_speaker(embedding, gallery_feats, gallery_names):
    if not gallery_feats:
        return "unknown", 0.0
    
    # 转换为numpy数组
    gallery_feats_np = np.array(gallery_feats)
    embedding_np = embedding.reshape(1, -1)
    
    # 核心：计算纯余弦相似度（点积，因为特征已L2归一化）
    cos_sim = np.dot(gallery_feats_np, embedding_np.T).squeeze()  # 范围[-1,1]
    
    # 按用户分组计算平均相似度
    unique_names = list(set(gallery_names))
    avg_sims = {}
    for name in unique_names:
        # 提取该用户所有音频的相似度
        name_sims = cos_sim[np.array(gallery_names) == name]
        avg_sims[name] = float(np.mean(name_sims)) if len(name_sims) > 0 else 0.0
    
    # 找到最高平均相似度的用户
    max_name = max(avg_sims, key=avg_sims.get)
    max_sim = avg_sims[max_name]
    
    # 对比阈值判断是否匹配
    return (max_name, max_sim) if max_sim >= MATCH_THRESHOLD else ("unknown", max_sim)

# ===================== 8. 单文件识别（逻辑不变） =====================
def single_file_recognition(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    print(r"\n📌 请输入待识别WAV文件的完整路径（示例：C:\Users\luhao\Desktop\test.wav）")
    test_audio_path = input("文件路径：").strip()
    
    if not os.path.exists(test_audio_path):
        print(f"❌ 错误：文件不存在！路径：{test_audio_path}")
        return "unknown", 0.0
    if not test_audio_path.lower().endswith(".wav"):
        print(f"❌ 错误：仅支持WAV格式文件！路径：{test_audio_path}")
        return "unknown", 0.0
    
    print(f"\n🔍 开始识别单个文件：{test_audio_path}")
    try:
        test_embedding = extract_speaker_embedding(test_audio_path)
        print(f"🔧 待识别特征维度：{test_embedding.shape}（HuBERT 768维注意力加权）")
        print(f"🔧 声纹库特征维度：{np.array(gallery_feats).shape}")
        
        matched_name, max_sim = match_speaker(test_embedding, gallery_feats, gallery_names)
        
        print("\n" + "="*50)
        print(f"📝 识别结果：{matched_name}")
        print(f"📊 余弦相似度：{max_sim:.4f}（阈值：{MATCH_THRESHOLD}）")
        print(f"🔑 匹配策略：纯余弦相似度 + HuBERT注意力加权特征")
        print("="*50 + "\n")
        
        return matched_name, max_sim
    except Exception as e:
        print(f"\n❌ 识别失败：{str(e)}")
        import traceback
        traceback.print_exc()
        return "unknown", 0.0

# ===================== 9. 实时识别（逻辑不变） =====================
def realtime_mic_recognition(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    print(f"\n🎙️ 实时声纹识别启动（按Ctrl+C退出）| 识别时长：{CHUNK_DURATION}秒/次")
    print(f"📌 余弦相似度阈值：{MATCH_THRESHOLD} | 采样率：{SAMPLE_RATE}Hz")
    print(f"🔑 匹配策略：纯余弦相似度 + HuBERT注意力加权特征")
    
    stream = sd.InputStream(
        samplerate=SAMPLE_RATE,
        channels=1,
        dtype="float32",
        blocksize=CHUNK_SIZE
    )
    
    stream.start()
    try:
        while True:
            audio_data, overflowed = stream.read(CHUNK_SIZE)
            if overflowed:
                print("⚠️  音频缓冲区溢出，跳过本次识别")
                continue
            
            temp_file = "temp_realtime.wav"
            sf.write(temp_file, audio_data, SAMPLE_RATE)
            
            temp_embedding = extract_speaker_embedding(temp_file)
            matched_name, max_sim = match_speaker(temp_embedding, gallery_feats, gallery_names)
            
            print(f"\r📊 识别结果：{matched_name} | 余弦相似度：{max_sim:.4f}", end="")
            
            if os.path.exists(temp_file):
                os.remove(temp_file)
    except KeyboardInterrupt:
        stream.stop()
        print("\n\n🛑 实时识别已停止")

# ===================== 主程序 =====================
if __name__ == "__main__":
    try:
        gallery_feats, gallery_names = load_speaker_dataset()
        
        print("\n===== HuBERT-SV 声纹识别（纯余弦相似度） =====")
        print("1. 实时麦克风识别")
        print("2. 单个文件识别（手动输入路径）")
        choice = input("\n请输入功能编号（1/2）：").strip()
        
        if choice == "1":
            realtime_mic_recognition(gallery_feats, gallery_names)
        elif choice == "2":
            single_file_recognition(gallery_feats, gallery_names)
        else:
            print(f"❌ 无效输入！请输入1或2")
    except Exception as e:
        print(f"\n❌ 程序异常：{str(e)}")
        import traceback
        traceback.print_exc()