// 2023212000CLIENTDlg.cpp: 实现文件
//

#include "pch.h"
#include "framework.h"
#include "2023212000CLIENT.h"
#include "2023212000CLIENTDlg.h"
#include "afxdialogex.h"
#include "cvinit.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

//const char* const SERVER_IP = "127.0.0.1";
const int PORT = 8888;          // 匹配发送端端口
const int BUFFER_SIZE = 65536;
const int I_WIDTH = 640;
const int I_HEIGHT = 480;
bool face1;
bool face2;
// 用于应用程序“关于”菜单项的 CAboutDlg 对话框

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	// 实现
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(IDD_ABOUTBOX)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()


// CMy2023212000CLIENTDlg 对话框



CMy2023212000CLIENTDlg::CMy2023212000CLIENTDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_MY2023212000CLIENT_DIALOG, pParent)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

CMy2023212000CLIENTDlg::~CMy2023212000CLIENTDlg() // 自定析构函数
{ 
	CleanupTcp();  // 清理TCP资源
	//StopPythonServer(); // 停止Python人脸服务
	StopLbphPythonServer();    // 停止LBPH服务
	StopArcfacePythonServer(); // 停止ArcFace服务
	// 停止人声服务
	StopEcapaTdnnPythonServer();
	StopHubertSvPythonServer();
}     

void CMy2023212000CLIENTDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_STATIC_VIDEO, m_staticVideo);
	DDX_Control(pDX, IDC_IPADDRESS_IPTOCONNECT, IP_To_Connect);
	DDX_Control(pDX, IDC_EDIT_FIGURE_SOUND_NAME, m_figure_audio);

	DDX_Control(pDX, IDC_EDIT_FINAL_FIGURE, m_final_figure);
}

BEGIN_MESSAGE_MAP(CMy2023212000CLIENTDlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_BN_CLICKED(IDC_TRANSPORT_VIDEO, &CMy2023212000CLIENTDlg::OnBnClickedTransportVideo)
	ON_BN_CLICKED(IDCANCEL, &CMy2023212000CLIENTDlg::OnBnClickedCancel)
	ON_BN_CLICKED(IDCANCEL, &CMy2023212000CLIENTDlg::OnBnClickedCancel)
	ON_BN_CLICKED(IDC_BUTTON_SOUNDTRANSPORT, &CMy2023212000CLIENTDlg::OnBnClickedButtonSoundtransport)
	// 自定义消息映射
	ON_MESSAGE(WM_VIDEO_RECV_START, &CMy2023212000CLIENTDlg::OnVideoRecvStart)
	ON_MESSAGE(WM_VIDEO_RECV_STOP, &CMy2023212000CLIENTDlg::OnVideoRecvStop)
	ON_MESSAGE(WM_CONNECT_SUCCESS, &CMy2023212000CLIENTDlg::OnConnectSuccess)
	ON_MESSAGE(WM_CONNECT_FAILED, &CMy2023212000CLIENTDlg::OnConnectFailed)
	ON_WM_TIMER() // 新增
	ON_BN_CLICKED(IDC_BUTTON_CONNECT, &CMy2023212000CLIENTDlg::OnBnClickedButtonConnect)

	//测试用
	ON_MESSAGE(WM_USER + 100, &CMy2023212000CLIENTDlg::OnRecvZeroFrame)   //提示接收到空帧

	ON_BN_CLICKED(IDC_BUTTON_FACE_HAAR, &CMy2023212000CLIENTDlg::OnBnClickedButtonFaceHaar)
	ON_MESSAGE(WM_FACE_RESULT, &CMy2023212000CLIENTDlg::OnFaceResult)    //人脸识别结果处理
	ON_MESSAGE(WM_USER + 102, &CMy2023212000CLIENTDlg::OnPythonServerStartSuccess)
	ON_MESSAGE(WM_CAPTURE_FACE, &CMy2023212000CLIENTDlg::OnCaptureFace)

	ON_MESSAGE(WM_VOICE_RESULT, &CMy2023212000CLIENTDlg::OnVoiceResult) // 人声结果更新
	ON_MESSAGE(WM_USER + 103, &CMy2023212000CLIENTDlg::OnAlgModeUpdate)
	ON_BN_CLICKED(IDC_BUTTON_MYFACE1, &CMy2023212000CLIENTDlg::OnBnClickedButtonMyface1)
	ON_BN_CLICKED(IDC_BUTTON_MYFACE2, &CMy2023212000CLIENTDlg::OnBnClickedButtonMyface2)
	ON_BN_CLICKED(IDC_BUTTON_MYSWITCH, &CMy2023212000CLIENTDlg::OnBnClickedButtonMyswitch)
	ON_BN_CLICKED(IDC_BUTTON_TDNN, &CMy2023212000CLIENTDlg::OnBnClickedButtonTdnn)
	ON_BN_CLICKED(IDC_BUTTON_HUBERT, &CMy2023212000CLIENTDlg::OnBnClickedButtonHubert)
	ON_BN_CLICKED(IDC_BUTTON_SWITCHAUDIO, &CMy2023212000CLIENTDlg::OnBnClickedButtonSwitchaudio)
	ON_BN_CLICKED(IDC_BUTTON_AUDIOFIGURE, &CMy2023212000CLIENTDlg::OnBnClickedButtonAudiofigure)
	ON_BN_CLICKED(IDC_BUTTON_FINAL_FIG, &CMy2023212000CLIENTDlg::OnBnClickedButtonFinalFig)
	ON_MESSAGE(WM_VOICE_DETECT_RESULT, &CMy2023212000CLIENTDlg::OnVoiceDetectResult) // 新增这行
	ON_MESSAGE(WM_VOICE_DETECT_RESULT + 1, &CMy2023212000CLIENTDlg::OnVoiceCapture)
END_MESSAGE_MAP()

// 新增：UI通知消息处理（主线程执行，避免跨线程操作）
LRESULT CMy2023212000CLIENTDlg::OnAlgModeUpdate(WPARAM wParam, LPARAM lParam)
{
	CString msg = (LPCTSTR)lParam;
	AfxMessageBox(msg);
	return 0;
}


LRESULT CMy2023212000CLIENTDlg::OnRecvZeroFrame(WPARAM, LPARAM)
{
	//AfxMessageBox(_T("接收端已收到发送端的0帧（停止帧）！"));
	return 0;
}

// CMy2023212000CLIENTDlg 消息处理程序

BOOL CMy2023212000CLIENTDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 将“关于...”菜单项添加到系统菜单中。

	// IDM_ABOUTBOX 必须在系统命令范围内。
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// 设置此对话框的图标。  当应用程序主窗口不是对话框时，框架将自动
	//  执行此操作
	SetIcon(m_hIcon, TRUE);			// 设置大图标
	SetIcon(m_hIcon, FALSE);		// 设置小图标

	// TODO: 在此添加额外的初始化代码
	if (m_db.Open(_T("cvresource")))//打开ODBC数据源驱动配置的用户DNS名称，返回值TRUE则表示正确连接上
	{
	AfxMessageBox(_T("OpenGauss数据库连接成功！"));
	}
	else
	{
		AfxMessageBox(_T("数据库连接失败，请检查虚拟机Opengauss是否运行或者ODBC驱动是否配置正确！")); 
	}
	IP_To_Connect.SetAddress(192, 168, 1, 104);
	InitWinsock();
	SetTimer(ID_TIMER_VIDEO_SHOW, 33, NULL);

	// 强制设置Picture Control为640x480（避免尺寸不匹配）
	CRect rectVideo;
	m_staticVideo.GetWindowRect(&rectVideo);
	ScreenToClient(&rectVideo);
	rectVideo.right = rectVideo.left + 640;
	rectVideo.bottom = rectVideo.top + 480;
	m_staticVideo.MoveWindow(rectVideo);
	// 新增：初始化检测时间
	m_lastDetectTime = std::chrono::steady_clock::now();

	// ========== 人脸算法初始化 ==========
	// 启动LBPH服务
	if (!m_bLbphServerRunning)
	{
		StartLbphPythonServer();
		std::this_thread::sleep_for(std::chrono::seconds(1)); // 等待启动
		if (m_bLbphServerRunning)
		{
			TRACE(_T("LBPH Python服务启动成功\n"));
		}
		else
		{
			AfxMessageBox(_T("LBPH Python服务启动失败！"));
		}
	}

	// 启动ArcFace服务
	if (!m_bArcfaceServerRunning)
	{
		StartArcfacePythonServer();
		std::this_thread::sleep_for(std::chrono::seconds(1)); // 等待启动
		if (m_bArcfaceServerRunning)
		{
			TRACE(_T("ArcFace Python服务启动成功\n"));
		}
		else
		{
			AfxMessageBox(_T("ArcFace Python服务启动失败！"));
		}
	}

	// 默认选中LBPH算法
	m_selectedAlgorithm = FaceAlgorithm::LBPH;
	CButton* pBtnSound2 = (CButton*)GetDlgItem(IDC_BUTTON_SOUND2);
	if (pBtnSound2) pBtnSound2->SetCheck(BST_CHECKED);

	// ========== 人声算法初始化 ==========
	// 默认选中ECAPA-TDNN算法
	m_selectedVoiceAlgo = VoiceAlgorithm::ECAPA_TDNN;
	m_bVoiceDetectEnabled = false;
	m_lastVoiceDetectTime = std::chrono::steady_clock::now();

	// 启动ECAPA-TDNN服务
	if (!m_bEcapaServerRunning)
	{
		StartEcapaTdnnPythonServer();
		std::this_thread::sleep_for(std::chrono::seconds(1)); // 等待启动
		if (m_bEcapaServerRunning)
		{
			TRACE(_T("ECAPA-TDNN Python服务启动成功\n"));
		}
		else
		{
			AfxMessageBox(_T("ECAPA-TDNN Python服务启动失败！"));
		}
	}

	// 启动Hubert-SV服务
	if (!m_bHubertServerRunning)
	{
		StartHubertSvPythonServer();
		std::this_thread::sleep_for(std::chrono::seconds(1)); // 等待启动
		if (m_bHubertServerRunning)
		{
			TRACE(_T("Hubert-SV Python服务启动成功\n"));
		}
		else
		{
			AfxMessageBox(_T("Hubert-SV Python服务启动失败！"));
		}
	}

	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

// 2023212000CLIENTDlg.cpp 中实现
char* CMy2023212000CLIENTDlg::GetIPFromCtrl()
{
	BYTE n1, n2, n3, n4;
	// 从IP控件读取4个字节的IP段
	if (!IP_To_Connect.GetAddress(n1, n2, n3, n4)) {
		AfxMessageBox(_T("请输入有效的IP地址！"));
		return nullptr;
	}

	// 拼接为点分十进制字符串（如 "192.168.1.104"）
	char* szIP = new char[16]; // IPv4最多15个字符 + 结束符
	sprintf_s(szIP, 16, "%d.%d.%d.%d", n1, n2, n3, n4);
	return szIP;
}

// 初始化Winsock
void CMy2023212000CLIENTDlg::InitWinsock()
{
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0) {
		m_bWinsockInit = true; // 新增
	}
	else {
		// 新增错误码
		AfxMessageBox(_T("Winsock初始化失败！"));
	}
}

