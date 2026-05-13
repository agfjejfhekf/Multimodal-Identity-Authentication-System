// MyInformation.cpp: 实现文件
//

#include "pch.h"
#include "afxdialogex.h"
#include "MyInformation.h"
#include "Resource.h"

// 必要头文件
#include <io.h>
#include <tchar.h>
#include <thread>
#include <atomic>
#include <vector>
#include <Windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <chrono>
#include <algorithm>
#pragma comment(lib, "winmm.lib")

// OpenCV头文件
#include <opencv2/opencv.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

using namespace cv;
using namespace std;

// 全局数据库对象
extern CDatabase my_db;

// 补充：和Python对齐的CHUNK大小
#define RECORD_CHUNK 1024
IMPLEMENT_DYNAMIC(MyInformation, CDialogEx)
// 消息映射
BEGIN_MESSAGE_MAP(MyInformation, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON_FACELOGIN, &MyInformation::OnBnClickedButtonFacelogin)
	ON_BN_CLICKED(IDC_BUTTON_SOUNDLOGIN, &MyInformation::OnBnClickedButtonSoundlogin)
	ON_BN_CLICKED(IDC_BUTTON_OK, &MyInformation::OnBnClickedButtonOk)
	ON_MESSAGE(WM_USER + 100, &MyInformation::OnShowMessage)
	ON_MESSAGE(WM_USER + 101, &MyInformation::OnRecordFinished) // 录制完成消息
	ON_MESSAGE(WM_USER + 102, &MyInformation::OnDrawBlack) // 新增画黑消息
END_MESSAGE_MAP()

// 构造函数
MyInformation::MyInformation(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DIALOG_INFOR, pParent)
	, m_strName(_T(""))
	, m_bFaceCapturing(false)
	, m_bSoundRecording(false)
	, m_hWaveIn(NULL)
{
}

// 析构函数
MyInformation::~MyInformation()
{
	m_bFaceCapturing = false;
	m_bSoundRecording = false;

	if (m_faceThread.joinable()) m_faceThread.detach();
	if (m_soundThread.joinable()) m_soundThread.detach();

	if (m_cap.isOpened()) m_cap.release();

	// 统一释放音频资源（仅一次）
	if (m_hWaveIn) {
		waveInReset(m_hWaveIn);
		waveInClose(m_hWaveIn);
		m_hWaveIn = NULL;
	}

	for (auto& buf : m_waveBuffers) {
		if (buf.buffer) delete[] buf.buffer;
	}
	m_waveBuffers.clear();
	m_recordData.clear();
}

// 数据交换
void MyInformation::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_EDIT_NAME, m_editName);
	DDX_Control(pDX, IDC_STATIC_MYPIC, m_picCtrl);
}

LRESULT MyInformation::OnDrawBlack(WPARAM wParam, LPARAM lParam)
{
	this->DrawDialogBlack();
	return 0;
}

// 录制完成消息处理（主线程执行）
LRESULT MyInformation::OnRecordFinished(WPARAM wParam, LPARAM lParam)
{
	CString* pFolderPath = (CString*)lParam;
	if (pFolderPath) {
		this->WritePathToDB(_T("人声数据"), m_strName, *pFolderPath);
		AfxMessageBox(_T("人声录制完成！路径：") + *pFolderPath + _T("（共3段，每段5秒）"));
		delete pFolderPath;
	}

	m_bSoundRecording = false;
	this->GetDlgItem(IDC_BUTTON_SOUNDLOGIN)->EnableWindow(TRUE);
	return 0;
}

// 检查文件夹重名
CString MyInformation::CheckDuplicateName(const CString& baseName, const CString& rootPath)
{
	CString root = rootPath;
	if (!root.IsEmpty() && root.Right(1) != _T("\\")) root += _T("\\");

	CString finalName = baseName;
	int suffix = 1;
	while (true)
	{
		CString fullFolderPath = root + finalName;
		if (_waccess(fullFolderPath, 0) == -1) break;
		finalName.Format(_T("%s(%d)"), baseName, suffix);
		suffix++;
	}
	return finalName;
}

