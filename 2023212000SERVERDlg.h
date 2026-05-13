
// 2023212000SERVERDlg.h: 头文件
//

#pragma once
#include "CFILE1.h"
#include "MyInformation.h"
#include <afxsock.h>
#include <opencv2/opencv.hpp>
#include <thread>
#include <mutex>
#include <atomic>
#include <winsock2.h>
#include <errno.h> 
#include <mmsystem.h>
#include <cctype>           // isdigit
#include <cstdio>           // sprintf_s
#include <cstring>          // strtok/memset
#include <atlconv.h>        // CT2A/CStringA
#include <io.h> 
#include "afxdialogex.h"
#include <vector>
#include <ws2tcpip.h>
#include <chrono>
#include <algorithm>
#include <deque>  
#include <stdio.h>      // 标准IO函数（_fgetws/_wpopen）
#include <wchar.h>     // 宽字符处理
#include <tchar.h>     // MFC宽字符兼容
#include <filesystem>
#include <afxinet.h>
#include <sstream>
#include <afxdb.h>
// 音频相关（FFmpeg）
extern "C" {
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libswresample/swresample.h>
}
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
// 自定义消息（用于子线程通知主线程）
#define WM_CLIENT_CONNECTED (WM_USER + 1)    // 客户端连接成功
#define WM_VIDEO_STOPPED    (WM_USER + 2)    // 视频发送停止

// 新增定时器ID
#define ID_TIMER_OPENCV_SHOW 1003  // 新增：OpenCV 显示定时器

// 定义FFmpeg版本宏（避免API兼容问题）
#define AV_CODEC_FLAG_GLOBAL_HEADER (1 << 22)
#define FF_API_OLD_CHANNEL_LAYOUT 0
// 音频采集参数
#define BUFFER_SIZE_SOUND 3200
#define BUFFER_COUNT_SOUND 2

#define WM_AUDIO_PYTHON_SERVER_START_SUCCESS (WM_USER + 103)
#define WM_VOICE_DETECT_RESULT (WM_USER + 104) // 人声检测结果通知

// 常量定义
const int PORT = 8888;
const int I_WIDTH = 640;
const int I_HEIGHT = 480;

typedef struct {
	char riff[4];
	DWORD fileSize;
	char wave[4];
	char fmt[4];
	DWORD fmtSize;
	WORD audioFormat;
	WORD numChannels;
	DWORD sampleRate;
	DWORD byteRate;
	WORD blockAlign;
	WORD bitsPerSample;
	char data[4];
	DWORD dataSize;
} WavHeader;

// 全局数据库对象（保持原有逻辑）
extern CDatabase my_db;

// CMy2023212000SERVERDlg 对话框
class CMy2023212000SERVERDlg : public CDialogEx
{
// 构造
public:
	CMy2023212000SERVERDlg(CWnd* pParent = nullptr);	// 标准构造函数
	~CMy2023212000SERVERDlg();
// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_MY2023212000SERVER_DIALOG };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV 支持


// 实现
protected:
	HICON m_hIcon;

