#include "pch.h"
#include "2023212000CLIENTDlg.h"
using namespace std;
using namespace cv;

// 启动ECAPA-TDNN Python服务（端口8002）
void CMy2023212000CLIENTDlg::StartEcapaTdnnPythonServer()
{
    if (m_bEcapaServerRunning) return;

    m_ecapaServerThread = std::thread([this]() {
        // ECAPA-TDNN脚本路径
        CString pythonPath = _T("C:\\Users\\luhao\\AppData\\Local\\Programs\\Python\\Python310\\python.exe");
        CString scriptPath = _T("D:\\2023212000luhao\\2023212000_My_Receive2\\audio\\ECAPA_TDNN_VoxCeleb.py");
        CString cmdLine;
        cmdLine.Format(_T("\"%s\" \"%s\" >nul 2>&1"), pythonPath, scriptPath);

        STARTUPINFO si = { sizeof(STARTUPINFO) };
        PROCESS_INFORMATION pi;
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE; // 隐藏控制台
        HANDLE hNull = CreateFile(_T("NUL"), GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.hStdOutput = hNull;
        si.hStdError = hNull;

        BOOL ret = CreateProcess(NULL, cmdLine.GetBuffer(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (ret)
        {
            m_dwEcapaPid = pi.dwProcessId;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            m_bEcapaServerRunning = true;
            ::PostMessage(m_hWnd, WM_VOICE_SERVER_START_SUCCESS, 0, 0);
        }
        else
        {
            AfxMessageBox(_T("ECAPA-TDNN Python服务启动失败！错误码：%d"), GetLastError());
            m_bEcapaServerRunning = false;
        }
        if (hNull != INVALID_HANDLE_VALUE) CloseHandle(hNull);
        cmdLine.ReleaseBuffer();
        });
    m_ecapaServerThread.detach();
}

// 启动Hubert-SV Python服务（端口8003）
void CMy2023212000CLIENTDlg::StartHubertSvPythonServer()
{
    if (m_bHubertServerRunning) return;

    m_hubertServerThread = std::thread([this]() {
        // Hubert-SV脚本路径（替换为你的实际路径）
        CString pythonPath = _T("C:\\Users\\luhao\\AppData\\Local\\Programs\\Python\\Python310\\python.exe");
        CString scriptPath = _T("D:\\2023212000luhao\\2023212000_My_Receive2\\audio\\Hubert-SV.py");
        CString cmdLine;
        cmdLine.Format(_T("\"%s\" \"%s\" >nul 2>&1"), pythonPath, scriptPath);

        STARTUPINFO si = { sizeof(STARTUPINFO) };
        PROCESS_INFORMATION pi;
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE; // 隐藏控制台
        HANDLE hNull = CreateFile(_T("NUL"), GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.hStdOutput = hNull;
        si.hStdError = hNull;

        BOOL ret = CreateProcess(NULL, cmdLine.GetBuffer(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (ret)
        {
            m_dwHubertPid = pi.dwProcessId;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            m_bHubertServerRunning = true;
            ::PostMessage(m_hWnd, WM_VOICE_SERVER_START_SUCCESS, 0, 0);
        }
        else
        {
            AfxMessageBox(_T("Hubert-SV Python服务启动失败！错误码：%d"), GetLastError());
            m_bHubertServerRunning = false;
        }
        if (hNull != INVALID_HANDLE_VALUE) CloseHandle(hNull);
        cmdLine.ReleaseBuffer();
        });
    m_hubertServerThread.detach();
}

// 停止ECAPA-TDNN服务
void CMy2023212000CLIENTDlg::StopEcapaTdnnPythonServer()
{
    if (!m_bEcapaServerRunning) return;
    if (m_dwEcapaPid != 0)
    {
        CString cmdKill;
        cmdKill.Format(_T("taskkill /f /pid %d >nul 2>&1"), m_dwEcapaPid);
        system(CT2A(cmdKill));
        m_dwEcapaPid = 0;
    }
    m_bEcapaServerRunning = false;
}

// 停止Hubert-SV服务
void CMy2023212000CLIENTDlg::StopHubertSvPythonServer()
{
    if (!m_bHubertServerRunning) return;
    if (m_dwHubertPid != 0)
    {
        CString cmdKill;
        cmdKill.Format(_T("taskkill /f /pid %d >nul 2>&1"), m_dwHubertPid);
        system(CT2A(cmdKill));
        m_dwHubertPid = 0;
    }
    m_bHubertServerRunning = false;
}

std::vector<uchar> CMy2023212000CLIENTDlg::PCMToBytes(char* pcmData, int dataLen)
{
	int dataSize = dataLen;
    // 定义WAV头（16kHz、16bit、单声道，和Python一致）
    typedef struct {
        char riff[4] = { 'R','I','F','F' };
        DWORD fileSize = 36 + dataSize; // 总大小=36+PCM数据长度
        char wave[4] = { 'W','A','V','E' };
        char fmt[4] = { 'f','m','t',' ' };
        DWORD fmtSize = 16; // PCM格式
        WORD audioFormat = 1; // PCM=1
        WORD numChannels = 1; // 单声道
        DWORD sampleRate = 16000; // 16kHz
        DWORD byteRate = 16000 * 2; // 16000*16bit*1/8=32000
        WORD blockAlign = 2; // 16bit*1/8=2
        WORD bitsPerSample = 16; // 16bit
        char data[4] = { 'd','a','t','a' };
        DWORD dataSize = dataSize; // PCM数据长度
    } WavHeader;

    std::vector<uchar> bytes;
    WavHeader header;

    // 先加WAV头，再加PCM数据
    bytes.insert(bytes.end(), (uchar*)&header, (uchar*)&header + sizeof(WavHeader));
    bytes.insert(bytes.end(), (uchar*)pcmData, (uchar*)pcmData + dataLen);

    return bytes;
}

// 异步调用指定人声算法的Python服务
void CMy2023212000CLIENTDlg::AsyncDetectVoiceByAlgorithm(char* pcmData, int dataLen, VoiceAlgorithm algo)
{
    if (!m_bVoiceDetectEnabled || dataLen <= 0) { 
        
        return; }
    //AfxMessageBox(_T("触发了"));
    // 编码PCM数据为二进制
    std::vector<uchar> pcmBytes = PCMToBytes(pcmData, dataLen);
    if (pcmBytes.empty())
    {
        TRACE(_T("PCM数据编码失败！\n"));
        return;
    }

    // 确定端口和算法类型
    INTERNET_PORT port = 0;
    CString algoType;
    if (algo == VoiceAlgorithm::ECAPA_TDNN)
    {
        port = PORT_ECAPA_TDNN;
        algoType = _T("ecapa_tdnn");
    }
    else if (algo == VoiceAlgorithm::Hubert_SV)
    {
        port = PORT_HUBERT_SV;
        algoType = _T("hubert_sv");
    }
    else
    {
        TRACE(_T("未选择有效的人声算法！\n"));
        return;
    }

    // 后台线程发送HTTP请求
    std::thread([this, pcmBytes, port, algoType, algo]() {
        CInternetSession session(_T("MFC-Voice-Client"), 1, INTERNET_OPEN_TYPE_PRECONFIG);
        session.SetOption(INTERNET_OPTION_CONNECT_TIMEOUT, 3000);
        session.SetOption(INTERNET_OPTION_SEND_TIMEOUT, 3000);
        session.SetOption(INTERNET_OPTION_RECEIVE_TIMEOUT, 3000);

        CHttpConnection* pConn = nullptr;
        CHttpFile* pHttpFile = nullptr;
        VoiceResult* pVoiceResult = new VoiceResult();

        try
        {
            // 建立HTTP连接
            pConn = session.GetHttpConnection(_T("127.0.0.1"), port);
            if (!pConn)
            {
                TRACE(_T("人声服务HTTP连接失败（端口：%d）！\n"), port);
                goto Cleanup;
            }

            // 打开POST请求
            pHttpFile = pConn->OpenRequest(CHttpConnection::HTTP_VERB_POST, _T("/detect_voice"));
            if (!pHttpFile)
            {
                TRACE(_T("打开人声检测POST请求失败！\n"));
                goto Cleanup;
            }

            // 设置请求头
            CString strHeaders = _T("Content-Type: application/octet-stream\r\n");
            pHttpFile->AddRequestHeaders(strHeaders);

            // 发送POST数据（PCM二进制）
            BOOL bSend = pHttpFile->SendRequest(NULL, 0, (LPVOID)pcmBytes.data(), pcmBytes.size());
            if (!bSend)
            {
                TRACE(_T("发送PCM数据失败！\n"));
                goto Cleanup;
            }

            // 检查响应状态
            DWORD dwStatus = 0;
            pHttpFile->QueryInfoStatusCode(dwStatus);
            if (dwStatus != HTTP_STATUS_OK)
            {
                TRACE(_T("人声服务响应错误：%d\n"), dwStatus);
                goto Cleanup;
            }

            // 读取返回结果（格式：is_human,speaker,confidence,algorithm_type）
            /*CString response;
            char buf[1024] = { 0 };
            UINT nRead = 0;
            while ((nRead = pHttpFile->Read(buf, sizeof(buf) - 1)) > 0)
            {
                buf[nRead] = '\0';
                response += CA2T(buf);
            }*/
            CString response;
            char buf[1024] = { 0 };
            UINT nRead = 0;
            while ((nRead = pHttpFile->Read(buf, sizeof(buf) - 1)) > 0) {
                // 将UTF-8字节流直接转宽字符CString
                int wideLen = MultiByteToWideChar(
                    CP_UTF8,       // 源编码：Python返回的UTF-8
                    0,             // 标志位：默认
                    buf,           // 源字节流
                    nRead,         // 源长度（不包含末尾'\0'）
                    NULL,
                    0
                );
                if (wideLen <= 0) continue;

                WCHAR* pWideBuf = new WCHAR[wideLen + 1];
                MultiByteToWideChar(CP_UTF8, 0, buf, nRead, pWideBuf, wideLen);
                pWideBuf[wideLen] = L'\0'; // 补宽字符结束符
                response += pWideBuf;
                delete[] pWideBuf;
            }
            response.Trim();
            TRACE(_T("%s服务返回：%s\n"), algoType, response);

            if (!response.IsEmpty())
            {
                int comma_count = 0;
                int feature_start_idx = -1;
                for (int i = 0; i < response.GetLength(); i++) {
                    if (response[i] == ',') {
                        comma_count++;
                        if (comma_count == 4) { // 第4个逗号后是特征向量
                            feature_start_idx = i + 1;
                            break;
                        }
                    }
                }
                //std::vector<CString> parts = SplitString(response, ',');
                // 解析前4个字段
                std::vector<CString> parts = SplitString(response.Left(feature_start_idx - 1), ',');
                if (parts.size() >= 4 && feature_start_idx != -1) {
                    pVoiceResult->is_human = (_ttoi(parts[0]) == 1);
                    pVoiceResult->speaker = std::string(CW2A(parts[1].GetString(), CP_UTF8));
                    pVoiceResult->confidence = _ttof(parts[2]);
                    pVoiceResult->algorithm_type = std::string(CW2A(parts[3].GetString(), CP_UTF8));

                    // 提取特征向量部分，并将竖线还原为逗号
                    CString feature_part = response.Mid(feature_start_idx);
                    feature_part.Replace(_T("|"), _T(",")); // 还原逗号
                    pVoiceResult->voice_feature = std::string(CW2A(feature_part.GetString(), CP_UTF8));
                }
                //if (parts.size() >= 5) // 新增特征向量字段，总数≥5
                //{
                //    pVoiceResult->is_human = (_ttoi(parts[0]) == 1);
                //    //pVoiceResult->speaker = std::string(CT2A(parts[1]));
                //    pVoiceResult->confidence = _ttof(parts[2]);
                //    //pVoiceResult->algorithm_type = std::string(CT2A(parts[3]));
                //    pVoiceResult->voice_feature = std::string(CT2A(parts[4])); // 解析特征向量
                //    pVoiceResult->speaker = std::string(CW2A(parts[1].GetString(), CP_UTF8));
                //    pVoiceResult->algorithm_type = std::string(CW2A(parts[3].GetString(), CP_UTF8));
                //}
            }

            // 发送结果到主线程
            ::PostMessage(m_hWnd, WM_VOICE_DETECT_RESULT, (WPARAM)algo, (LPARAM)pVoiceResult);
        }
        catch (CInternetException* pEx)
        {
            TCHAR errMsg[1024];
            pEx->GetErrorMessage(errMsg, 1024);
            TRACE(_T("人声检测HTTP异常：%s\n"), errMsg);
            pEx->Delete();
            delete pVoiceResult;
            pVoiceResult = nullptr;
        }

    Cleanup:
        if (pHttpFile) { pHttpFile->Close(); delete pHttpFile; }
        if (pConn) { pConn->Close(); delete pConn; }
        session.Close();
        }).detach();
}

// 处理人声检测结果（主线程）
LRESULT CMy2023212000CLIENTDlg::OnVoiceDetectResult(WPARAM wParam, LPARAM lParam)
{
    VoiceAlgorithm algo = (VoiceAlgorithm)wParam;
    VoiceResult* pResult = (VoiceResult*)lParam;

    if (!pResult)
    {
        TRACE(_T("人声结果为空！\n"));
        return 0;
    }

    // 加锁更新缓存
    std::lock_guard<std::mutex> guard(m_mtxVoiceCache);
    m_voiceResultCache = *pResult;
    delete pResult;

    // 更新UI显示
    ProcessVoiceResult(m_voiceResultCache);

    return 0;
}

// 显示人声识别结果
void CMy2023212000CLIENTDlg::ProcessVoiceResult(const VoiceResult& result)
{
    // 一行格式：人声状态 | 说话人 | 置信度 | 算法（核心信息无冗余）
    CString voiceStr;
    CString speakerCStr = UTF8ToCString(result.speaker);
    CString algoTypeCStr = UTF8ToCString(result.algorithm_type);

    voiceStr.Format(
        _T("人声：%s | 说话人：%s | 置信度：%.2f | 算法：%s"),
        result.is_human ? _T("是") : _T("否"),
        speakerCStr,   // 正确的宽字符说话人
        result.confidence,
        algoTypeCStr   // 正确的宽字符算法名
    );

    // 直接替换为最新结果（避免内容堆积，保证一行显示）
    m_figure_audio.SetWindowText(voiceStr);
    // 光标定位到末尾（可选）
    m_figure_audio.SetSel(-1, -1);

    // 触发数据库录入（模仿人脸的PostMessage方式，主线程执行）
    PostMessage(WM_VOICE_DETECT_RESULT + 1, 0, 0); // 自定义临时消息
}

void CMy2023212000CLIENTDlg::ProcessQualifiedVoice()
{
    if (!m_bVoiceDetectEnabled || !m_bTcpConnected)
        return;

    // 1. 读取人声结果缓存
    VoiceResult localVoiceResult;
    {
        std::lock_guard<std::mutex> guard(m_mtxVoiceCache);
        localVoiceResult = m_voiceResultCache;
    }

    // 2. 筛选有效结果：必须是人声 + 说话人非空 + 特征向量非空
    if (!localVoiceResult.is_human || localVoiceResult.speaker.empty() || localVoiceResult.voice_feature.empty())
        return;

    // 3. 按算法区分置信度筛选（可根据实际需求调整）
    bool isQualified = false;
    if (m_selectedVoiceAlgo == VoiceAlgorithm::ECAPA_TDNN) {
        isQualified = localVoiceResult.confidence > 0.80f; // ECAPA-TDNN置信度
    }
    else if (m_selectedVoiceAlgo == VoiceAlgorithm::Hubert_SV) {
        isQualified = localVoiceResult.confidence > 0.70f; // Hubert-SV置信度
    }
    if (!isQualified) return;

    // 4. 转换说话人名称为CString（UTF8兼容）
    CString speakerName;
    int len = MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.speaker.c_str(), -1, NULL, 0);
    if (len > 0) {
        WCHAR* pWstr = new WCHAR[len];
        MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.speaker.c_str(), -1, pWstr, len);
        speakerName = pWstr;
        delete[] pWstr;
    }
    if (speakerName.IsEmpty() || speakerName.CompareNoCase(_T("unknown")) == 0)
        return;

    // 5. 检查捕获次数和时间间隔（0.5秒）
    std::lock_guard<std::mutex> guard(m_mtxVoiceCapture);
    VoiceCaptureInfo& capInfo = m_voiceCaptureMap[speakerName];

    auto now = std::chrono::steady_clock::now();
    if (capInfo.count > 0) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - capInfo.last_capture_time
        ).count();
        if (elapsed < 500) { // 间隔0.5秒（500ms）
            return;
        }
    }

    if (capInfo.count >= MAX_VOICE_CAPTURE_COUNT) return;

    // 6. 记录捕获信息
    CTime nowCTime = CTime::GetCurrentTime();
    capInfo.count++;
    capInfo.name = speakerName;
    capInfo.timestamp = nowCTime;
    capInfo.last_capture_time = now;

    // 7. 构造数据库写入SQL（适配OpenGauss的voice_capture表）
    try {
        if (!m_db.IsOpen()) {
            AfxMessageBox(_T("数据库连接已断开，无法写入人声数据！"));
            return;
        }

        // 获取设备IP
        CString deviceIP;
        char* szIP = GetIPFromCtrl();
        if (szIP) {
            deviceIP = CA2T(szIP);
            delete[] szIP;
        }
        else {
            deviceIP = _T("127.0.0.1");
        }

        // 格式化时间戳
        CString timeStr = capInfo.timestamp.Format(_T("%Y-%m-%d %H:%M:%S"));

        // 转换特征向量为CString（直接存储原始字符串）
        CString featureStr;
        len = MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.voice_feature.c_str(), -1, NULL, 0);
        if (len > 0) {
            WCHAR* pWstr = new WCHAR[len];
            MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.voice_feature.c_str(), -1, pWstr, len);
            featureStr = pWstr;
            delete[] pWstr;
        }

        // 转换算法类型
        CString algoTypeStr;
        len = MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.algorithm_type.c_str(), -1, NULL, 0);
        if (len > 0) {
            WCHAR* pWstr = new WCHAR[len];
            MultiByteToWideChar(CP_UTF8, 0, localVoiceResult.algorithm_type.c_str(), -1, pWstr, len);
            algoTypeStr = pWstr;
            delete[] pWstr;
        }

        // 构造SQL（注意OpenGauss的BOOLEAN类型用TRUE/FALSE）
        CString sql;
        sql.Format(_T("INSERT INTO voice_capture "
            "(speaker_name, capture_seq, capture_time, voice_feature, confidence, algorithm_type, is_human, device_ip) "
            "VALUES ('%s', %d, '%s', '%s', %.2f, '%s', %s, '%s')"),
            capInfo.name,
            capInfo.count,
            timeStr,
            featureStr, // 存储特征向量字符串
            localVoiceResult.confidence,
            algoTypeStr,
            localVoiceResult.is_human ? _T("TRUE") : _T("FALSE"), // OpenGauss BOOLEAN
            deviceIP);

        // 执行SQL
        m_db.ExecuteSQL(sql);
        TRACE(_T("人声数据已写入数据库，说话人：%s，序号：%d\n"), capInfo.name, capInfo.count);
    }
    catch (CDBException* e) {
        CString err;
        err.Format(_T("人声数据写入数据库失败：%s"), e->m_strError);
        AfxMessageBox(err);
        e->Delete();
    }
    catch (...) {
        AfxMessageBox(_T("人声数据写入时发生未知错误！"));
    }
}

// 新增消息处理函数（主线程执行录入）
LRESULT CMy2023212000CLIENTDlg::OnVoiceCapture(WPARAM wParam, LPARAM lParam)
{
    ProcessQualifiedVoice(); // 执行数据库录入
    return 0;
}

CString CMy2023212000CLIENTDlg::UTF8ToCString(const std::string& utf8Str) {
    int wideLen = MultiByteToWideChar(
        CP_UTF8,
        0,
        utf8Str.c_str(),
        -1,
        NULL,
        0
    );
    if (wideLen <= 0) return _T("");

    WCHAR* pWideBuf = new WCHAR[wideLen];
    MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), -1, pWideBuf, wideLen);
    CString result(pWideBuf);
    delete[] pWideBuf;
    return result;
}