// 定时器消息
void CMy2023212000CLIENTDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == ID_TIMER_VIDEO_SHOW)
		ShowVideoFrame();
	CDialogEx::OnTimer(nIDEvent);
}

void CMy2023212000CLIENTDlg::DrawBlackFrame()
{
	// 加锁清空视频帧缓存，避免绘制时读取到旧帧
	{
		std::lock_guard<std::mutex> guard(m_mtxFrame);
		m_frame.release();
	}

	// 1. 销毁旧图像，避免内存泄漏
	m_videoImage.Destroy();

	// 2. 创建640x480的24位RGB纯黑图像
	if (!m_videoImage.Create(640, 480, 24)) {
		AfxMessageBox(_T("创建黑帧失败！"));
		return;
	}

	// 3. 填充纯黑色（RGB: 0,0,0）
	uchar* pBits = (uchar*)m_videoImage.GetBits();
	int nPitch = m_videoImage.GetPitch();
	// 逐行填充：每个像素3字节（R=0, G=0, B=0）
	for (int y = 0; y < 480; y++) {
		memset(pBits + y * nPitch, 0, 640 * 3);
	}

	// 4. 强制绘制到Picture Control
	CDC* pDC = m_staticVideo.GetDC();
	if (pDC) {
		CRect rect;
		m_staticVideo.GetClientRect(&rect);
		// 直接绘制（不拉伸，避免错位）
		m_videoImage.BitBlt(pDC->GetSafeHdc(), 0, 0, SRCCOPY);
		m_staticVideo.ReleaseDC(pDC);
	}

	// 5. 强制刷新控件，确保黑帧立即显示
	m_staticVideo.RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
}