// 创建文件夹
bool MyInformation::CreateFolder(const CString& folderPath)
{
	if (folderPath.IsEmpty()) {
		AfxMessageBox(_T("文件夹路径为空！"));
		return false;
	}

	if (_waccess(folderPath, 0) != -1) return true;

	CString tempPath = folderPath;
	tempPath.Replace(_T("/"), _T("\\"));

	int nPos = 0;
	while ((nPos = tempPath.Find(_T("\\"), nPos + 1)) != -1) {
		CString subPath = tempPath.Left(nPos);
		if (_waccess(subPath, 0) == -1 && _wmkdir(subPath) != 0) {
			AfxMessageBox(_T("创建子文件夹失败：") + subPath);
			return false;
		}
	}

	if (_wmkdir(tempPath) == 0) return true;
	else {
		AfxMessageBox(_T("文件夹创建失败：") + tempPath);
		return false;
	}
}

// 写入数据库
bool MyInformation::WritePathToDB(const CString& type, const CString& userName, const CString& path)
{
	if (!my_db.IsOpen()) {
		AfxMessageBox(_T("数据库未连接！"));
		return false;
	}

	long maxUserId = 0;
	CRecordset rs(&my_db);
	CString strSQL, strTableName;

	if (type == _T("人脸数据")) strTableName = _T("users_picture");
	else if (type == _T("人声数据")) strTableName = _T("users_sound");
	else {
		AfxMessageBox(_T("未知数据类型！"));
		return false;
	}

	try {
		strSQL.Format(_T("SELECT NVL(MAX(user_id), 0) FROM %s"), strTableName);
		rs.Open(CRecordset::forwardOnly, strSQL);
		CString strMaxId;
		if (!rs.IsEOF()) {
			rs.GetFieldValue((short)0, strMaxId);
			maxUserId = _ttol(strMaxId);
		}
		rs.Close();
	}
	catch (CDBException* e) {
		AfxMessageBox(_T("数据库查询失败：") + e->m_strError);
		e->Delete();
		return false;
	}

	long newUserId = maxUserId + 1;
	strSQL.Format(_T("INSERT INTO %s (user_id, user_name, user_path) VALUES (%ld, '%s', '%s')"),
		strTableName, newUserId, userName, path);

	try {
		my_db.ExecuteSQL(strSQL);
		return true;
	}
	catch (CDBException* e) {
		AfxMessageBox(_T("数据库写入失败：") + e->m_strError);
		e->Delete();
		return false;
	}
}

