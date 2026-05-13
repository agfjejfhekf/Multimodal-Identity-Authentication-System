
// 2023212000CLIENTDlg.h: 头文件
//

#pragma once
// 第一步：补宏冲突屏蔽（新增）
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

// 新增：两个Python服务的端口定义
#define PORT_LBPH 8000    // LBPH算法服务端口
#define PORT_ARCFACE 8001 // ArcFace算法服务端口

// 新增：人声服务端口定义（与Python脚本对应）
#define PORT_ECAPA_TDNN 8002  // ECAPA-TDNN服务端口
#define PORT_HUBERT_SV  8003  // Hubert-SV服务端口

// 新增：人声识别自定义消息（与人脸识别区分）
#define WM_VOICE_DETECT_RESULT (WM_USER + 202)  // 人声检测结果
#define WM_VOICE_SERVER_START_SUCCESS (WM_USER + 204) // 人声服务启动成功

// 第二步：补核心头文件（新增）
#include <cctype>           // isdigit
#include <cstdio>           // sprintf_s
#include <cstring>          // strtok/memset
#include <atlconv.h>        // CT2A/CStringA
#include <io.h> 
#include "afxdialogex.h"
#include <opencv2/opencv.hpp>
#include <winsock2.h>
#include <thread>
#include <mutex>
#include <atomic>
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

#include "My_Figure.h"
#pragma comment(lib, "ws2_32.lib")