void CMy2023212000CLIENTDlg::StartRecvThread()
{
	m_bRecvThreadRunning = true;
	m_bForceQuitRecv = false;

	SOCKET localSocket = m_clientSocket;
	if (localSocket == INVALID_SOCKET) {
		m_bRecvThreadRunning = false;
		return;
	}

	u_long mode = 1;
	ioctlsocket(localSocket, FIONBIO, &mode);

	while (true) {
		if (m_bForceQuitRecv || !m_bTcpConnected || localSocket == INVALID_SOCKET) {
			break;
		}

		// ========== 步骤1：读取4字节魔数（核心防粘包） ==========
		uint32_t magicNet = 0;
		int ret = recv(localSocket, (char*)&magicNet, sizeof(magicNet), 0);
		if (ret == SOCKET_ERROR) {
			int err = WSAGetLastError();
			if (err == WSAEWOULDBLOCK) {
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				continue;
			}
			// 断连处理
			m_bVideoReceiving = false;
			m_bAudioPlaying = false;
			m_bTcpConnected = false;
			::PostMessage(m_hWnd, WM_VIDEO_RECV_STOP, 2, 0);
			::PostMessage(m_hWnd, WM_AUDIO_RECV_STOP, 0, 0);
			break;
		}
		else if (ret == 0) {
			// 服务端断开
			m_bVideoReceiving = false;   
			m_bAudioPlaying = false;
			m_bTcpConnected = false;
			::PostMessage(m_hWnd, WM_VIDEO_RECV_STOP, 2, 0);
			::PostMessage(m_hWnd, WM_AUDIO_RECV_STOP, 0, 0);
			break;
		}

		// 校验魔数（不匹配则跳过）
		uint32_t magic = ntohl(magicNet);
		if (magic != PACKET_MAGIC) {
			continue;
		}

		// ========== 步骤2：读取1字节包类型 ==========
		uint8_t pktType = 0;
		ret = recv(localSocket, (char*)&pktType, sizeof(pktType), 0);
		if (ret <= 0) {
			if (ret == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				continue;
			}
			break;
		}

		// ========== 步骤3：读取4字节长度 ==========
		int frameSizeNet = 0;
		ret = recv(localSocket, (char*)&frameSizeNet, sizeof(int), 0);
		if (ret <= 0) {
			if (ret == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				continue;
			}
			break;
		}
		int frameSize = ntohl(frameSizeNet);

		// ========== 步骤4：处理停止包（长度0） ==========
		if (frameSize == 0) {
			if (pktType == PACKET_VIDEO) {
				// 触发原有黑帧逻辑
				m_bVideoReceiving = false;
				{
					std::lock_guard<std::mutex> guard(m_mtxFrame);
					m_frame.release();
				}
				::PostMessage(m_hWnd, WM_VIDEO_RECV_STOP, 0, 0);
				::PostMessage(m_hWnd, WM_USER + 100, 0, 0); // 提示收到0帧
			}
			else if (pktType == PACKET_AUDIO) {
				// 音频停止
				m_bAudioPlaying = false;
				StopAudioPlay();
				::PostMessage(m_hWnd, WM_AUDIO_RECV_STOP, 0, 0);
			}
			continue;
		}

		// 校验有效长度
		if (frameSize < 0 || frameSize > 2 * 1024 * 1024) {
			continue;
		}

		// ========== 步骤5：接收数据内容 ==========
		std::vector<uchar> buffer(frameSize);
		int totalRead = 0;
		bool isFrameComplete = true;
		while (totalRead < frameSize && !m_bForceQuitRecv && localSocket != INVALID_SOCKET) {
			ret = recv(localSocket, (char*)&buffer[totalRead], frameSize - totalRead, 0);
			if (ret == SOCKET_ERROR) {
				if (WSAGetLastError() == WSAEWOULDBLOCK) {
					std::this_thread::sleep_for(std::chrono::milliseconds(1));
					continue;
				}
				isFrameComplete = false;
				break;
			}
			totalRead += ret;
		}

		// ========== 步骤6：按类型解析 ==========
		if (isFrameComplete && totalRead == frameSize) {
			if (pktType == PACKET_VIDEO) {
				// 视频包：解码显示（保留原有逻辑）
				cv::Mat frame = cv::imdecode(buffer, cv::IMREAD_COLOR);
				if (!frame.empty()) {
					std::lock_guard<std::mutex> guard(m_mtxFrame);
					m_frame = frame;
					m_bVideoReceiving = true;
				}
			}
			else if (pktType == PACKET_AUDIO) {
				// 音频包：播放（保留原有逻辑）
				if (m_bAudioPlaying) {
					char* audioBuf = new char[frameSize];
					memcpy(audioBuf, buffer.data(), frameSize);
					DecodeAudioData(audioBuf, frameSize);
					delete[] audioBuf;
				}
			}
		}
	}

	// 线程退出清理
	if (localSocket != INVALID_SOCKET) {
		u_long mode = 0;
		ioctlsocket(localSocket, FIONBIO, &mode);
	}
	m_bRecvThreadRunning = false;
	m_bVideoReceiving = false;
	m_bAudioPlaying = false;
}


