#include "pch.h"
#include "2023212000CLIENTDlg.h"
using namespace std;
using namespace cv;

//CImage转二进制字节数组（JPG格式压缩）
std::vector<uchar> CMy2023212000CLIENTDlg::CImageToBytes(CImage& img)
{
    // 1. CImage转cv::Mat
    cv::Mat mat(img.GetHeight(), img.GetWidth(), CV_8UC3);
    uchar* pMatData = mat.data;
    int matStep = mat.step;
    uchar* pImgData = (uchar*)img.GetBits();
    int imgPitch = img.GetPitch();

    for (int y = 0; y < img.GetHeight(); y++)
    {
        memcpy(pMatData + y * matStep, pImgData + y * imgPitch, img.GetWidth() * 3);
    }

    // 2. Mat编码为JPG二进制
    std::vector<int> encodeParams = { cv::IMWRITE_JPEG_QUALITY, 80 }; // 80%质量平衡体积和清晰度
    std::vector<uchar> jpgBytes;
    cv::imencode(".jpg", mat, jpgBytes, encodeParams);

    return jpgBytes;
}

// 【核心】发送算法切换指令（简化版，无SEH，无重载错误）
bool CMy2023212000CLIENTDlg::SendAlgorithmModeCmd(const CString& mode)
{
    // 1. 校验Python服务是否启动（如果没连Python，先提示）
    if (!m_bPythonServerRunning) {
        AfxMessageBox(_T("Python服务未连接，无法切换算法！"));
        return false;
    }
    // 2. 校验算法类型
    if (mode != _T("lbph") && mode != _T("arcface")) {
        AfxMessageBox(_T("仅支持切换 Haar+LBPH / Onnx+ArcFace 算法！"));
        return false;
    }

    // 3. 构造指令（mode:lbph / mode:arcface）
    CString cmd = _T("mode:") + mode;
    CStringA cmdA(cmd);
    INTERNET_PORT nPort = 8000; // 显式指定端口类型，避免重载错误

    // 4. HTTP请求核心逻辑
    CInternetSession session(_T("MFC-Algo"), 1, INTERNET_OPEN_TYPE_PRECONFIG);
    session.SetOption(INTERNET_OPTION_CONNECT_TIMEOUT, 1500); // 1.5秒超时，不卡UI
    CHttpConnection* pConn = nullptr;
    CHttpFile* pHttpFile = nullptr;
    bool bOk = false;

    try {
        // 创建HTTP连接（127.0.0.1:8000）
        pConn = session.GetHttpConnection(_T("127.0.0.1"), nPort);
        // 打开POST请求（对应Python的/detect_face接口）
        pHttpFile = pConn->OpenRequest(CHttpConnection::HTTP_VERB_POST, _T("/detect_face"));
        // 设置请求头（文本类型）
        pHttpFile->AddRequestHeaders(_T("Content-Type: text/plain; charset=utf-8"));
        // 发送指令
        pHttpFile->SendRequest(NULL, 0, (LPVOID)cmdA.GetBuffer(), cmdA.GetLength());

        // 校验响应（200=成功）
        DWORD dwStatus = 0;
        pHttpFile->QueryInfoStatusCode(dwStatus);
        if (dwStatus == HTTP_STATUS_OK) {
            bOk = true;
            CString algoName = (mode == _T("lbph")) ? _T("Haar+LBPH") : _T("Onnx+ArcFace");
            AfxMessageBox(_T("算法切换成功：") + algoName);
            m_strCurrentAlgo = mode; // 更新当前选中的算法
        }
        else {
            AfxMessageBox(_T("Python响应失败"));
        }
    }
    catch (CInternetException* pEx) { // 捕获HTTP异常
        TCHAR szErr[512] = { 0 };
        pEx->GetErrorMessage(szErr, 512);
        AfxMessageBox(_T("切换失败：") + CString(szErr));
        pEx->Delete();
    }
    catch (...) { // 兜底捕获，避免闪退
        AfxMessageBox(_T("切换算法时发生未知错误！"));
    }

    // 5. 安全释放资源
    if (pHttpFile) { pHttpFile->Close(); delete pHttpFile; }
    if (pConn) { pConn->Close(); delete pConn; }
    session.Close();
    cmdA.ReleaseBuffer();

    return bOk;
}