// 新增音频相关FFmpeg头文件
extern "C" {
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

// 常量定义
extern const char* const SERVER_IP;  // 声明（不定义）
extern const int PORT;               // 匹配发送端端口
extern const int BUFFER_SIZE;
extern const int I_WIDTH;
extern const int I_HEIGHT;

// 算法类型枚举（简化选择逻辑）
enum class FaceAlgorithm {
	LBPH,
	ArcFace,
	None
};

// 人脸信息结构体（新增算法类型、框颜色）
struct FaceRect {
	int x, y, w, h;
	CString name;
	float confidence;
	CString algorithm_type; // 算法类型（haar_lbph/onnx_ArcFace）
	CString color;          // 框颜色（格式："(0,255,0)"）
};

// 新增：分算法缓存人脸结果
struct FaceResultCache {
	std::vector<FaceRect> lbphResult;    // LBPH算法结果
	std::vector<FaceRect> arcfaceResult; // ArcFace算法结果
};

struct CaptureInfo {
	CString name;       // 识别姓名
	int count;          // 抓图序号
	CTime timestamp;    // 时间戳（用于数据库）
	//std::chrono::steady_clock::time_point last_capture_time; // 用于间隔控制
	std::chrono::steady_clock::time_point last_capture_time = std::chrono::steady_clock::now();
};

// 新增：人声算法类型枚举
enum class VoiceAlgorithm {
	ECAPA_TDNN,  // ECAPA-TDNN算法
	Hubert_SV,   // Hubert-SV算法
	None         // 未选择
};

// 1. 修改VoiceResult结构体，新增特征向量字段
struct VoiceResult {
	bool is_human;       // 是否为人声
	std::string speaker; // 说话人名称
	float confidence;    // 置信度
	std::string algorithm_type; // 算法类型（ecapa_tdnn/hubert_sv）
	std::string voice_feature;  // 新增：声纹特征向量字符串
};

// 2. 新增人声捕获信息结构体（模仿人脸CaptureInfo）
struct VoiceCaptureInfo {
	CString name;       // 说话人姓名
	int count;          // 捕获序号（1-5）
	CTime timestamp;    // 时间戳（用于数据库）
	std::chrono::steady_clock::time_point last_capture_time = std::chrono::steady_clock::now();
};

// WavHeader结构体（与服务端一致）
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

// 自定义消息（子线程通知主线程）
#define WM_VIDEO_RECV_START (WM_USER + 1)   // 视频接收开始
#define WM_VIDEO_RECV_STOP  (WM_USER + 2)   // 视频接收停止
#define WM_CONNECT_SUCCESS  (WM_USER + 3)   // TCP连接成功
#define WM_CONNECT_FAILED   (WM_USER + 4)   // TCP连接失败
#define WM_AUDIO_RECV_STOP (WM_USER + 5)       // 音频接收停止
#define WM_FACE_RESULT (WM_USER + 101)
#define WM_CAPTURE_FACE (WM_USER + 200)
#define WM_VOICE_RESULT (WM_USER + 201)  

// CMy2023212000CLIENTDlg 对话框
class CMy2023212000CLIENTDlg : public CDialogEx
{
	// 构造
public:
	CMy2023212000CLIENTDlg(CWnd* pParent = nullptr);	// 标准构造函数
	virtual ~CMy2023212000CLIENTDlg();
	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_MY2023212000CLIENT_DIALOG };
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
	afx_msg void OnBnClickedTransportVideo();
	afx_msg void OnBnClickedCancel();
	afx_msg void OnBnClickedButtonSoundtransport();

	// 自定义消息处理
	afx_msg LRESULT OnVideoRecvStart(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnVideoRecvStop(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnConnectSuccess(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnConnectFailed(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnPythonServerStartSuccess(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnCaptureFace(WPARAM, LPARAM);
	afx_msg LRESULT OnAlgModeUpdate(WPARAM wParam, LPARAM lParam);
	//测试用
	LRESULT OnRecvZeroFrame(WPARAM, LPARAM);

	afx_msg void OnTimer(UINT_PTR nIDEvent);
	// TCP相关
	SOCKET m_clientSocket = INVALID_SOCKET;

	std::mutex m_mtxTcp; // Socket操作锁
	std::atomic<bool> m_bTcpConnected{ false }; // TCP连接状态
	std::atomic<bool> m_bVideoReceiving{ false };// 视频接收状态
	std::atomic<bool> m_bForceQuitRecv{ false };
	std::atomic<bool> m_bRecvThreadRunning{ false };
	std::mutex m_mtxState;					   // 状态互斥锁
	std::mutex m_mtxFrame;                      // 帧数据互斥锁
	cv::Mat m_frame;                            // 接收的视频帧
	bool m_bWinsockInit = false;
	bool m_bWindowCreated = false;
	CImage m_videoImage;         // 存储视频帧的MFC图像
	CRect m_rectVideo;           // 控件矩形区域

	// 辅助方法
	void InitWinsock();                         // 初始化Winsock
	void ConnectToServer();                     // 连接服务器（后台线程）
	void StopVideoRecv();                       // 停止视频接收（保留TCP）
	void CleanupTcp();                          // 清理TCP资源
	void ShowVideoFrame();                      // 定时器显示帧
	void StartRecvThread();                     // 启动接收线程
	void DrawBlackFrame();                      // 绘制黑帧
	// 定时器ID
	static const UINT ID_TIMER_VIDEO_SHOW = 2001;
	afx_msg void OnBnClickedButtonConnect();
	CStatic m_staticVideo;

	std::atomic<bool> m_bAudioPlaying{ false };  // 音频播放标记
	AVCodecContext* m_pAudioCodecCtx = nullptr;  // 音频解码上下文
	SwrContext* m_pSwrCtx = nullptr;            // 音频重采样上下文
	AVFrame* m_pAudioFrame = nullptr;           // 音频帧
	AVPacket* m_pAudioPkt = nullptr;            // 音频包
	HWAVEOUT m_hWaveOut = nullptr;               // Windows音频输出设备
	WAVEFORMATEX m_wfx;                         // 音频格式
	std::mutex m_mtxAudioQueue;
	std::deque<WAVEHDR*> m_audioQueue;  // 把queue改成deque
	static const int MAX_AUDIO_QUEUE = 5;      // 保留队列上限
	static const uint32_t PACKET_MAGIC = 0x12345678;  //魔帧头标识
	static const uint8_t PACKET_VIDEO = 0x01;   //视频包标识
	static const uint8_t PACKET_AUDIO = 0x02;   //音频包标识
	static const uint8_t PACKET_VOICE_DETECT = 0x03; // 人声检测结果包标识（和发送端完全一致）

	// 音频方法
	bool InitAudioPlay();                       // 初始化音频播放
	void DecodeAudioData(char* pData, int len); // 解码音频数据
	void StopAudioPlay();                       // 停止音频播放

	// 人脸识别相关
	//void CallPythonServer(cv::Mat& frame);      // 调用Python人脸识别服务
	// 字符串分割工具
	//std::vector<int> SplitStringToInt(CString str, TCHAR delimiter);
	std::vector<CString> SplitString(CString str, TCHAR delimiter);
	afx_msg void OnBnClickedButtonFaceHaar();
	afx_msg LRESULT OnFaceResult(WPARAM wParam, LPARAM lParam);

	bool m_bFaceDetectEnabled = false;          // 人脸检测开关
	std::vector<FaceRect> m_faceRectsCache;     // 人脸坐标缓存
	std::thread m_pythonServerThread;           // Python服务线程
	bool m_bPythonServerRunning = false;        // Python服务运行状态
	std::chrono::steady_clock::time_point m_lastDetectTime; // 最后检测时间
	CIPAddressCtrl IP_To_Connect;
	char* GetIPFromCtrl();
	std::map<CString, CaptureInfo> m_captureMap; // 按姓名记录抓图信息
	std::mutex m_mtxCapture;                     // 抓图同步锁
	const int MAX_CAPTURE_COUNT = 5;             // 最大抓图数量
	CDatabase m_db;                              // 客户端数据库对象
	const CString saveDir = _T("C:\\Users\\luhao\\Desktop\\DataOnMfc\\pic_catch");
	void ProcessQualifiedFace();   //人脸抓图处理
	std::vector<uchar> CImageToBytes(CImage& img);
	CEdit m_figure_audio;
	DWORD m_dwPythonPid = 0;
	DWORD m_dwLbphPid = 0;    // LBPH进程ID
	DWORD m_dwArcfacePid = 0; // ArcFace进程ID
	// 人声检测结果缓存+线程锁
	std::string m_voiceInfo;                     // 原始人声结果字符串
	std::mutex m_mtxVoice;                       // 线程安全锁
	// 自定义消息声明（确保已添加）
	afx_msg LRESULT OnVoiceResult(WPARAM wParam, LPARAM lParam);

	// 声明异步指令发送函数
	bool SendAlgorithmModeCmd(const CString& mode);
	// 单选按钮选中状态变量（记录当前选的算法）
	CString m_strCurrentAlgo;
	afx_msg void OnBnClickedButtonMyface1();
	afx_msg void OnBnClickedButtonMyface2();
	afx_msg void OnBnClickedButtonMyswitch();
	// 启动两个Python服务
	void StartLbphPythonServer();
	void StartArcfacePythonServer();
	// 停止两个Python服务
	void StopLbphPythonServer();
	void StopArcfacePythonServer();
	// 异步调用指定算法的Python服务
	void AsyncDetectFaceByAlgorithm(cv::Mat& frame, FaceAlgorithm algo);
	FaceResultCache m_faceResultCache;  // 分算法缓存结果
	std::mutex m_mtxFaceCache;          // 缓存锁
	FaceAlgorithm m_selectedAlgorithm;  // 当前选中的算法
	std::thread m_lbphServerThread;     // LBPH服务线程
	std::thread m_arcfaceServerThread;  // ArcFace服务线程
	bool m_bLbphServerRunning = false;  // LBPH服务状态
	bool m_bArcfaceServerRunning = false;// ArcFace服务状态
	afx_msg void OnBnClickedButtonTdnn();
	afx_msg void OnBnClickedButtonHubert();
	afx_msg void OnBnClickedButtonSwitchaudio();
	afx_msg void OnBnClickedButtonAudiofigure();

	// 人声算法状态
	VoiceAlgorithm m_selectedVoiceAlgo; // 当前选中的人声算法
	bool m_bVoiceDetectEnabled;         // 人声检测开关
	std::mutex m_mtxVoiceCache;         // 人声结果缓存锁
	VoiceResult m_voiceResultCache;     // 人声结果缓存

	// 人声Python服务相关
	std::thread m_ecapaServerThread;    // ECAPA-TDNN服务线程
	std::thread m_hubertServerThread;   // Hubert-SV服务线程
	bool m_bEcapaServerRunning;         // ECAPA-TDNN服务运行状态
	bool m_bHubertServerRunning;        // Hubert-SV服务运行状态
	DWORD m_dwEcapaPid;                 // ECAPA-TDNN进程ID
	DWORD m_dwHubertPid;                // Hubert-SV进程ID
	std::chrono::steady_clock::time_point m_lastVoiceDetectTime; // 最后人声检测时间

	// 人声算法核心函数声明
	void StartEcapaTdnnPythonServer();  // 启动ECAPA-TDNN Python服务
	void StartHubertSvPythonServer();   // 启动Hubert-SV Python服务
	void StopEcapaTdnnPythonServer();   // 停止ECAPA-TDNN服务
	void StopHubertSvPythonServer();    // 停止Hubert-SV服务
	void AsyncDetectVoiceByAlgorithm(char* pcmData, int dataLen, VoiceAlgorithm algo); // 异步检测人声
	void ProcessVoiceResult(const VoiceResult& result); // 处理人声检测结果
	std::vector<uchar> PCMToBytes(char* pcmData, int dataLen); // PCM转二进制（用于HTTP传输）
	// 人声结果消息处理
	afx_msg LRESULT OnVoiceDetectResult(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnVoiceServerStartSuccess(WPARAM wParam, LPARAM lParam);
	afx_msg void OnBnClickedButtonFinalFig();
	CEdit m_final_figure;

	// 人声捕获相关（模仿人脸）
	std::map<CString, VoiceCaptureInfo> m_voiceCaptureMap; // 按说话人记录抓图信息
	std::mutex m_mtxVoiceCapture;                           // 人声抓图同步锁
	const int MAX_VOICE_CAPTURE_COUNT = 5;                  // 最大人声捕获数量
	// 新增：处理人声数据库录入的函数声明
	void ProcessQualifiedVoice();
	afx_msg LRESULT OnVoiceCapture(WPARAM wParam, LPARAM lParam);

	// 多模态融合相关
	bool m_bShowFusionResult = false; // 融合结果显示标记（点击切换）
	const float FACE_WEIGHT = 0.6f;    // 人脸置信度权重
	const float VOICE_WEIGHT = 0.4f;   // 人声置信度权重
	// 辅助函数声明
	float NormalizeFaceConfidence(float conf, FaceAlgorithm algo); // 人脸置信度归一化
	float NormalizeVoiceConfidence(float conf, VoiceAlgorithm algo); // 人声置信度归一化
	std::pair<CString, float> CalculateFusionResult(); // 计算融合结果

	std::vector<char> m_audioCache;
    std::mutex m_mtxAudioCache;
	CString UTF8ToCString(const std::string& utf8Str);
};