void CMy2023212000CLIENTDlg::ConnectToServer()
{
	if (!m_bWinsockInit) {
		::PostMessage(m_hWnd, WM_CONNECT_FAILED, WSAENOTSOCK, 0);
		return;
	}
	std::lock_guard<std::mutex> sockGuard(m_mtxTcp); // Socket操作锁
	// 关闭旧连接
	if (m_clientSocket != INVALID_SOCKET) {
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
	}

	m_clientSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (m_clientSocket == INVALID_SOCKET)
	{
		::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
		return;
	}

	// Socket配置
	int opt = 1;
	setsockopt(m_clientSocket, IPPROTO_TCP, TCP_NODELAY, (const char*)&opt, sizeof(opt));
	DWORD timeout = 5000;
	setsockopt(m_clientSocket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
	setsockopt(m_clientSocket, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));

	// 连接服务器
	sockaddr_in serverAddr{};
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(PORT);

	// ========== 核心修改：读取控件IP ==========
	char* szIP = GetIPFromCtrl();
	if (szIP == nullptr) {
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
		::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
		return;
	}
	// 将控件IP转为网络字节序
	if (inet_pton(AF_INET, szIP, &serverAddr.sin_addr) != 1) {
		AfxMessageBox(_T("IP地址格式错误！"));
		delete[] szIP;
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
		::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
		return;
	}
	delete[] szIP; // 释放临时IP字符串

	if (connect(m_clientSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR)
	{
		::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
		return;
	}

	// 连接成功：启动接收线程（复用封装的函数）
	m_bTcpConnected = true;
	m_bVideoReceiving = true;
	if (!m_bRecvThreadRunning) {
		std::thread recvThread([this]() {
			StartRecvThread();
			});
		recvThread.detach();
	}

	::PostMessage(m_hWnd, WM_CONNECT_SUCCESS, 0, 0);
	::PostMessage(m_hWnd, WM_VIDEO_RECV_START, 0, 0);
}

void CMy2023212000CLIENTDlg::ShowVideoFrame()
{
	if (!m_bVideoReceiving || !m_bTcpConnected)
	{
		return;
	}

	cv::Mat frameCopy;
	{
		std::lock_guard<std::mutex> guard(m_mtxFrame);
		if (m_frame.empty()) return;
		frameCopy = m_frame.clone();
	}

	try
	{
		// 1. 缩放帧到640x480（和你原来一致）
		cv::resize(frameCopy, frameCopy, cv::Size(640, 480));
		cv::Mat bgrFrame = frameCopy;

		// 人脸检测逻辑（保留算法切换，不修改）
		if (m_bFaceDetectEnabled)
		{
			auto now = std::chrono::steady_clock::now();
			auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastDetectTime).count();
			if (elapsed >= 300)
			{
				AsyncDetectFaceByAlgorithm(bgrFrame, m_selectedAlgorithm);
				m_lastDetectTime = now;
			}

			// 获取当前选中算法的结果（保留算法切换）
			std::vector<FaceRect> localRects;
			{
				std::lock_guard<std::mutex> guard(m_mtxFaceCache);
				if (m_selectedAlgorithm == FaceAlgorithm::LBPH)
				{
					localRects = m_faceResultCache.lbphResult;
				}
				else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace)
				{
					localRects = m_faceResultCache.arcfaceResult;
				}
			}

			// 绘制人脸框（新增：按算法类型设置默认框色）
			for (const auto& rect : localRects)
			{
				// ========== 新增核心逻辑 ==========
				// 根据选中算法设置默认框色：LBPH红，ArcFace绿
				cv::Scalar faceColor;
				if (m_selectedAlgorithm == FaceAlgorithm::LBPH) {
					faceColor = cv::Scalar(0, 0, 255); // LBPH - 红色
				}
				else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace) {
					faceColor = cv::Scalar(0, 255, 0); // ArcFace - 绿色
				}
				else {
					faceColor = cv::Scalar(0, 0, 255); // 默认红色
				}
				// ========== 新增结束 ==========

				// 原有自定义颜色解析逻辑（优先级高于默认色）
				CString colorStr = rect.color;
				if (!colorStr.IsEmpty() && colorStr[0] == '(' && colorStr[colorStr.GetLength() - 1] == ')')
				{
					CString colorValStr = colorStr.Mid(1, colorStr.GetLength() - 2);
					std::vector<CString> colorParts = SplitString(colorValStr, ',');
					if (colorParts.size() == 3)
					{
						int b = _ttoi(colorParts[0]);
						int g = _ttoi(colorParts[1]);
						int r = _ttoi(colorParts[2]);
						faceColor = cv::Scalar(b, g, r); // 自定义颜色覆盖默认
					}
				}

				cv::rectangle(bgrFrame,
					cv::Point(rect.x, rect.y),
					cv::Point(rect.x + rect.w, rect.y + rect.h),
					faceColor, 3);

				if (!rect.name.IsEmpty())
				{
					CString nameCStr = rect.name;
					CString confCStr;
					confCStr.Format(_T("conf: %.2f"), rect.confidence);
					CString algoCStr = rect.algorithm_type;

					std::string nameStr(CT2A(nameCStr.GetBuffer()));
					std::string confStr(CT2A(confCStr.GetBuffer()));
					std::string algoStr(CT2A(algoCStr.GetBuffer()));
					nameCStr.ReleaseBuffer();
					confCStr.ReleaseBuffer();
					algoCStr.ReleaseBuffer();

					cv::putText(bgrFrame, nameStr.c_str(), cv::Point(rect.x, rect.y - 5),
						cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 0, 0), 2);
					cv::putText(bgrFrame, confStr.c_str(), cv::Point(rect.x, rect.y - 25),
						cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 2);
					cv::putText(bgrFrame, algoStr.c_str(), cv::Point(rect.x, rect.y - 45),
						cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 2);

					cv::putText(bgrFrame, nameStr.c_str(), cv::Point(rect.x, rect.y - 5),
						cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 255), 1);
					cv::putText(bgrFrame, confStr.c_str(), cv::Point(rect.x, rect.y - 25),
						cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);
					cv::putText(bgrFrame, algoStr.c_str(), cv::Point(rect.x, rect.y - 45),
						cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);
				}
			}
		}

		// 3. 销毁旧CImage（和你原来一致）
		m_videoImage.Destroy();

		// 4. 创建匹配尺寸的24位图像（和你原来一致）
		if (!m_videoImage.Create(640, 480, 24))
		{
			AfxMessageBox(_T("CImage创建失败！"));
			return;
		}
		uchar* pImageBuf = (uchar*)m_videoImage.GetBits();
		int nImagePitch = m_videoImage.GetPitch();
		const uchar* pFrameBuf = bgrFrame.data;
		int nFramePitch = bgrFrame.step;

		// 核心恢复：和你原来的逐像素拷贝逻辑完全一致（去掉了行反转）
		for (int y = 0; y < 480; y++) {
			uchar* pImageLine = pImageBuf + y * nImagePitch;
			const uchar* pFrameLine = pFrameBuf + y * nFramePitch;

			// 逐像素拷贝：BGR顺序匹配
			for (int x = 0; x < 640; x++) {
				pImageLine[x * 3 + 0] = pFrameLine[x * 3 + 0]; // B
				pImageLine[x * 3 + 1] = pFrameLine[x * 3 + 1]; // G
				pImageLine[x * 3 + 2] = pFrameLine[x * 3 + 2]; // R
			}
		}

		// 5. 绘制到Picture Control（和你原来一致）
		CDC* pDC = m_staticVideo.GetDC();
		if (pDC) {
			SetStretchBltMode(pDC->GetSafeHdc(), COLORONCOLOR);

			CRect rect;
			m_staticVideo.GetClientRect(&rect);
			m_videoImage.BitBlt(pDC->GetSafeHdc(), 0, 0, 640, 480, 0, 0, SRCCOPY);

			m_staticVideo.ReleaseDC(pDC);
			// 强制刷新
			m_staticVideo.RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
		}
	}
	catch (cv::Exception& e)
	{
		TRACE(_T("OpenCV异常：%s\n"), CA2T(e.what()));
		return;
	}
	catch (...)
	{
		TRACE(_T("ShowVideoFrame未知异常！\n"));
		return;
	}
}

// 停止视频接收（保留TCP连接）
void CMy2023212000CLIENTDlg::StopVideoRecv()
{
	if (!m_bVideoReceiving) return;

	m_bVideoReceiving = false;
	cv::destroyWindow("接收端画面");
	::PostMessage(m_hWnd, WM_VIDEO_RECV_STOP, 0, 0);
	//m_frame.release();
}

void CMy2023212000CLIENTDlg::CleanupTcp()
{
	m_bVideoReceiving = false;
	// 等待接收线程退出（避免线程未结束就清理）
	int waitCnt = 0;
	while (m_bRecvThreadRunning && waitCnt < 100) {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		waitCnt++;
	}

	// 清理Socket
	std::lock_guard<std::mutex> sockGuard(m_mtxTcp);
	if (m_clientSocket != INVALID_SOCKET) {
		shutdown(m_clientSocket, SD_BOTH);
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
	}

	// 清理Winsock+窗口
	if (m_bWinsockInit) {
		WSACleanup();
		m_bWinsockInit = false;
	}
	if (m_bWindowCreated) {
		cv::destroyWindow("接收端画面");
		m_bWindowCreated = false;
	}

	// 重置所有状态
	m_bTcpConnected = false;
	m_bRecvThreadRunning = false;
	m_frame.release();
}

