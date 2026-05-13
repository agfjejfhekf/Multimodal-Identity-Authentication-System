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
# 声纹库根目录
AUDIO_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource"
# 识别阈值
MATCH_THRESHOLD = 0.80
# 采样率/时长配置
SAMPLE_RATE = 16000
CHUNK_DURATION = 3
CHUNK_SIZE = SAMPLE_RATE * CHUNK_DURATION
DEVICE = torch.device("cuda" if torch.cuda.is_available() else "cpu")

# 校验模型文件
required_files = [
    "embedding_model.ckpt", 
    "mean_var_norm_emb.ckpt"
]
LOCAL_MODEL_DIR = r"D:\\2023212000luhao\\2023212000_My_Receive2\\ModelSource\\ecapa_tdnn_pretrain\\spkrec-ecapa-voxceleb"
for file in required_files:
    file_path = os.path.join(LOCAL_MODEL_DIR, file)
    assert os.path.exists(file_path), f"本地模型文件缺失：{file_path}"
print(f"✅ 本地模型文件校验通过（路径：{LOCAL_MODEL_DIR}）")

# ===================== 3. 核心模块实现 =====================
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
    fbank = fbank.transpose(1, 2)
    return fbank

from speechbrain.lobes.models.ECAPA_TDNN import ECAPA_TDNN

# ===================== 4. 模型初始化 =====================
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

# 加载ECAPA-TDNN参数
embedding_ckpt = torch.load(
    os.path.join(LOCAL_MODEL_DIR, "embedding_model.ckpt"),
    map_location=DEVICE
)
if "module." in list(embedding_ckpt.keys())[0]:
    embedding_ckpt = {k.replace("module.", ""): v for k, v in embedding_ckpt.items()}
embedding_model.load_state_dict(embedding_ckpt)
embedding_model.eval()

# 加载归一化层参数
mean_var_norm = MeanVarNorm(norm_vars=True, eps=1e-6).to(DEVICE)
norm_ckpt = torch.load(
    os.path.join(LOCAL_MODEL_DIR, "mean_var_norm_emb.ckpt"),
    map_location=DEVICE
)
norm_ckpt = {
    "mean": norm_ckpt.get("mean", norm_ckpt.get("running_mean", torch.zeros(80))),
    "var": norm_ckpt.get("var", norm_ckpt.get("running_var", torch.ones(80)))
}
mean_var_norm.load_state_dict(norm_ckpt, strict=False)
mean_var_norm.eval()

# 重采样器
resampler = torchaudio.transforms.Resample(
    orig_freq=44100,
    new_freq=SAMPLE_RATE
).to(DEVICE)

# 恢复stderr
kernel32.SetStdHandle(-12, original_stderr)
kernel32.CloseHandle(null_handle)

print(f"✅ 本地ECAPA-TDNN模型加载完成（设备：{DEVICE}）")
print(f"📚 纯torchaudio实现Fbank | 模型：ECAPA-TDNN (Interspeech 2020)")

# ===================== 5. 特征提取（核心修正：处理声道+维度） =====================
@torch.no_grad()
def extract_speaker_embedding(audio_path: str) -> np.ndarray:
    # 1. 加载音频
    waveform, sr = torchaudio.load(audio_path)
    waveform = waveform.to(DEVICE)
    
    # ========== 核心修正1：双声道转单声道 ==========
    if waveform.ndim > 1 and waveform.shape[0] > 1:
        # 多声道转单声道（取所有声道的均值）
        waveform = torch.mean(waveform, dim=0, keepdim=True)
    # 确保是 [1, time] 形状（batch=1，单声道）
    if waveform.ndim == 1:
        waveform = waveform.unsqueeze(0)
    
    # 2. 重采样
    if sr != SAMPLE_RATE:
        waveform = resampler(waveform)
    
    # 3. 提取Fbank特征
    feats = extract_fbank_torchaudio(waveform, sample_rate=SAMPLE_RATE)
    
    # 4. 归一化
    feats = mean_var_norm(feats)
    
    # 5. 提取声纹特征
    embedding = embedding_model(feats)
    
    # ========== 核心修正2：确保特征是192维（扁平化） ==========
    # 展平为1维数组（避免多维度）
    embedding = embedding.flatten()
    embedding = embedding.cpu().numpy()
    
    # 6. 特征归一化
    norm = np.linalg.norm(embedding)
    return embedding / norm if norm != 0 else embedding

