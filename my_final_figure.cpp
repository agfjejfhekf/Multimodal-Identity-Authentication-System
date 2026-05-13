#include "pch.h"
#include "2023212000CLIENTDlg.h"
using namespace std;
using namespace cv;

float CMy2023212000CLIENTDlg::NormalizeFaceConfidence(float conf, FaceAlgorithm algo)
{
    float normConf = 0.0f;
    if (algo == FaceAlgorithm::LBPH)
    {
        // LBPH置信度：越小匹配度越高（范围0-10）→ 归一化为 0-1（10 - conf）/10
        conf = std::clamp(conf, 0.0f, 10.0f); // 限制范围
        normConf = (10.0f - conf/3.0) / 10.0f;
    }
    else if (algo == FaceAlgorithm::ArcFace)
    {
        // ArcFace置信度：越大匹配度越高（范围0-1）→ 直接使用
        normConf = std::clamp(conf, 0.0f, 1.0f);
    }
    return normConf;
}

float CMy2023212000CLIENTDlg::NormalizeVoiceConfidence(float conf, VoiceAlgorithm algo)
{
    // ECAPA-TDNN/Hubert-SV置信度均为 0-1 正向值，直接限制范围即可
    float normConf = std::clamp(conf, 0.0f, 1.0f);
    return normConf;
}

std::pair<CString, float> CMy2023212000CLIENTDlg::CalculateFusionResult()
{
    // 默认结果：unknown + 0置信度（仅当人脸为unknown时生效）
    CString fusionName = _T("unknown");
    float fusionConf = 0.0f;

    // ========== 1. 获取当前选中的算法 ==========
    FaceAlgorithm curFaceAlgo = m_selectedAlgorithm;
    VoiceAlgorithm curVoiceAlgo = m_selectedVoiceAlgo;

    // ========== 2. 获取人脸识别结果（姓名+归一化置信度） ==========
    CString faceName = _T("unknown");
    float faceNormConf = 0.0f;
    {
        std::lock_guard<std::mutex> guard(m_mtxFaceCache);
        std::vector<FaceRect> faceRects;
        if (curFaceAlgo == FaceAlgorithm::LBPH)
            faceRects = m_faceResultCache.lbphResult;
        else if (curFaceAlgo == FaceAlgorithm::ArcFace)
            faceRects = m_faceResultCache.arcfaceResult;

        // 取最优人脸结果（按算法规则）
        if (!faceRects.empty())
        {
            FaceRect bestFace = faceRects[0];
            for (const auto& rect : faceRects)
            {
                if (curFaceAlgo == FaceAlgorithm::LBPH)
                {
                    if (rect.confidence < bestFace.confidence) // LBPH选置信度最小的
                        bestFace = rect;
                }
                else if (curFaceAlgo == FaceAlgorithm::ArcFace)
                {
                    if (rect.confidence > bestFace.confidence) // ArcFace选置信度最大的
                        bestFace = rect;
                }
            }
            // 提取人脸姓名和归一化置信度（即使是unknown也保留）
            faceName = bestFace.name;
            faceNormConf = NormalizeFaceConfidence(bestFace.confidence, curFaceAlgo);
        }
    }

    // ========== 3. 获取人声识别结果（姓名+归一化置信度） ==========
    CString voiceName = _T("unknown");
    float voiceNormConf = 0.0f;
    {
        std::lock_guard<std::mutex> guard(m_mtxVoiceCache);
        VoiceResult voiceResult = m_voiceResultCache;

        // 提取人声姓名和归一化置信度（即使是非人声/unknown也保留）
        if (voiceResult.is_human && !voiceResult.speaker.empty())
        {
            // 转换人声姓名为CString
            CString tempName;
            int len = MultiByteToWideChar(CP_UTF8, 0, voiceResult.speaker.c_str(), -1, NULL, 0);
            if (len > 0)
            {
                WCHAR* pWstr = new WCHAR[len];
                MultiByteToWideChar(CP_UTF8, 0, voiceResult.speaker.c_str(), -1, pWstr, len);
                tempName = pWstr;
                delete[] pWstr;
            }
            voiceName = tempName;
            voiceNormConf = NormalizeVoiceConfidence(voiceResult.confidence, curVoiceAlgo);
        }
    }

    // ========== 4. 新加权判定策略核心逻辑 ==========
    // 规则3：只有人脸识别结果为unknown时，最终姓名才是unknown
    if (faceName.CompareNoCase(_T("unknown")) != 0)
    {
        fusionName = faceName; // 规则4：人脸非unknown时，无论人声结果如何，都以人脸姓名为准

        // 规则1：所有情况都计算加权值；规则2：人声置信度<0.4时忽略人声加权
        if (voiceNormConf < 0.4f)
        {
            // 人声置信度不足，最终置信度 = 纯人脸归一化置信度
            fusionConf = faceNormConf;
        }
        else
        {
            // 人声置信度达标，计算人脸+人声加权置信度
            fusionConf = (faceNormConf * FACE_WEIGHT) + (voiceNormConf * VOICE_WEIGHT);
        }
    }
    else
    {
        // 人脸为unknown，最终姓名为unknown，置信度保持0（无有效人脸时无需计算加权）
        fusionConf = 0.0f;
    }

    // 兜底：确保置信度在0-1区间内
    fusionConf = std::clamp(fusionConf, 0.0f, 1.0f);

    return { fusionName, fusionConf };
}