// 自定义消息：TCP连接成功
LRESULT CMy2023212000CLIENTDlg::OnConnectSuccess(WPARAM, LPARAM)
{
	AfxMessageBox(_T("TCP已成功连接到发送端！"));
	return 0;
}

// 自定义消息：TCP连接失败
LRESULT CMy2023212000CLIENTDlg::OnConnectFailed(WPARAM, LPARAM)
{
	AfxMessageBox(_T("TCP连接发送端失败！"));
	return 0;
}

// 自定义消息：视频接收开始
LRESULT CMy2023212000CLIENTDlg::OnVideoRecvStart(WPARAM, LPARAM)
{
	AfxMessageBox(_T("视频接收已启动！"));
	return 0;
}

// 自定义消息：视频接收停止
LRESULT CMy2023212000CLIENTDlg::OnVideoRecvStop(WPARAM wParam, LPARAM)
{
	
	m_bVideoReceiving = false;

	// 绘制全黑帧到Picture Control
	DrawBlackFrame();

	// 恢复“视频传输”按钮可用
	CWnd* pBtn = GetDlgItem(IDC_TRANSPORT_VIDEO); // 替换为你的按钮ID
	if (pBtn) {
		pBtn->EnableWindow(TRUE);
	}

	return 0;
}

void CMy2023212000CLIENTDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialogEx::OnSysCommand(nID, lParam);
	}
}

// 如果向对话框添加最小化按钮，则需要下面的代码
//  来绘制该图标。  对于使用文档/视图模型的 MFC 应用程序，
//  这将由框架自动完成。

void CMy2023212000CLIENTDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // 用于绘制的设备上下文

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// 使图标在工作区矩形中居中
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// 绘制图标
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

//当用户拖动最小化窗口时系统调用此函数取得光标
//显示。
HCURSOR CMy2023212000CLIENTDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

void CMy2023212000CLIENTDlg::OnBnClickedTransportVideo()
{
	if (!m_bTcpConnected) {
		AfxMessageBox(_T("请先点击“请求连接”按钮！"));
		return;
	}

	// 即使m_bVideoReceiving为true，也允许重置状态（适配发送端二次启动）
	m_bForceQuitRecv = false;
	m_bVideoReceiving = true;
	{
		std::lock_guard<std::mutex> guard(m_mtxFrame);
		m_frame.release(); // 清空旧帧缓存
	}

	// 启动接收线程（若未运行）
	if (!m_bRecvThreadRunning) {
		std::thread recvThread([this]() {
			StartRecvThread();
			});
		recvThread.detach();
	}

	//// 禁用按钮
	//CWnd* pBtn = GetDlgItem(IDC_TRANSPORT_VIDEO);
	//if (pBtn) {
	//	pBtn->EnableWindow(FALSE);
	//}

	::PostMessage(m_hWnd, WM_VIDEO_RECV_START, 0, 0);
}