// 人脸抓图
void MyInformation::CaptureFaceImages(const CString& folderName)
{
	m_cap.release();
	m_cap.open(0, CAP_DSHOW);
	if (!m_cap.isOpened()) {
		AfxMessageBox(_T("摄像头打开失败！"));
		m_bFaceCapturing = false;
		this->GetDlgItem(IDC_BUTTON_FACELOGIN)->EnableWindow(TRUE);
		return;
	}

	m_cap.set(CAP_PROP_FRAME_WIDTH, 640);
	m_cap.set(CAP_PROP_FRAME_HEIGHT, 480);
	m_cap.set(CAP_PROP_FPS, 30);
	m_cap.set(CAP_PROP_BUFFERSIZE, 1);

	Mat frame, showFrame;
	int captureCount = 0;
	const int MAX_COUNT = 100;
	CString rootPath = _T("C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource\\");
	if (rootPath.Right(1) != _T("\\")) rootPath += _T("\\");
	CString fullFolderPath = rootPath + folderName;

	if (!this->CreateFolder(fullFolderPath)) {
		m_bFaceCapturing = false;
		this->GetDlgItem(IDC_BUTTON_FACELOGIN)->EnableWindow(TRUE);
		return;
	}

	CRect picRect;
	this->GetDlgItem(IDC_STATIC_MYPIC)->GetWindowRect(&picRect);
	this->ScreenToClient(&picRect);
	picRect.right = picRect.left + 640;
	picRect.bottom = picRect.top + 480;
	this->GetDlgItem(IDC_STATIC_MYPIC)->MoveWindow(picRect);

	while (m_bFaceCapturing && captureCount < MAX_COUNT)
	{
		for (int i = 0; i < 2; i++) m_cap.grab();
		if (!m_cap.retrieve(frame)) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		cv::resize(frame, showFrame, Size(640, 480));
		this->ShowFrameToPicture(showFrame);

		CString imgPath;
		imgPath.Format(_T("%s\\%s_%d.jpg"), fullFolderPath, folderName, captureCount + 1);
		std::thread saveThread([imgPath, showFrame]() {
			imwrite((string)CT2A(imgPath), showFrame);
			});
		saveThread.detach();

		captureCount++;
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
	}

	m_cap.release();
	m_bFaceCapturing = false;
	this->GetDlgItem(IDC_BUTTON_FACELOGIN)->EnableWindow(TRUE);

	if (captureCount == MAX_COUNT) {
		this->WritePathToDB(_T("人脸数据"), folderName, fullFolderPath);
		AfxMessageBox(_T("人脸采集完成！路径：") + fullFolderPath);

		//this->DrawDialogBlack();   // 采集完成后清空画面
		// ========== 新增核心代码 ==========
		CWnd* pPic = GetDlgItem(IDC_STATIC_MYPIC);
		pPic->RedrawWindow(NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
		// ==========================================

		// 强制填充黑色（兜底）
		CDC* pDC = pPic->GetDC();
		CRect rect;
		pPic->GetClientRect(rect);
		pDC->FillSolidRect(rect, RGB(0, 0, 0));
		pPic->ReleaseDC(pDC);
	}
	else AfxMessageBox(_T("人脸采集中断！"));
}

// 显示画面（无修改）
void MyInformation::ShowFrameToPicture(const Mat& frame)
{
	try {
		CImage cImage;
		cImage.Create(frame.cols, frame.rows, 24);

		uchar* pImageBuf = (uchar*)cImage.GetBits();
		int nImagePitch = cImage.GetPitch();
		const uchar* pFrameBuf = frame.data;
		int nFramePitch = frame.step;

		for (int y = 0; y < frame.rows; y++) {
			memcpy(pImageBuf + y * nImagePitch, pFrameBuf + y * nFramePitch, frame.cols * 3);
		}

		CDC* pDC = this->GetDlgItem(IDC_STATIC_MYPIC)->GetDC();
		if (pDC) {
			CRect rect;
			this->GetDlgItem(IDC_STATIC_MYPIC)->GetClientRect(rect);

			CDC memDC;
			memDC.CreateCompatibleDC(pDC);
			CBitmap memBmp;
			memBmp.CreateCompatibleBitmap(pDC, rect.Width(), rect.Height());
			memDC.SelectObject(&memBmp);

			cImage.Draw(memDC.GetSafeHdc(), rect);
			pDC->BitBlt(0, 0, rect.Width(), rect.Height(), &memDC, 0, 0, SRCCOPY);

			this->GetDlgItem(IDC_STATIC_MYPIC)->ReleaseDC(pDC);
		}
	}
	catch (...) {}
}

// 音频回调
void CALLBACK MyInformation::WaveInProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
	MyInformation* pThis = (MyInformation*)dwInstance;
	if (!pThis || !pThis->m_bSoundRecording) return;

	if (uMsg == WIM_DATA) {
		WAVEHDR* pHeader = (WAVEHDR*)dwParam1;
		// 采集数据（和Python的frames.append一致）
		if (pHeader->dwBytesRecorded > 0) {
			pThis->m_recordData.insert(pThis->m_recordData.end(),
				pHeader->lpData, pHeader->lpData + pHeader->dwBytesRecorded);
		}

		// 重新提交缓冲区（持续采集）
		if (pThis->m_bSoundRecording) {
			waveInAddBuffer(hwi, pHeader, sizeof(WAVEHDR));
		}
	}
}