# ===================== 6. 加载声纹库 =====================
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
    return speaker_feats, speaker_names

# ===================== 7. 声纹匹配（核心修正：余弦相似度计算） =====================
def match_speaker(embedding, gallery_feats, gallery_names):
    if not gallery_feats:
        return "unknown", 0.0
    
    gallery_feats_np = np.array(gallery_feats)
    embedding_np = embedding.reshape(1, -1)
    similarities = np.dot(gallery_feats_np, embedding_np.T).squeeze()
    
    # 按用户名分组计算平均相似度
    unique_names = list(set(gallery_names))
    avg_sims = {}
    for name in unique_names:
        # 提取该用户的所有相似度
        name_sims = similarities[np.array(gallery_names) == name]
        avg_sims[name] = float(np.mean(name_sims))  # 平均相似度
    
    # 取平均相似度最高的用户
    max_name = max(avg_sims, key=avg_sims.get)
    max_sim = avg_sims[max_name]
    
    return (max_name, max_sim) if max_sim >= MATCH_THRESHOLD else ("unknown", max_sim)

# ===================== 8. 单文件识别（修正Unicode转义错误） =====================
def single_file_recognition(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    # 核心修正：加r前缀，将字符串改为原始字符串，避免\U转义错误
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
        # 打印特征维度，方便调试
        print(f"🔧 待识别特征维度：{test_embedding.shape}")
        print(f"🔧 声纹库特征维度：{np.array(gallery_feats).shape}")
        
        matched_name, max_sim = match_speaker(test_embedding, gallery_feats, gallery_names)
        
        print("\n" + "="*50)
        print(f"📝 识别结果：{matched_name}")
        print(f"📊 平均相似度：{max_sim:.4f}（阈值：{MATCH_THRESHOLD}）")
        print("="*50 + "\n")
        
        return matched_name, max_sim
    except Exception as e:
        print(f"\n❌ 识别失败：{str(e)}")
        import traceback
        traceback.print_exc()
        return "unknown", 0.0

# ===================== 9. 实时识别 =====================
def realtime_mic_recognition(gallery_feats: List[np.ndarray], gallery_names: List[str]):
    print(f"\n🎙️ 实时声纹识别启动（按Ctrl+C退出）| 识别时长：{CHUNK_DURATION}秒/次")
    print(f"📌 识别阈值：{MATCH_THRESHOLD} | 采样率：{SAMPLE_RATE}Hz")
    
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
            
            print(f"\r📊 识别结果：{matched_name} | 相似度：{max_sim:.4f}", end="")
            
            if os.path.exists(temp_file):
                os.remove(temp_file)
    except KeyboardInterrupt:
        stream.stop()
        print("\n\n🛑 实时识别已停止")

# ===================== 主程序 =====================
if __name__ == "__main__":
    try:
        gallery_feats, gallery_names = load_speaker_dataset()
        
        print("\n===== 声纹识别功能选择 =====")
        print("1. 实时麦克风识别")
        print("2. 单个文件识别（手动输入路径）")
        choice = input("\n请输入功能编号（1/2）：").strip()
        
        if choice == "1":
            realtime_mic_recognition(gallery_feats, gallery_names)
        elif choice == "2":
            single_file_recognition(gallery_feats, gallery_names)
        else:
            print("❌ 无效输入！请输入1或2")
    except Exception as e:
        print(f"\n❌ 程序异常：{str(e)}")
        import traceback
        traceback.print_exc()   