void CMy2023212000CLIENTDlg::OnBnClickedCancel()
{
	// TODO: 在此添加控件通知处理程序代码
	// 清理TCP+视频资源
	if (m_db.IsOpen())//判断是否处于数据库连接状态
	{
		m_db.Close();//如果当前处于连接状态，从数据源断开连接，释放系统资源
	}
	CleanupTcp();
	CDialogEx::OnCancel();
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonConnect()
{
	// 已连接则提示，直接返回
	if (m_bTcpConnected) {
		AfxMessageBox(_T("已成功连接到发送端，无需重复连接！"));
		return;
	}

	// 后台线程执行连接逻辑（避免阻塞主线程）
	std::thread([this]() {
		// 1. 初始化Winsock（仅一次）
		if (!m_bWinsockInit) {
			WSADATA wsaData;
			if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
				::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
				return;
			}
			m_bWinsockInit = true;
		}

		// 2. 加锁清理旧连接（避免多线程冲突）
		std::lock_guard<std::mutex> sockGuard(m_mtxTcp);
		std::lock_guard<std::mutex> stateGuard(m_mtxState);

		// 强制退出旧接收线程
		m_bForceQuitRecv = true;

		// 等待旧线程退出（最多500ms）
		int waitCnt = 0;
		while (m_bRecvThreadRunning && waitCnt < 50) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
			waitCnt++;
		}

		// 关闭旧Socket
		if (m_clientSocket != INVALID_SOCKET) {
			shutdown(m_clientSocket, SD_BOTH);
			closesocket(m_clientSocket);
			m_clientSocket = INVALID_SOCKET;
		}

		// 3. 创建新Socket并配置
		m_clientSocket = socket(AF_INET, SOCK_STREAM, 0);
		if (m_clientSocket == INVALID_SOCKET) {
			::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
			return;
		}

		// 关键配置：关闭Nagle算法 + 5秒超时
		int opt = 1;
		setsockopt(m_clientSocket, IPPROTO_TCP, TCP_NODELAY, (const char*)&opt, sizeof(opt));
		DWORD timeout = 5000;
		setsockopt(m_clientSocket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
		setsockopt(m_clientSocket, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));

		// 4. 连接发送端
		sockaddr_in serverAddr{};
		serverAddr.sin_family = AF_INET;
		serverAddr.sin_port = htons(PORT);

		// ========== 核心修改：读取控件IP ==========
		char* szIP = GetIPFromCtrl();
		if (szIP == nullptr) {
			closesocket(m_clientSocket);
			m_clientSocket = INVALID_SOCKET;
			::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
			return;
		}
		if (inet_pton(AF_INET, szIP, &serverAddr.sin_addr) != 1) {
			AfxMessageBox(_T("IP地址格式错误！"));
			delete[] szIP;
			closesocket(m_clientSocket);
			m_clientSocket = INVALID_SOCKET;
			::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
			return;
		}
		delete[] szIP; // 释放临时IP字符串

		if (connect(m_clientSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
			closesocket(m_clientSocket);
			m_clientSocket = INVALID_SOCKET;
			::PostMessage(m_hWnd, WM_CONNECT_FAILED, 0, 0);
			return;
		}

		// 5. 重置所有状态
		m_bTcpConnected = true;
		m_bVideoReceiving = false;
		m_bRecvThreadRunning = false;
		m_bForceQuitRecv = false;

		// 6. 仅启动一次接收线程（核心修复：避免重复启动）
		if (!m_bRecvThreadRunning) {
			std::thread recvThread([this]() {
				StartRecvThread();
				});
			recvThread.detach();
		}

		// 7. 通知主线程连接成功
		::PostMessage(m_hWnd, WM_CONNECT_SUCCESS, 0, 0);
		}).detach();
}
bool CMy2023212000CLIENTDlg::InitAudioPlay()
{
	// 初始化Windows音频输出（直接播放PCM，简化FFmpeg依赖）
	m_wfx.wFormatTag = WAVE_FORMAT_PCM;
	m_wfx.nChannels = 1;          // 匹配服务端单声道
	m_wfx.nSamplesPerSec = 16000; // 匹配服务端采样率
	m_wfx.wBitsPerSample = 16;    // 匹配服务端位深
	m_wfx.nBlockAlign = (m_wfx.nChannels * m_wfx.wBitsPerSample) / 8;
	m_wfx.nAvgBytesPerSec = m_wfx.nSamplesPerSec * m_wfx.nBlockAlign;
	m_wfx.cbSize = 0;

	if (waveOutOpen(&m_hWaveOut, WAVE_MAPPER, &m_wfx, (DWORD_PTR)NULL, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
		AfxMessageBox(_T("打开音频输出设备失败！"));
		return false;
	}

	return true;
}
// DecodeAudioData（避免重复释放内存）
void CMy2023212000CLIENTDlg::DecodeAudioData(char* pData, int len)
{
	if (!m_hWaveOut || len <= 0) return;

	// 1. 校验队列长度，避免堆积
	{
		std::lock_guard<std::mutex> guard(m_mtxAudioQueue);
		if (m_audioQueue.size() >= MAX_AUDIO_QUEUE) {
			return; // 超过上限，丢弃新数据
		}
	}

	// 2. 分配缓冲区（原有逻辑不变）
	char* pcmBuf = new char[len];
	memcpy(pcmBuf, pData, len);
	WAVEHDR* pWhdr = new WAVEHDR();
	memset(pWhdr, 0, sizeof(WAVEHDR));
	pWhdr->lpData = pcmBuf;
	pWhdr->dwBufferLength = len;
	pWhdr->dwFlags = 0;

	// 3. 加入队列+播放（push_back替代push）
	{
		std::lock_guard<std::mutex> guard(m_mtxAudioQueue);
		m_audioQueue.push_back(pWhdr); // queue的push → deque的push_back
	}
	waveOutPrepareHeader(m_hWaveOut, pWhdr, sizeof(WAVEHDR));
	//waveOutReset(m_hWaveOut); // 清空未播放的旧数据，避免叠加
	waveOutWrite(m_hWaveOut, pWhdr, sizeof(WAVEHDR));

	// 4. 异步释放（修改erase逻辑，适配deque）
	std::thread([this, pWhdr]() {
		while (pWhdr->dwFlags & WHDR_INQUEUE) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		waveOutUnprepareHeader(m_hWaveOut, pWhdr, sizeof(WAVEHDR));
		delete[] pWhdr->lpData;

		// 从deque中移除目标指针（支持迭代器）
		std::lock_guard<std::mutex> guard(m_mtxAudioQueue);
		for (auto it = m_audioQueue.begin(); it != m_audioQueue.end(); ) {
			if (*it == pWhdr) {
				it = m_audioQueue.erase(it); // deque支持erase，返回下一个迭代器
			}
			else {
				it++;
			}
		}
		delete pWhdr;
		}).detach();
	// ========== 新增：人声检测调用 ==========
	if (m_bVoiceDetectEnabled)
{
    std::lock_guard<std::mutex> cacheGuard(m_mtxAudioCache);
    m_audioCache.insert(m_audioCache.end(), pData, pData + len);
    
    // 累积音频（32000字节，16kHz/16bit/单声道）才发送
    if (m_audioCache.size() >= 48000)
    {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastVoiceDetectTime).count();
        if (elapsed >= 500)
        {
            // 拷贝数据并清空缓存
            std::vector<char> audioCopy = m_audioCache;
            m_audioCache.clear();
            
            AsyncDetectVoiceByAlgorithm(audioCopy.data(), audioCopy.size(), m_selectedVoiceAlgo);
            m_lastVoiceDetectTime = now;
        }
    }
}
}
// 停止音频播放
void CMy2023212000CLIENTDlg::StopAudioPlay()
{
	if (m_hWaveOut) {
		waveOutReset(m_hWaveOut);
		waveOutClose(m_hWaveOut);
		m_hWaveOut = nullptr;
	}
	if (m_pSwrCtx) swr_free(&m_pSwrCtx);
	if (m_pAudioCodecCtx) avcodec_free_context(&m_pAudioCodecCtx);
	if (m_pAudioFrame) av_frame_free(&m_pAudioFrame);
	if (m_pAudioPkt) av_packet_free(&m_pAudioPkt);
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonSoundtransport()
{
	// TODO: 在此添加控件通知处理程序代码
	if (!m_bTcpConnected) {
		AfxMessageBox(_T("请先点击“请求连接”按钮！"));
		return;
	}
	if (m_bAudioPlaying) {
		AfxMessageBox(_T("音频已在播放中！"));
		return;
	}

	// 初始化音频播放
	if (InitAudioPlay()) {
		m_bAudioPlaying = true;
		AfxMessageBox(_T("音频接收已启动！"));
	}

}

LRESULT CMy2023212000CLIENTDlg::OnPythonServerStartSuccess(WPARAM, LPARAM)
{
	//AfxMessageBox(_T("Python服务启动成功！"));
	return 0;
}

// 字符串分割工具（支持解析姓名）
std::vector<CString> CMy2023212000CLIENTDlg::SplitString(CString str, TCHAR delimiter)
{
	std::vector<CString> parts;
	int nPos = 0;
	CString token = str.Tokenize(CString(delimiter), nPos);
	while (!token.IsEmpty()) {
		token.Trim();
		if (!token.IsEmpty()) {
			parts.push_back(token);
		}
		token = str.Tokenize(CString(delimiter), nPos);
	}
	return parts;
}

// 修正OnFaceResult消息处理函数（主线程更新缓存）
LRESULT CMy2023212000CLIENTDlg::OnFaceResult(WPARAM wParam, LPARAM lParam)
{
	FaceAlgorithm algo = (FaceAlgorithm)wParam;
	std::vector<FaceRect>* pRects = (std::vector<FaceRect>*)lParam;

	if (!pRects)
	{
		TRACE(_T("人脸结果为空！\n"));
		return 0;
	}

	// 加锁更新对应算法的缓存
	std::lock_guard<std::mutex> guard(m_mtxFaceCache);
	if (algo == FaceAlgorithm::LBPH)
	{
		m_faceResultCache.lbphResult = *pRects;
		TRACE(_T("LBPH缓存更新，人脸数：%d\n"), m_faceResultCache.lbphResult.size());
	}
	else if (algo == FaceAlgorithm::ArcFace)
	{
		m_faceResultCache.arcfaceResult = *pRects;
		TRACE(_T("ArcFace缓存更新，人脸数：%d\n"), m_faceResultCache.arcfaceResult.size());
	}

	// 释放内存（主线程释放，避免泄漏）
	delete pRects;

	// 通知刷新
	PostMessage(WM_CAPTURE_FACE, 0, 0);
	return 0;
}

// 主线程抓图处理（添加消息映射）
LRESULT CMy2023212000CLIENTDlg::OnCaptureFace(WPARAM, LPARAM)
{
	ProcessQualifiedFace(); // 此时在主线程，UI操作安全
	return 0;
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonFaceHaar()
{
	// 核心修改：检查当前选中算法对应的Python服务是否启动
	bool isAlgorithmServerRunning = false;
	if (m_selectedAlgorithm == FaceAlgorithm::LBPH) {
		isAlgorithmServerRunning = m_bLbphServerRunning;
	}
	else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace) {
		isAlgorithmServerRunning = m_bArcfaceServerRunning;
	}

	if (!isAlgorithmServerRunning)
	{
		AfxMessageBox(_T("当前选择的算法对应的Python服务未启动，无法开启人脸检测！"));
		return;
	}

	// 仅切换人脸检测开关
	m_bFaceDetectEnabled = !m_bFaceDetectEnabled;

	if (m_bFaceDetectEnabled)
	{
		AfxMessageBox(_T("人脸检测已开启！"));
		m_lastDetectTime = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);

		// 初始化抓图时间戳
		std::lock_guard<std::mutex> guard(m_mtxCapture);
		for (auto& pair : m_captureMap)
		{
			pair.second.last_capture_time = std::chrono::steady_clock::now() - std::chrono::seconds(2);
		}
	}
	else
	{
		AfxMessageBox(_T("人脸检测已关闭！"));
		// 清空人脸缓存
		std::lock_guard<std::mutex> guard(m_mtxFaceCache);
		m_faceResultCache.lbphResult.clear();   // 同时清空两个算法的缓存
		m_faceResultCache.arcfaceResult.clear();
		std::lock_guard<std::mutex> capGuard(m_mtxCapture);
		m_captureMap.clear();
	}
}