// 保存WAV文件（无修改）
//bool MyInformation::SaveWavFile(const CString& filePath, const std::vector<BYTE>& data)
//{
//	if (filePath.IsEmpty()) {
//		AfxMessageBox(_T("WAV文件路径为空！"));
//		return false;
//	}
//
//	HANDLE hFile = CreateFileW(
//		(LPCWSTR)filePath,
//		GENERIC_WRITE,
//		0,
//		NULL,
//		CREATE_ALWAYS,
//		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
//		NULL
//	);
//
//	if (hFile == INVALID_HANDLE_VALUE) {
//		AfxMessageBox(_T("创建WAV文件失败：") + filePath);
//		return false;
//	}
//
//	// WAV头
//	WAVEFORMATEX wfx = { 0 };
//	wfx.wFormatTag = WAVE_FORMAT_PCM;
//	wfx.nChannels = RECORD_CHANNELS;
//	wfx.nSamplesPerSec = RECORD_SAMPLE_RATE;
//	wfx.wBitsPerSample = RECORD_BITS_PER_SAMPLE;
//	wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
//	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
//	wfx.cbSize = 0;
//
//	DWORD dwDataSize = data.size();
//	if (dwDataSize == 0) {
//		dwDataSize = RECORD_SAMPLE_RATE * (RECORD_BITS_PER_SAMPLE / 8) * RECORD_CHANNELS * RECORD_BUFFER_SECONDS;
//	}
//	DWORD dwRiffSize = 4 + (8 + sizeof(WAVEFORMATEX)) + (8 + dwDataSize);
//	DWORD dwFmtSize = sizeof(WAVEFORMATEX);
//
//	// 写入头
//	BYTE riffHeader[] = { 'R','I','F','F' };
//	BYTE waveHeader[] = { 'W','A','V','E' };
//	BYTE fmtHeader[] = { 'f','m','t',' ' };
//	BYTE dataHeader[] = { 'd','a','t','a' };
//
//	DWORD written = 0;
//	WriteFile(hFile, riffHeader, 4, &written, NULL);
//	WriteFile(hFile, &dwRiffSize, 4, &written, NULL);
//	WriteFile(hFile, waveHeader, 4, &written, NULL);
//	WriteFile(hFile, fmtHeader, 4, &written, NULL);
//	WriteFile(hFile, &dwFmtSize, 4, &written, NULL);
//	WriteFile(hFile, &wfx, sizeof(WAVEFORMATEX), &written, NULL);
//	WriteFile(hFile, dataHeader, 4, &written, NULL);
//	WriteFile(hFile, &dwDataSize, 4, &written, NULL);
//
//	// 写入数据
//	if (!data.empty()) {
//		const DWORD chunkSize = 4096;
//		DWORD remaining = data.size();
//		DWORD offset = 0;
//		while (remaining > 0) {
//			DWORD writeSize = std::min(remaining, chunkSize);
//			WriteFile(hFile, &data[offset], writeSize, &written, NULL);
//			offset += writeSize;
//			remaining -= writeSize;
//		}
//	}
//	else {
//		DWORD emptyDataSize = RECORD_SAMPLE_RATE * (RECORD_BITS_PER_SAMPLE / 8) * RECORD_CHANNELS * RECORD_BUFFER_SECONDS;
//		std::vector<BYTE> emptyData(emptyDataSize, 0);
//		WriteFile(hFile, emptyData.data(), emptyDataSize, &written, NULL);
//	}
//
//	FlushFileBuffers(hFile);
//	CloseHandle(hFile);
//
//	if (_waccess(filePath, 0) == -1) {
//		AfxMessageBox(_T("WAV文件保存失败：") + filePath);
//		return false;
//	}
//
//	return true;
//}
bool MyInformation::SaveWavFile(const CString& filePath, const std::vector<BYTE>& data)
{
	if (filePath.IsEmpty()) {
		AfxMessageBox(_T("WAV文件路径为空！"));
		return false;
	}

	HANDLE hFile = CreateFileW(
		(LPCWSTR)filePath,
		GENERIC_WRITE,
		0,
		NULL,
		CREATE_ALWAYS,
		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
		NULL
	);

	if (hFile == INVALID_HANDLE_VALUE) {
		AfxMessageBox(_T("创建WAV文件失败：") + filePath);
		return false;
	}

	// WAV头 - 基础格式（已适配16000Hz）
	WAVEFORMATEX wfx = { 0 };
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels = RECORD_CHANNELS;
	wfx.nSamplesPerSec = RECORD_SAMPLE_RATE; // 已改为16000Hz
	wfx.wBitsPerSample = RECORD_BITS_PER_SAMPLE;
	wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
	wfx.cbSize = 0;

	DWORD dwDataSize = data.size();
	// 核心修正：RiffSize 计算（标准WAV头公式）
	DWORD dwRiffSize = 36 + dwDataSize; // 36 = 固定头长度 + 数据长度偏移
	DWORD dwFmtSize = 16; // PCM格式固定为16字节（原代码用sizeof(WAVEFORMATEX)会多算，导致头错误）

	// 写入WAV头（按标准顺序）
	BYTE riff[4] = { 'R','I','F','F' };
	BYTE wave[4] = { 'W','A','V','E' };
	BYTE fmt[4] = { 'f','m','t',' ' };
	BYTE dataTag[4] = { 'd','a','t','a' };

	DWORD written = 0;
	// 1. 写入RIFF块
	WriteFile(hFile, riff, 4, &written, NULL);
	WriteFile(hFile, &dwRiffSize, 4, &written, NULL);
	WriteFile(hFile, wave, 4, &written, NULL);
	// 2. 写入fmt块（修正：只写16字节，而非整个WAVEFORMATEX）
	WriteFile(hFile, fmt, 4, &written, NULL);
	WriteFile(hFile, &dwFmtSize, 4, &written, NULL);
	WriteFile(hFile, &wfx, 16, &written, NULL); // 仅写16字节（PCM标准）
	// 3. 写入data块
	WriteFile(hFile, dataTag, 4, &written, NULL);
	WriteFile(hFile, &dwDataSize, 4, &written, NULL);
	// 4. 写入音频数据
	if (dwDataSize > 0) {
		WriteFile(hFile, data.data(), dwDataSize, &written, NULL);
	}

	FlushFileBuffers(hFile);
	CloseHandle(hFile);

	// 验证文件是否生成
	if (_waccess(filePath, 0) == -1) {
		AfxMessageBox(_T("WAV文件保存失败：") + filePath);
		return false;
	}

	return true;
}


