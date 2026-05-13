#pragma once
#include "Resource.h"
#pragma once
#include <afxwin.h>
#include <afxdb.h>
#include <opencv2/opencv.hpp>
#include <thread>
#include <atomic>
#include <vector>
#include <Windows.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

// 音频录制参数（固定15秒：3段×5秒）
#define WAVE_FORMAT_PCM 1
#define RECORD_SAMPLE_RATE 16000
#define RECORD_CHANNELS 1
#define RECORD_BITS_PER_SAMPLE 16
#define RECORD_BUFFER_SECONDS 5  // 每段5秒
#define TOTAL_RECORD_SECONDS 75  // 总时长
#define RECORD_SEGMENTS 15        // 总段数
#define WM_RECORD_FINISHED WM_USER + 101 // 录制完成消息

// 音频缓冲区结构体
typedef struct {
	WAVEHDR header;
	BYTE* buffer;
} WAVE_BUFFER;

class MyInformation : public CDialogEx
{
	DECLARE_DYNAMIC(MyInformation)

public:
	MyInformation(CWnd* pParent = nullptr);
	virtual ~MyInformation();

	enum { IDD = IDD_DIALOG_INFOR };

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	DECLARE_MESSAGE_MAP()

	// 新增：处理录制完成消息
	afx_msg LRESULT OnRecordFinished(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnDrawBlack(WPARAM wParam, LPARAM lParam); // 新增
private:
	// 成员变量（显式指定类型，添加std::命名空间）
	CString m_strName;
	CEdit m_editName;
	CStatic m_picCtrl;
	std::thread m_faceThread;
	std::thread m_soundThread;
	cv::VideoCapture m_cap;

	// 线程安全状态（显式指定类型）
	std::atomic<bool> m_bFaceCapturing;
	std::atomic<bool> m_bSoundRecording;

	// 音频相关（显式指定类型）
	HWAVEIN m_hWaveIn;
	std::vector<WAVE_BUFFER> m_waveBuffers;
	std::vector<BYTE> m_recordData;
	CString m_wavSavePath;

	// 核心函数（显式指定返回值类型，参数类型）
	CString CheckDuplicateName(const CString& baseName, const CString& rootPath);
	bool CreateFolder(const CString& folderPath);
	bool WritePathToDB(const CString& type, const CString& userName, const CString& path);
	void CaptureFaceImages(const CString& folderName);
	void ShowFrameToPicture(const cv::Mat& frame);
	//void RecordAudio(const CString& folderName, int recordIndex, const CString& fullFolderPath);
	void RecordAudio(const CString& folderName, const CString& fullFolderPath);
	bool SaveWavFile(const CString& filePath, const std::vector<BYTE>& data);
	void DrawDialogBlack();
	// 静态音频回调（显式指定参数类型）
	static void CALLBACK WaveInProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2);

public:
	afx_msg void OnBnClickedButtonFacelogin();
	afx_msg void OnBnClickedButtonSoundlogin();
	afx_msg void OnBnClickedButtonOk();
	afx_msg LRESULT OnShowMessage(WPARAM wParam, LPARAM lParam);
};