void CMy2023212000CLIENTDlg::ProcessQualifiedFace()
{
	if (!m_bFaceDetectEnabled || !m_bTcpConnected)
		return;

	// 核心修复：读取当前选中算法的缓存（只改这部分）
	std::vector<FaceRect> localRects;
	{
		std::lock_guard<std::mutex> guard(m_mtxFaceCache);
		if (m_selectedAlgorithm == FaceAlgorithm::LBPH) {
			localRects = m_faceResultCache.lbphResult;
		}
		else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace) {
			localRects = m_faceResultCache.arcfaceResult;
		}
	}

	// ========== 核心修改1：按算法区分置信度筛选规则 ==========
	std::vector<FaceRect> validFaces;
	for (const auto& rect : localRects) {
		bool isQualified = false;
		// LBPH：姓名非unknown + 置信度 < 10.0
		if (m_selectedAlgorithm == FaceAlgorithm::LBPH) {
			isQualified = (rect.name.CompareNoCase(_T("unknown")) != 0) && (rect.confidence < 10.0f);
		}
		// ArcFace：姓名非unknown + 置信度 > 0.75
		else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace) {
			isQualified = (rect.name.CompareNoCase(_T("unknown")) != 0) && (rect.confidence > 0.75f);
		}

		if (isQualified) {
			validFaces.push_back(rect);
		}
	}
	if (validFaces.empty()) return;
	// ========== 核心修改1结束 ==========

	// ========== 核心修改2：按算法区分目标人脸选择规则 ==========
	FaceRect targetFace = validFaces[0];
	for (const auto& face : validFaces) {
		// LBPH：选置信度最小的（越小匹配度越高）
		if (m_selectedAlgorithm == FaceAlgorithm::LBPH) {
			if (face.confidence < targetFace.confidence) {
				targetFace = face;
			}
		}
		// ArcFace：选置信度最大的（越大匹配度越高）
		else if (m_selectedAlgorithm == FaceAlgorithm::ArcFace) {
			if (face.confidence > targetFace.confidence) {
				targetFace = face;
			}
		}
	}
	// ========== 核心修改2结束 ==========

	std::lock_guard<std::mutex> guard(m_mtxCapture);
	CaptureInfo& capInfo = m_captureMap[targetFace.name];

	auto now = std::chrono::steady_clock::now();
	if (capInfo.count > 0) {
		auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
			now - capInfo.last_capture_time
		).count();
		if (elapsed < 1) {
			return;
		}
	}

	if (capInfo.count >= MAX_CAPTURE_COUNT) return;

	CImage img;
	CDC* pDC = m_staticVideo.GetDC();
	if (!pDC) return;

	CRect rect;
	m_staticVideo.GetClientRect(rect);
	if (!img.Create(rect.Width(), rect.Height(), 24)) {
		m_staticVideo.ReleaseDC(pDC);
		AfxMessageBox(_T("图片创建失败！"));
		return;
	}

	if (!BitBlt(img.GetDC(), 0, 0, rect.Width(), rect.Height(),
		pDC->GetSafeHdc(), 0, 0, SRCCOPY)) {
		img.ReleaseDC();
		m_staticVideo.ReleaseDC(pDC);
		AfxMessageBox(_T("画面抓取失败！"));
		return;
	}
	img.ReleaseDC();
	m_staticVideo.ReleaseDC(pDC);

	CTime nowCTime = CTime::GetCurrentTime();
	capInfo.count++;
	capInfo.name = targetFace.name;
	capInfo.timestamp = nowCTime;
	capInfo.last_capture_time = now;

	std::vector<uchar> imgBytes = CImageToBytes(img);
	if (imgBytes.empty()) {
		AfxMessageBox(_T("图片转二进制失败！"));
		return;
	}

	try {
		if (!m_db.IsOpen()) {
			AfxMessageBox(_T("数据库连接已断开，无法写入！"));
			return;
		}

		SYSTEMTIME st;
		GetLocalTime(&st);
		CString timeStr;
		timeStr.Format(_T("%04d-%02d-%02d %02d:%02d:%02d.%03d"),
			st.wYear, st.wMonth, st.wDay,
			st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

		CString deviceIP;
		char* szIP = GetIPFromCtrl();
		if (szIP) {
			deviceIP = CA2T(szIP);
			delete[] szIP;
		}
		else {
			deviceIP = _T("127.0.0.1");
		}

		CString hexData;
		for (size_t i = 0; i < imgBytes.size(); i++) {
			hexData.AppendFormat(_T("%02X"), imgBytes[i]);
		}

		CString sql;
		sql.Format(_T("INSERT INTO catch_picture "
			"(person_name, capture_seq, capture_time, image_data, confidence, algorithm_type, device_ip) "
			"VALUES ('%s', %d, '%s', decode('%s', 'hex'), %.2f, '%s', '%s')"),
			targetFace.name,
			capInfo.count,
			timeStr,
			hexData,
			targetFace.confidence,
			targetFace.algorithm_type,
			deviceIP);
		m_db.ExecuteSQL(sql);
		TRACE(_T("人脸抓图数据已写入数据库，姓名：%s，序号：%d\n"), targetFace.name, capInfo.count);
	}
	catch (CDBException* e) {
		CString err;
		err.Format(_T("数据库写入失败：%s"), e->m_strError);
		AfxMessageBox(err);
		e->Delete();
	}
	catch (...) {
		AfxMessageBox(_T("未知错误，已阻止崩溃！"));
	}
}