// 录制音频
void MyInformation::RecordAudio(const CString& folderName, const CString& fullFolderPath)
{
	// 1. 计算每段5秒的总字节数（和Python完全一致）
	const int BYTES_PER_SAMPLE = RECORD_BITS_PER_SAMPLE / 8;
	const DWORD TOTAL_BYTES_PER_SEGMENT = RECORD_SAMPLE_RATE * RECORD_CHANNELS * BYTES_PER_SAMPLE * RECORD_BUFFER_SECONDS;
	const DWORD TOTAL_CHUNKS_PER_SEGMENT = TOTAL_BYTES_PER_SEGMENT / RECORD_CHUNK; // 5秒需要的总块数

	// 2. 初始化音频格式
	WAVEFORMATEX wfx = { 0 };
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels = RECORD_CHANNELS;
	wfx.nSamplesPerSec = RECORD_SAMPLE_RATE;
	wfx.wBitsPerSample = RECORD_BITS_PER_SAMPLE;
	wfx.nBlockAlign = RECORD_CHANNELS * BYTES_PER_SAMPLE;
	wfx.nAvgBytesPerSec = RECORD_SAMPLE_RATE * wfx.nBlockAlign;
	wfx.cbSize = 0;

	// 3. 只打开一次音频设备（关键！避免每段重复打开）
	MMRESULT result = waveInOpen(
		&m_hWaveIn,
		WAVE_MAPPER,
		&wfx,
		(DWORD_PTR)WaveInProc,
		(DWORD_PTR)this,
		CALLBACK_FUNCTION
	);

	if (result != MMSYSERR_NOERROR) {
		AfxMessageBox(_T("音频设备打开失败！错误码："));
		// 即使失败，也生成3个空文件
		for (int i = 0; i < RECORD_SEGMENTS; i++) {
			CString wavPath;
			wavPath.Format(_T("%s\\%s%d.wav"), fullFolderPath, folderName, i + 1);
			this->SaveWavFile(wavPath, {});
		}
		this->PostMessage(WM_USER + 101, 0, (LPARAM)new CString(fullFolderPath));
		return;
	}

	// 4. 创建缓冲区（和Python的CHUNK对齐）
	int bufferSize = RECORD_CHUNK * 10; // 10个CHUNK的缓冲区
	m_waveBuffers.resize(2);
	for (int i = 0; i < m_waveBuffers.size(); i++) {
		m_waveBuffers[i].buffer = new BYTE[bufferSize];
		ZeroMemory(&m_waveBuffers[i].header, sizeof(WAVEHDR));
		m_waveBuffers[i].header.lpData = (LPSTR)m_waveBuffers[i].buffer;
		m_waveBuffers[i].header.dwBufferLength = bufferSize;
		m_waveBuffers[i].header.dwFlags = 0;
		waveInPrepareHeader(m_hWaveIn, &m_waveBuffers[i].header, sizeof(WAVEHDR));
		waveInAddBuffer(m_hWaveIn, &m_waveBuffers[i].header, sizeof(WAVEHDR));
	}

	// 5. 开始录制（全程只启动一次）
	m_bSoundRecording = true;
	waveInStart(m_hWaveIn);

	// 6. 录制3段（每段5秒，按字节数控制）
	for (int segIndex = 0; segIndex < RECORD_SEGMENTS; segIndex++) {
		if (!m_bSoundRecording) break;

		// 清空当前段数据
		m_recordData.clear();
		// 等待采集够5秒的字节数（和Python的for _ in range(total_frames)对齐）
		while (m_bSoundRecording && m_recordData.size() < TOTAL_BYTES_PER_SEGMENT) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1)); // 短暂休眠，等待数据
		}

		// 截取前5秒的数据（防止多采）
		if (m_recordData.size() > TOTAL_BYTES_PER_SEGMENT) {
			m_recordData.resize(TOTAL_BYTES_PER_SEGMENT);
		}

		// 保存当前段：L(1)1.wav 格式
		CString wavPath;
		wavPath.Format(_T("%s\\%s%d.wav"), fullFolderPath, folderName, segIndex + 1);
		this->SaveWavFile(wavPath, m_recordData);
	}

	// 7. 统一释放资源（仅一次）
	m_bSoundRecording = false;
	waveInStop(m_hWaveIn);
	waveInReset(m_hWaveIn);

	for (auto& buf : m_waveBuffers) {
		if (buf.header.dwFlags & WHDR_PREPARED) {
			waveInUnprepareHeader(m_hWaveIn, &buf.header, sizeof(WAVEHDR));
		}
		if (buf.buffer) delete[] buf.buffer;
	}
	m_waveBuffers.clear();

	if (m_hWaveIn) {
		waveInClose(m_hWaveIn);
		m_hWaveIn = NULL;
	}

	// 8. 通知主线程完成
	this->PostMessage(WM_USER + 101, 0, (LPARAM)new CString(fullFolderPath));
}

