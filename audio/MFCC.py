import os
import warnings
import numpy as np
import soundfile as sf
import sounddevice as sd
from scipy.fftpack import dct
from typing import List, Tuple

warnings.filterwarnings("ignore")

# 基础配置
AUDIO_PATH = r"C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource"
MATCH_THRESHOLD = 0.65
SAMPLE_RATE = 16000
CHUNK_DURATION = 3
CHUNK_SIZE = SAMPLE_RATE * CHUNK_DURATION
N_MFCC = 13
N_FFT = 512
HOP_LENGTH = 160

# 纯Numpy实现MFCC（无任何额外依赖）
def compute_mfcc(audio_data: np.ndarray, sr: int) -> np.ndarray:
    """
    手动实现MFCC计算：预加重→分帧→加窗→FFT→梅尔滤波→对数功率→DCT
    完全不依赖Librosa/numba/soxr/msgpack等库
    """
    # 1. 预加重（高频补偿）
    pre_emphasis = 0.97
    audio = np.append(audio_data[0], audio_data[1:] - pre_emphasis * audio_data[:-1])

    # 2. 分帧
    frame_length = int(N_FFT * sr / 1000) if sr != SAMPLE_RATE else N_FFT
    hop_length = int(HOP_LENGTH * sr / 1000) if sr != SAMPLE_RATE else HOP_LENGTH
    frames = []
    for i in range(0, len(audio) - frame_length + 1, hop_length):
        frames.append(audio[i:i+frame_length])
    frames = np.array(frames)

    # 3. 汉明窗
    frames *= np.hamming(frame_length)

    # 4. FFT + 功率谱
    mag_frames = np.absolute(np.fft.rfft(frames, N_FFT))
    pow_frames = ((1.0 / N_FFT) * ((mag_frames) ** 2))

    # 5. 梅尔滤波器组
    nfilt = 40
    low_freq_mel = 0
    high_freq_mel = 2595 * np.log10(1 + (sr / 2) / 700)
    mel_points = np.linspace(low_freq_mel, high_freq_mel, nfilt + 2)
    hz_points = 700 * (10**(mel_points / 2595) - 1)
    bin = np.floor((N_FFT + 1) * hz_points / sr)

    fbank = np.zeros((nfilt, int(np.floor(N_FFT / 2 + 1))))
    for m in range(1, nfilt + 1):
        f_m_minus = int(bin[m - 1])
        f_m = int(bin[m])
        f_m_plus = int(bin[m + 1])

        for k in range(f_m_minus, f_m):
            fbank[m - 1, k] = (k - bin[m - 1]) / (bin[m] - bin[m - 1])
        for k in range(f_m, f_m_plus):
            fbank[m - 1, k] = (bin[m + 1] - k) / (bin[m + 1] - bin[m])
    filter_banks = np.dot(pow_frames, fbank.T)
    filter_banks = np.where(filter_banks == 0, np.finfo(float).eps, filter_banks)
    filter_banks = 20 * np.log10(filter_banks)

    # 6. DCT提取MFCC
    mfcc = dct(filter_banks, type=2, axis=1, norm='ortho')[:, 1:N_MFCC+1]
    return mfcc

def extract_speaker_feature(audio_path: str) -> np.ndarray:
    """纯soundfile读取音频 + 手动MFCC，无任何额外依赖"""
    try:
        # 1. 读取音频（soundfile原生支持WAV，无依赖）
        audio_data, sr = sf.read(audio_path, dtype='float32')
        # 2. 转单声道
        if len(audio_data.shape) > 1:
            audio_data = np.mean(audio_data, axis=1)
        # 3. 重采样（纯Numpy插值）
        if sr != SAMPLE_RATE:
            duration = len(audio_data) / sr
            new_length = int(SAMPLE_RATE * duration)
            time_old = np.linspace(0, duration, len(audio_data))
            time_new = np.linspace(0, duration, new_length)
            audio_data = np.interp(time_new, time_old, audio_data)
        # 4. 计算MFCC + 均值归一化
        mfcc = compute_mfcc(audio_data, SAMPLE_RATE)
        mfcc_mean = np.mean(mfcc, axis=0)
        norm = np.linalg.norm(mfcc_mean)
        return mfcc_mean / norm if norm != 0 else mfcc_mean
    except Exception as e:
        raise e