	// 生成的消息映射函数
	virtual BOOL OnInitDialog();
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()
	
public:
	CTime m_start_time;
	CTime m_end_time;
	CTime m_start_time_s;
	CTime m_end_time_s;
	afx_msg void OnBnClickedCancel();
	afx_msg void OnBnClickedButton1();
	afx_msg void OnBnClickedSave();
	// 自定义消息处理
	afx_msg LRESULT OnClientConnected(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnVideoStopped(WPARAM wParam, LPARAM lParam);
	afx_msg void OnTimer(UINT_PTR nIDEvent); // 核心定时器
private:
	CFILE1 cf1;
	MyInformation myinfo;
public:
	afx_msg void OnBnClickedSearch1();
	CString m_str_1;
	afx_msg void OnBnClickedChoose1();
	CEdit m_edit1;
	afx_msg void OnBnClickedSearch2();
	CString m_str_2;
	CEdit m_edit_2;
	afx_msg void OnBnClickedChoose2();
	afx_msg void OnBnClickedSaveSound();
	afx_msg void OnBnClickedStartSound();
	afx_msg void OnBnClickedButtonVideoEnd();
	CButton m_btnStartVideo;

	// TCP相关
	SOCKET m_serverSocket = INVALID_SOCKET;
	SOCKET m_clientSocket = INVALID_SOCKET;
	std::atomic<bool> m_bTcpRunning{ false };// TCP服务运行标记
	std::atomic<bool> m_bClientConnected{ false };// 客户端连接标记
	std::mutex m_mtxTcp;                    // TCP资源互斥锁
	// 替代TCP互斥锁，区分视频和音频，避免竞争导致的崩溃
	std::mutex m_mtxVideoTcp;  // 视频专用锁
	std::mutex m_mtxAudioTcp;  // 音频专用锁

	// 视频相关
	cv::VideoCapture m_cap;
	cv::VideoWriter m_wri_video;
	cv::Mat m_frame;
	std::atomic<bool> m_bVideoRunning{ false };// 视频运行标记
	std::mutex m_mtxFrame;                  // 帧数据互斥锁
	CString m_strVideoPath;                 // 视频保存路径
	CString m_strSoundPath;                 // 音频保存路径
	std::atomic<int> m_besent{ 0 };         // 发送字节数标记
	cv::Mat m_showFrame;  // 待显示的帧缓存

	// 方法
	void InitTcpServer(); // TCP监听
	void CleanupTcp();    // 清理TCP
	void StopVideo();     // 停止视频
	void SendVideoFrame();// 定时器视频发送函数
	// 定时器ID
	static const UINT ID_TIMER_VIDEO_SEND = 1001;
	static const UINT ID_TIMER_AUDIO_SEND = 1007;
	afx_msg void OnBnClickedButtonSoundEnd();

	// 音频相关（替换原有FFmpeg采集，改用winmm）
	std::atomic<bool> m_bAudioRunning{ false };
	HWAVEIN m_hWaveIn = nullptr;          // 音频输入设备句柄
	WAVEFORMATEX m_wfxAudio;              // 音频格式
	char* m_audioBuffers[BUFFER_COUNT_SOUND]; // 改为指针数组
	WAVEHDR m_waveHeaders[BUFFER_COUNT_SOUND]; // 缓冲区头
	FILE* m_pAudioFile = nullptr;         // WAV文件句柄
	DWORD m_totalAudioDataSize = 0;       // 音频数据总大小

	// FFmpeg音频编码相关
	AVCodecContext* m_pAudioEncCtx = nullptr; // 音频编码器上下文
	SwrContext* m_pSwrCtx = nullptr;          // 重采样上下文
	AVFrame* m_pAudioFrame = nullptr;         // 音频帧
	AVPacket* m_pAudioPkt = nullptr;          // 音频包

	// 音频方法
	bool InitAudioCapture();    // 初始化音频采集
	void StopAudio();           // 停止音频
	static void CALLBACK WaveInProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2);
	static void InitWavHeader(WavHeader* header, WAVEFORMATEX* wfx, DWORD dataSize);

	static const uint8_t PACKET_VIDEO = 0x01;  // 视频包标识
	static const uint8_t PACKET_AUDIO = 0x02;   // 音频包标识
	static const uint8_t PACKET_VOICE_DETECT = 0x03;
	static const uint32_t PACKET_MAGIC = 0x12345678; // 包魔数
	CButton m_btnAudioStart;
	afx_msg void OnBnClickedButtonInformation();
	CIPAddressCtrl my_IP_sender;
	CString m_strLocalIP;
	in_addr m_localInAddr;
	void GetLocalIP();
};

extern CMy2023212000SERVERDlg* pMainDlg;