// 人脸采集按钮（无修改）
void MyInformation::OnBnClickedButtonFacelogin()
{
	if (m_strName.IsEmpty()) {
		AfxMessageBox(_T("请先点击OK确认名字！"));
		return;
	}

	if (m_bFaceCapturing) {
		AfxMessageBox(_T("人脸采集已在进行中！"));
		return;
	}

	CString rootPath = _T("C:\\Users\\luhao\\Desktop\\DataOnMfc\\PictureSource\\");
	CString folderName = this->CheckDuplicateName(m_strName, rootPath);
	if (rootPath.Right(1) != _T("\\")) rootPath += _T("\\");
	CString fullFolderPath = rootPath + folderName;

	if (!this->CreateFolder(fullFolderPath)) return;

	m_bFaceCapturing = true;
	this->GetDlgItem(IDC_BUTTON_FACELOGIN)->EnableWindow(FALSE);
	m_faceThread = std::thread(&MyInformation::CaptureFaceImages, this, folderName);
	m_faceThread.detach();
}

// 录音按钮（简化逻辑）
void MyInformation::OnBnClickedButtonSoundlogin()
{
	if (m_strName.IsEmpty()) {
		AfxMessageBox(_T("请先点击OK确认名字！"));
		return;
	}

	if (m_bSoundRecording) {
		AfxMessageBox(_T("人声录制已在进行中！"));
		return;
	}

	// 构建路径
	CString rootPath = _T("C:\\Users\\luhao\\Desktop\\DataOnMfc\\SoundSource\\");
	if (rootPath.Right(1) != _T("\\")) rootPath += _T("\\");
	CString folderName = this->CheckDuplicateName(m_strName, rootPath);
	CString fullFolderPath = rootPath + folderName;

	if (!this->CreateFolder(fullFolderPath)) return;

	// 启动录音线程
	m_bSoundRecording = true;
	this->GetDlgItem(IDC_BUTTON_SOUNDLOGIN)->EnableWindow(FALSE);
	m_soundThread = std::thread(&MyInformation::RecordAudio, this, folderName, fullFolderPath);
	m_soundThread.detach();
}