def load_speaker_database() -> Tuple[List[np.ndarray], List[str]]:
    speaker_features, speaker_names = [], []
    total_valid = 0
    for speaker_name in os.listdir(AUDIO_PATH):
        speaker_dir = os.path.join(AUDIO_PATH, speaker_name)
        if not os.path.isdir(speaker_dir):
            continue
        for audio_file in os.listdir(speaker_dir):
            if not audio_file.lower().endswith(".wav"):
                continue
            audio_path = os.path.join(speaker_dir, audio_file)
            try:
                feat = extract_speaker_feature(audio_path)
                speaker_features.append(feat)
                speaker_names.append(speaker_name)
                total_valid += 1
            except Exception as e:
                print(f"⚠️  跳过无效音频 {audio_path}：{str(e)}")
    if total_valid == 0:
        raise ValueError(f"❌ 声纹库无有效WAV文件！路径：{AUDIO_PATH}")
    print(f"✅ 声纹库加载完成：共{total_valid}条音频 | {len(set(speaker_names))}个用户")
    return speaker_features, speaker_names

def match_speaker(test_feature, gallery_features, gallery_names):
    if not gallery_features:
        return "unknown", 0.0
    gallery_feats_np = np.array(gallery_features)
    similarities = np.dot(gallery_feats_np, test_feature) / (
        np.linalg.norm(gallery_feats_np, axis=1) * np.linalg.norm(test_feature) + 1e-8
    )
    avg_sims = {}
    for name in set(gallery_names):
        name_indices = [i for i, n in enumerate(gallery_names) if n == name]
        avg_sims[name] = float(np.mean(similarities[name_indices]))
    max_name = max(avg_sims, key=avg_sims.get)
    max_sim = avg_sims[max_name]
    return (max_name, max_sim) if max_sim >= MATCH_THRESHOLD else ("unknown", max_sim)

def single_file_recognition(gallery_feats, gallery_names):
    print("\n📌 单文件声纹识别")
    test_path = input("请输入WAV文件路径：").strip()
    if not os.path.exists(test_path) or not test_path.lower().endswith(".wav"):
        print("❌ 无效路径/格式！")
        return
    try:
        test_feat = extract_speaker_feature(test_path)
        matched_name, sim = match_speaker(test_feat, gallery_feats, gallery_names)
        print("\n" + "="*40)
        print(f"识别结果：{matched_name}")
        print(f"相似度：{sim:.4f}（阈值：{MATCH_THRESHOLD}）")
        print("="*40)
    except Exception as e:
        print(f"❌ 识别失败：{str(e)}")

def realtime_mic_recognition(gallery_feats, gallery_names):
    print(f"\n🎙️ 实时识别启动（{CHUNK_DURATION}秒/次，Ctrl+C退出）")
    stream = sd.InputStream(samplerate=SAMPLE_RATE, channels=1, dtype="float32")
    stream.start()
    try:
        while True:
            audio_data, overflow = stream.read(CHUNK_SIZE)
            if overflow:
                print("⚠️  缓冲区溢出，跳过")
                continue
            sf.write("temp_mic.wav", audio_data, SAMPLE_RATE)
            test_feat = extract_speaker_feature("temp_mic.wav")
            matched_name, sim = match_speaker(test_feat, gallery_feats, gallery_names)
            print(f"\r📊 识别结果：{matched_name} | 相似度：{sim:.4f}", end="")
            if os.path.exists("temp_mic.wav"):
                os.remove("temp_mic.wav")
    except KeyboardInterrupt:
        stream.stop()
        print("\n🛑 实时识别停止")
    except Exception as e:
        stream.stop()
        print(f"\n❌ 异常：{str(e)}")

if __name__ == "__main__":
    try:
        gallery_feats, gallery_names = load_speaker_database()
        print("\n===== 功能选择 =====")
        print("1. 实时麦克风识别")
        print("2. 单个文件识别")
        choice = input("\n输入编号（1/2）：").strip()
        if choice == "1":
            realtime_mic_recognition(gallery_feats, gallery_names)
        elif choice == "2":
            single_file_recognition(gallery_feats, gallery_names)
        else:
            print("❌ 无效输入！")
    except Exception as e:
        print(f"\n❌ 程序异常：{str(e)}")