// 启动LBPH Python服务（端口8000）
void CMy2023212000CLIENTDlg::StartLbphPythonServer()
{
    if (m_bLbphServerRunning) return;

    m_lbphServerThread = std::thread([this]() {
        // LBPH脚本路径（根据实际路径修改）
        CString pythonPath = _T("C:\\Users\\luhao\\AppData\\Local\\Programs\\Python\\Python310\\python.exe");
        CString scriptPath = _T("D:\\2023212000luhao\\2023212000_My_Receive2\\face\\face_haar_LBPH.py");
        CString cmdLine;
        cmdLine.Format(_T("\"%s\" \"%s\" >nul 2>&1"), pythonPath, scriptPath);

        STARTUPINFO si = { sizeof(STARTUPINFO) };
        PROCESS_INFORMATION pi;
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE;
        HANDLE hNull = CreateFile(_T("NUL"), GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.hStdOutput = hNull;
        si.hStdError = hNull;

        BOOL ret = CreateProcess(NULL, cmdLine.GetBuffer(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (ret)
        {
            m_dwLbphPid = pi.dwProcessId;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            m_bLbphServerRunning = true;
        }
        else
        {
            AfxMessageBox(_T("LBPH Python服务启动失败！错误码：%d"), GetLastError());
            m_bLbphServerRunning = false;
        }
        if (hNull != INVALID_HANDLE_VALUE) CloseHandle(hNull);
        cmdLine.ReleaseBuffer();
        });
    m_lbphServerThread.detach();
}

// 启动ArcFace Python服务（端口8001）
void CMy2023212000CLIENTDlg::StartArcfacePythonServer()
{
    if (m_bArcfaceServerRunning) return;

    m_arcfaceServerThread = std::thread([this]() {
        // ArcFace脚本路径（根据实际路径修改）
        CString pythonPath = _T("C:\\Users\\luhao\\AppData\\Local\\Programs\\Python\\Python310\\python.exe");
        CString scriptPath = _T("D:\\2023212000luhao\\2023212000_My_Receive2\\face\\face_onnx_ArcFace.py");
        CString cmdLine;
        cmdLine.Format(_T("\"%s\" \"%s\" >nul 2>&1"), pythonPath, scriptPath);

        STARTUPINFO si = { sizeof(STARTUPINFO) };
        PROCESS_INFORMATION pi;
        si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        si.wShowWindow = SW_HIDE;
        HANDLE hNull = CreateFile(_T("NUL"), GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.hStdOutput = hNull;
        si.hStdError = hNull;

        BOOL ret = CreateProcess(NULL, cmdLine.GetBuffer(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (ret)
        {
            m_dwArcfacePid = pi.dwProcessId;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            m_bArcfaceServerRunning = true;
        }
        else
        {
            AfxMessageBox(_T("ArcFace Python服务启动失败！错误码：%d"), GetLastError());
            m_bArcfaceServerRunning = false;
        }
        if (hNull != INVALID_HANDLE_VALUE) CloseHandle(hNull);
        cmdLine.ReleaseBuffer();
        });
    m_arcfaceServerThread.detach();
}

// 停止LBPH服务
void CMy2023212000CLIENTDlg::StopLbphPythonServer()
{
    if (!m_bLbphServerRunning) return;
    if (m_dwLbphPid != 0)
    {
        CString cmdKill;
        cmdKill.Format(_T("taskkill /f /pid %d >nul 2>&1"), m_dwLbphPid);
        system(CT2A(cmdKill));
        m_dwLbphPid = 0;
    }
    m_bLbphServerRunning = false;
}

// 停止ArcFace服务
void CMy2023212000CLIENTDlg::StopArcfacePythonServer()
{
    if (!m_bArcfaceServerRunning) return;
    if (m_dwArcfacePid != 0)
    {
        CString cmdKill;
        cmdKill.Format(_T("taskkill /f /pid %d >nul 2>&1"), m_dwArcfacePid);
        system(CT2A(cmdKill));
        m_dwArcfacePid = 0;
    }
    m_bArcfaceServerRunning = false;
}

void CMy2023212000CLIENTDlg::AsyncDetectFaceByAlgorithm(cv::Mat& frame, FaceAlgorithm algo)
{
    std::vector<int> encodeParams = { cv::IMWRITE_JPEG_QUALITY, 60 };
    std::vector<uchar> jpg_buf;
    cv::imencode(".jpg", frame, jpg_buf, encodeParams);
    if (jpg_buf.empty())
    {
        TRACE(_T("帧编码失败！\n"));
        return;
    }

    INTERNET_PORT port = (algo == FaceAlgorithm::LBPH) ? PORT_LBPH : PORT_ARCFACE;
    CString algoType = (algo == FaceAlgorithm::LBPH) ? _T("lbph") : _T("arcface");

    std::thread([this, jpg_buf, port, algoType, algo]() {
        CInternetSession session(_T("MFC-HTTP-Client"), 1, INTERNET_OPEN_TYPE_PRECONFIG);
        session.SetOption(INTERNET_OPTION_CONNECT_TIMEOUT, 1000);
        session.SetOption(INTERNET_OPTION_SEND_TIMEOUT, 1000);
        session.SetOption(INTERNET_OPTION_RECEIVE_TIMEOUT, 1000);

        CHttpConnection* pConn = nullptr;
        CHttpFile* pHttpFile = nullptr;
        std::vector<FaceRect>* pRects = new std::vector<FaceRect>();

        try
        {
            pConn = session.GetHttpConnection(_T("127.0.0.1"), port);
            if (!pConn)
            {
                TRACE(_T("HTTP连接失败（端口：%d）！\n"), port);
                goto Cleanup;
            }

            pHttpFile = pConn->OpenRequest(CHttpConnection::HTTP_VERB_POST, _T("/detect_face"));
            if (!pHttpFile)
            {
                TRACE(_T("打开POST请求失败！\n"));
                goto Cleanup;
            }

            CString strHeaders = _T("Content-Type: application/octet-stream\r\n");
            pHttpFile->AddRequestHeaders(strHeaders);

            BOOL bSend = pHttpFile->SendRequest(NULL, 0, (LPVOID)jpg_buf.data(), jpg_buf.size());
            if (!bSend)
            {
                TRACE(_T("发送POST数据失败！\n"));
                goto Cleanup;
            }

            DWORD dwStatus = 0;
            pHttpFile->QueryInfoStatusCode(dwStatus);
            if (dwStatus != HTTP_STATUS_OK)
            {
                TRACE(_T("Python服务响应错误：%d\n"), dwStatus);
                goto Cleanup;
            }

            CString response;
            char buf[1024] = { 0 };
            UINT nRead = 0;
            while ((nRead = pHttpFile->Read(buf, sizeof(buf) - 1)) > 0)
            {
                buf[nRead] = '\0';
                response += CA2T(buf);
            }
            response.Trim();
            TRACE(_T("%s服务返回：%s\n"), algoType, response);

            if (!response.IsEmpty())
            {
                int nFacePos = 0;
                CString faceToken = response.Tokenize(_T("|"), nFacePos);
                while (!faceToken.IsEmpty())
                {
                    std::vector<CString> parts = SplitString(faceToken, ',');
                    if (parts.size() >= 8)
                    {
                        FaceRect rect;
                        rect.x = _ttoi(parts[0]);
                        rect.y = _ttoi(parts[1]);
                        rect.w = _ttoi(parts[2]);
                        rect.h = _ttoi(parts[3]);
                        // 修复野指针：CT2A转CString（核心改这里）
                        rect.name = CString(CT2A(parts[4]));
                        rect.confidence = _ttof(parts[5]);
                        rect.algorithm_type = CString(CT2A(parts[6]));
                        rect.color = CString(CT2A(parts[7]));
                        pRects->push_back(rect);
                    }
                    faceToken = response.Tokenize(_T("|"), nFacePos);
                }
            }

            ::PostMessage(m_hWnd, WM_FACE_RESULT, (WPARAM)algo, (LPARAM)pRects);
            TRACE(_T("发送人脸结果消息，算法类型：%s，人脸数：%d\n"), algoType, pRects->size());
        }
        catch (CInternetException* pEx)
        {
            TCHAR errMsg[1024];
            pEx->GetErrorMessage(errMsg, 1024);
            TRACE(_T("HTTP异常：%s\n"), errMsg);
            pEx->Delete();
            delete pRects; // 异常时释放
            pRects = nullptr;
        }

    Cleanup:
        if (pHttpFile) { pHttpFile->Close(); delete pHttpFile; }
        if (pConn) { pConn->Close(); delete pConn; }
        session.Close();

        }).detach();
}