// 确认名字按钮（无修改）
void MyInformation::OnBnClickedButtonOk()
{
	m_editName.GetWindowTextW(m_strName);
	if (m_strName.IsEmpty()) {
		AfxMessageBox(_T("请输入名字！"));
		return;
	}
	AfxMessageBox(_T("名字确认成功！"));
}

// 消息提示（无修改）
LRESULT MyInformation::OnShowMessage(WPARAM wParam, LPARAM lParam)
{
	CString msg = (LPCTSTR)lParam;
	AfxMessageBox(msg);
	return 0;
}

// 将Picture控件画黑，并可选画黑对话框背景
void MyInformation::DrawDialogBlack()
{
	// 将Picture控件画黑
	CWnd* pPicWnd = GetDlgItem(IDC_STATIC_MYPIC);
	if (pPicWnd && pPicWnd->IsWindowVisible())
	{
		CDC* pDC = pPicWnd->GetDC();
		if (pDC)
		{
			CRect picRect;
			pPicWnd->GetClientRect(&picRect);

			// 填充纯黑色（RGB(0,0,0)）
			CBrush blackBrush(RGB(0, 0, 0));
			pDC->FillRect(picRect, &blackBrush);

			// 释放DC
			pPicWnd->ReleaseDC(pDC);
		}
		// 刷新控件，确保立即显示黑色
		pPicWnd->Invalidate();
		pPicWnd->UpdateWindow();
	}

	// 刷新对话框客户区
	Invalidate();
	UpdateWindow();
}