// 人声识别结果更新UI（解析发送端格式并格式化显示）
LRESULT CMy2023212000CLIENTDlg::OnVoiceResult(WPARAM wParam, LPARAM lParam)
{
	std::string voiceRaw;
	{
		std::lock_guard<std::mutex> guard(m_mtxVoice);
		voiceRaw = m_voiceInfo; // 读取原始缓存
	}

	if (voiceRaw.empty()) return 0;

	// 1. 拆分格式：是否人声(1/0),说话人,置信度
	std::vector<std::string> parts;
	size_t pos = 0;
	while ((pos = voiceRaw.find(',')) != std::string::npos) {
		parts.push_back(voiceRaw.substr(0, pos));
		voiceRaw.erase(0, pos + 1);
	}
	parts.push_back(voiceRaw); // 最后一个字段（置信度）

	// 2. 校验字段数量（防止格式错误）
	CString displayStr;
	if (parts.size() == 3) {
		// 解析字段
		int isHuman = atoi(parts[0].c_str());          // 是否人声（1/0）
		std::string speaker = parts[1];                // 说话人
		float confidence = atof(parts[2].c_str());     // 置信度

		// 3. 格式化显示字符串（UTF-8转CString）
		CString speakerCStr;
		int len = MultiByteToWideChar(CP_UTF8, 0, speaker.c_str(), -1, NULL, 0);
		if (len > 0) {
			WCHAR* pWstr = new WCHAR[len];
			MultiByteToWideChar(CP_UTF8, 0, speaker.c_str(), -1, pWstr, len);
			speakerCStr = pWstr;
			delete[] pWstr;
		}

		// 4. 拼接显示内容（友好格式）
		displayStr.Format(_T("是否人声：%s\r\n说话人：%s\r\n置信度：%.2f"),
			isHuman ? _T("是") : _T("否"),
			speakerCStr,
			confidence);
	}
	else {
		// 格式错误时显示原始数据
		CString rawCStr;
		int len = MultiByteToWideChar(CP_UTF8, 0, voiceRaw.c_str(), -1, NULL, 0);
		if (len > 0) {
			WCHAR* pWstr = new WCHAR[len];
			MultiByteToWideChar(CP_UTF8, 0, voiceRaw.c_str(), -1, pWstr, len);
			rawCStr = pWstr;
			delete[] pWstr;
		}
		displayStr = _T("人声检测结果（格式异常）：") + rawCStr;
	}

	// 5. 更新CEdit控件（覆盖原有内容，支持刷新）
	m_figure_audio.SetWindowText(displayStr);
	// 强制刷新+滚动到末尾（可选）
	m_figure_audio.RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
	m_figure_audio.SetSel(-1, -1); // 光标移到末尾
	m_figure_audio.LineScroll(m_figure_audio.GetLineCount()); // 滚动到最后一行

	return 0;
}


void CMy2023212000CLIENTDlg::OnBnClickedButtonMyface1()
{
	// TODO: 在此添加控件通知处理程序代码
	m_selectedAlgorithm = FaceAlgorithm::LBPH;
	AfxMessageBox(_T("已切换为LBPH人脸识别算法"));
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonMyface2()
{
	// TODO: 在此添加控件通知处理程序代码
	m_selectedAlgorithm = FaceAlgorithm::ArcFace;
	AfxMessageBox(_T("已切换为ArcFace人脸识别算法"));
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonMyswitch()
{
	// TODO: 在此添加控件通知处理程序代码
	CString algoName = (m_selectedAlgorithm == FaceAlgorithm::LBPH) ? _T("LBPH") : _T("ArcFace");
	AfxMessageBox(_T("当前使用") + algoName + _T("算法的识别结果"));
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonTdnn()
{
	// TODO: 在此添加控件通知处理程序代码
	if (!m_bEcapaServerRunning)
	{
		AfxMessageBox(_T("ECAPA-TDNN Python服务未启动，无法切换！"));
		return;
	}
	m_selectedVoiceAlgo = VoiceAlgorithm::ECAPA_TDNN;
	AfxMessageBox(_T("已切换为ECAPA-TDNN人声识别算法"));
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonHubert()
{
	// TODO: 在此添加控件通知处理程序代码
	if (!m_bHubertServerRunning)
	{
		AfxMessageBox(_T("Hubert-SV Python服务未启动，无法切换！"));
		return;
	}
	m_selectedVoiceAlgo = VoiceAlgorithm::Hubert_SV;
	AfxMessageBox(_T("已切换为Hubert-SV人声识别算法"));
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonSwitchaudio()
{
	// TODO: 在此添加控件通知处理程序代码
}


void CMy2023212000CLIENTDlg::OnBnClickedButtonAudiofigure()
{
	m_bVoiceDetectEnabled = !m_bVoiceDetectEnabled;
	if (m_bVoiceDetectEnabled)
	{
		AfxMessageBox(_T("人声检测已开启！"));
		m_lastVoiceDetectTime = std::chrono::steady_clock::now() - std::chrono::milliseconds(500);
	}
	else
	{
		AfxMessageBox(_T("人声检测已关闭！"));
		// 清空人声结果缓存 + 捕获缓存
		std::lock_guard<std::mutex> guard(m_mtxVoiceCache);
		m_voiceResultCache = VoiceResult();
		std::lock_guard<std::mutex> capGuard(m_mtxVoiceCapture);
		m_voiceCaptureMap.clear(); // 清空捕获记录
	}
}

void CMy2023212000CLIENTDlg::OnBnClickedButtonFinalFig()
{
	// TODO: 在此添加控件通知处理程序代码
	// 切换显示状态
	m_bShowFusionResult = !m_bShowFusionResult;

	if (m_bShowFusionResult)
	{
		// 计算融合结果
		auto [fusionName, fusionConf] = CalculateFusionResult();

		// 格式化显示内容（仅姓名+加权置信度）
		CString fusionStr;
		fusionStr.Format(_T("识别结果：%s | 加权置信度：%.3f"),
			fusionName, fusionConf);

		// 显示到CEdit控件
		m_final_figure.SetWindowText(fusionStr);
		// 强制刷新+滚动到末尾
		m_final_figure.RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
		m_final_figure.SetSel(-1, -1);
	}
	else
	{
		// 清空显示
		m_final_figure.SetWindowText(_T(""));
	}
}
