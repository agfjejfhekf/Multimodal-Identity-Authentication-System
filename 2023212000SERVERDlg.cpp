
// 2023212000SERVERDlg.cpp: 实现文件
//

#include "pch.h"
#include "framework.h"
#include "2023212000SERVER.h"
#include "2023212000SERVERDlg.h"
#include "afxdialogex.h"
#include "cvinit.h"
// 全局指针
CMy2023212000SERVERDlg* pMainDlg = nullptr;
CDatabase my_db;//数据库对象
using namespace cv;
using namespace std;

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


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


// CMy2023212000SERVERDlg 对话框



CMy2023212000SERVERDlg::CMy2023212000SERVERDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_MY2023212000SERVER_DIALOG, pParent)
	, m_str_1(_T(""))
	, m_str_2(_T(""))
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	for (int i = 0; i < BUFFER_COUNT_SOUND; i++) {
		m_audioBuffers[i] = new char[BUFFER_SIZE_SOUND];
		memset(m_audioBuffers[i], 0, BUFFER_SIZE_SOUND);
	}
}

// 析构函数中释放缓冲区（新增）：
CMy2023212000SERVERDlg::~CMy2023212000SERVERDlg() {
	for (int i = 0; i < BUFFER_COUNT_SOUND; i++) {
		if (m_audioBuffers[i]) delete[] m_audioBuffers[i];
	}
	// 新增Python清理
	//if (m_bAudioPythonServerRunning) {
	// ========== 新增：关闭OpenCV的“发送端画面”窗口（若存在） ==========
	if (cv::getWindowProperty("发送端画面", cv::WND_PROP_VISIBLE) >= 0) {
		cv::destroyWindow("发送端画面"); // 立即关闭窗口
	}
	//}
}

void CMy2023212000SERVERDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT1, m_str_1);
	DDX_Control(pDX, IDC_EDIT1, m_edit1);
	DDX_Text(pDX, IDC_EDIT2, m_str_2);
	DDX_Control(pDX, IDC_EDIT2, m_edit_2);
	DDX_Control(pDX, IDC_START, m_btnStartVideo);
	DDX_Control(pDX, IDC_START_SOUND, m_btnAudioStart);
	DDX_Control(pDX, IDC_IPADDRESS_MYIP, my_IP_sender);
}

BEGIN_MESSAGE_MAP(CMy2023212000SERVERDlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_WM_KEYDOWN()
	ON_BN_CLICKED(IDCANCEL, &CMy2023212000SERVERDlg::OnBnClickedCancel)
	ON_BN_CLICKED(IDC_START, &CMy2023212000SERVERDlg::OnBnClickedButton1)
	ON_BN_CLICKED(IDC_SAVE, &CMy2023212000SERVERDlg::OnBnClickedSave)
	ON_BN_CLICKED(IDC_SEARCH1, &CMy2023212000SERVERDlg::OnBnClickedSearch1)
	ON_BN_CLICKED(IDC_CHOOSE1, &CMy2023212000SERVERDlg::OnBnClickedChoose1)
	ON_BN_CLICKED(IDC_SEARCH2, &CMy2023212000SERVERDlg::OnBnClickedSearch2)
	ON_BN_CLICKED(IDC_CHOOSE3, &CMy2023212000SERVERDlg::OnBnClickedChoose2)
	ON_BN_CLICKED(IDC_SAVE_SOUND, &CMy2023212000SERVERDlg::OnBnClickedSaveSound)
	ON_BN_CLICKED(IDC_BUTTON_VIDEO_END, &CMy2023212000SERVERDlg::OnBnClickedButtonVideoEnd)
	// 自定义消息映射
	ON_MESSAGE(WM_CLIENT_CONNECTED, &CMy2023212000SERVERDlg::OnClientConnected)
	ON_MESSAGE(WM_VIDEO_STOPPED, &CMy2023212000SERVERDlg::OnVideoStopped)
	ON_WM_TIMER()
	ON_BN_CLICKED(IDC_START_SOUND, &CMy2023212000SERVERDlg::OnBnClickedStartSound)
	ON_BN_CLICKED(IDC_BUTTON_SOUND_END, &CMy2023212000SERVERDlg::OnBnClickedButtonSoundEnd)
	ON_BN_CLICKED(IDC_BUTTON_INFORMATION, &CMy2023212000SERVERDlg::OnBnClickedButtonInformation)
END_MESSAGE_MAP()


// CMy2023212000SERVERDlg 消息处理程序

BOOL CMy2023212000SERVERDlg::OnInitDialog()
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

	//数据库初始化
	if (my_db.Open(_T("cvresource")))//打开ODBC数据源驱动配置的用户DNS名称，返回值TRUE则表示正确连接上
	{
	AfxMessageBox(_T("OpenGauss数据库连接成功！"));
	}
	else
	{
		AfxMessageBox(_T("数据库连接失败，请检查虚拟机Opengauss是否运行或者ODBC驱动是否配置正确！")); 
	}
	GetLocalIP();

	cv::namedWindow("发送端画面", cv::WINDOW_AUTOSIZE);
	cv::moveWindow("发送端画面", 800, 100); // 避开 MFC 对话框位置

	// TCP初始化+定时器
	m_btnStartVideo.EnableWindow(FALSE);
	m_btnAudioStart.EnableWindow(FALSE);
	InitTcpServer();
	SetTimer(ID_TIMER_VIDEO_SEND, 33, NULL);
	SetTimer(ID_TIMER_OPENCV_SHOW, 33, NULL); 
	avformat_network_init();  // 初始化FFmpeg网络
	//avdevice_register_all();  // 注册音频设备
	
	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

void CMy2023212000SERVERDlg::OnSysCommand(UINT nID, LPARAM lParam)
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

void CMy2023212000SERVERDlg::OnPaint()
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
HCURSOR CMy2023212000SERVERDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}


void CMy2023212000SERVERDlg::OnBnClickedCancel()
{
	// TODO: 在此添加控件通知处理程序代码
	// 停止视频+清理TCP
	StopVideo();
	CleanupTcp();

	// 关闭数据库
	if (my_db.IsOpen())
		my_db.Close();

	//StopAudioPythonServer();

	CDialogEx::OnCancel();
}

void CMy2023212000SERVERDlg::InitTcpServer()
{
	m_bTcpRunning = true;

	std::thread([this]() {
		WSADATA wsaData;
		if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) return;

		m_serverSocket = socket(AF_INET, SOCK_STREAM, 0);
		if (m_serverSocket == INVALID_SOCKET) { WSACleanup(); return; }

		int opt = 1;
		setsockopt(m_serverSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
		u_long mode = 1;
		ioctlsocket(m_serverSocket, FIONBIO, &mode);

		sockaddr_in serverAddr{};
		serverAddr.sin_family = AF_INET;

		//serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
		serverAddr.sin_addr = m_localInAddr; // 使用GetLocalIP保存的IP
		serverAddr.sin_port = htons(PORT);
		if (::bind(m_serverSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR ||
			listen(m_serverSocket, 5) == SOCKET_ERROR)
		{
			closesocket(m_serverSocket);
			WSACleanup();
			AfxMessageBox(_T("TCP绑定指定IP失败！") + m_strLocalIP);
			return;
		}

		sockaddr_in clientAddr{};
		int clientAddrSize = sizeof(clientAddr);
		while (m_bTcpRunning)
		{
			// 核心修改：每次循环都尝试接受新连接（即使旧连接断开）
			SOCKET clientSocket = accept(m_serverSocket, (SOCKADDR*)&clientAddr, &clientAddrSize);
			if (clientSocket != INVALID_SOCKET)
			{
				// 关键：临时用视频锁（仅初始化连接），也可新增m_mtxConn锁
				std::lock_guard<std::mutex> guard(m_mtxVideoTcp);
				// 先关闭旧连接（若有）
				if (m_clientSocket != INVALID_SOCKET) {
					shutdown(m_clientSocket, SD_BOTH);
					closesocket(m_clientSocket);
				}

				DWORD timeout = 5000; // 超时改为5秒，匹配接收端
				setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
				setsockopt(clientSocket, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));

				m_clientSocket = clientSocket;
				m_bClientConnected = true;
				::PostMessage(m_hWnd, WM_CLIENT_CONNECTED, 0, 0);
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		CleanupTcp();
		}).detach();

	AfxMessageBox(_T("TCP服务已启动，等待客户端连接..."));
}

void CMy2023212000SERVERDlg::SendVideoFrame()
{
	if (!m_bVideoRunning || !m_bClientConnected || m_clientSocket == INVALID_SOCKET) {
		return;
	}

	cv::Mat frame;
	m_cap >> frame;
	if (frame.empty()) {
		return; // 空帧仅跳过，不发送停止帧
	}

	cv::resize(frame, frame, cv::Size(640, 480));
	m_showFrame = frame.clone();
	if (m_wri_video.isOpened()) {
		m_wri_video.write(frame);
	}

	std::vector<uchar> encodeBuffer;
	std::vector<int> encodeParams = { cv::IMWRITE_JPEG_QUALITY, 60 };
	cv::imencode(".jpg", frame, encodeBuffer, encodeParams);

	int frameSize = encodeBuffer.size();
	// 关键：改用视频专用锁
	std::lock_guard<std::mutex> tcpGuard(m_mtxVideoTcp);
	if (m_clientSocket == INVALID_SOCKET) return;

	// 构造完整视频包：魔数(4) + 类型(1) + 长度(4) + 数据
	uint32_t magic = htonl(PACKET_MAGIC);
	uint8_t videoType = PACKET_VIDEO;
	int frameSizeNet = htonl(frameSize);

	// 按顺序发送（确保包头连续）
	send(m_clientSocket, (char*)&magic, sizeof(magic), 0);
	send(m_clientSocket, (char*)&videoType, sizeof(videoType), 0);
	send(m_clientSocket, (char*)&frameSizeNet, sizeof(frameSizeNet), 0);
	send(m_clientSocket, (char*)encodeBuffer.data(), frameSize, 0);
}


// 客户端连接成功消息处理（主线程）
LRESULT CMy2023212000SERVERDlg::OnClientConnected(WPARAM, LPARAM)
{
	AfxMessageBox(_T("接收端已连接！"));
	m_btnStartVideo.EnableWindow(TRUE); // 启用启动按钮
	m_btnAudioStart.EnableWindow(TRUE);
	return 0;
}

// 视频停止消息处理（主线程）
LRESULT CMy2023212000SERVERDlg::OnVideoStopped(WPARAM, LPARAM)
{
	AfxMessageBox(_T("视频发送已停止！"));
	m_btnStartVideo.EnableWindow(TRUE);  // 重新启用启动按钮
	return 0;
}

void CMy2023212000SERVERDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == ID_TIMER_VIDEO_SEND)
		SendVideoFrame();
	//else if (nIDEvent == ID_TIMER_AUDIO_SEND)
	//	SendAudioFrame(); // 新增音频发送
	else if (nIDEvent == ID_TIMER_OPENCV_SHOW) {
		if (!m_showFrame.empty()) {
			cv::imshow("发送端画面", m_showFrame);
			cv::waitKey(1); // 1ms 非阻塞，关键！
		}
	}
	CDialogEx::OnTimer(nIDEvent);
}

void CMy2023212000SERVERDlg::StopVideo()
{
	if (!m_bVideoRunning) return;

	m_bVideoRunning = false;

	// 关键：改用视频专用锁
	std::lock_guard<std::mutex> guard(m_mtxVideoTcp);
	if (m_clientSocket != INVALID_SOCKET) {
		// 停止包：魔数 + 类型 + 长度0
		uint32_t magic = htonl(PACKET_MAGIC);
		uint8_t videoType = PACKET_VIDEO;
		int stopFrame = htonl(0);

		send(m_clientSocket, (char*)&magic, sizeof(magic), 0);
		send(m_clientSocket, (char*)&videoType, sizeof(videoType), 0);
		send(m_clientSocket, (char*)&stopFrame, sizeof(stopFrame), 0);
	}

	m_showFrame.release();
	if (m_cap.isOpened()) m_cap.release();
	if (m_wri_video.isOpened()) m_wri_video.release();
	m_end_time = CTime::GetCurrentTime();

	if (cv::getWindowProperty("发送端画面", cv::WND_PROP_VISIBLE) >= 0) {
		cv::destroyWindow("发送端画面");
	}

	::PostMessage(m_hWnd, WM_VIDEO_STOPPED, 0, 0);
}


// 清理TCP资源（程序退出时）
void CMy2023212000SERVERDlg::CleanupTcp()
{
	m_bTcpRunning = false;
	m_bClientConnected = false;
	std::lock_guard<std::mutex> guard(m_mtxTcp);
	if (m_clientSocket != INVALID_SOCKET)
	{
		shutdown(m_clientSocket, SD_BOTH);
		closesocket(m_clientSocket);
		m_clientSocket = INVALID_SOCKET;
	}
	if (m_serverSocket != INVALID_SOCKET)
	{
		closesocket(m_serverSocket);
		m_serverSocket = INVALID_SOCKET;
	}
	WSACleanup();
}

void CMy2023212000SERVERDlg::OnBnClickedButton1()
{
	if (m_strVideoPath.IsEmpty()) {
		AfxMessageBox(_T("请先选择视频保存路径！"));
		return;
	}
	if (!m_bClientConnected) {
		AfxMessageBox(_T("暂无接收端连接！"));
		return;
	}
	if (m_bVideoRunning) {
		AfxMessageBox(_T("视频已在发送中！"));
		return;
	}

	// 关键：先释放旧摄像头资源（避免二次启动失败）
	if (m_cap.isOpened()) {
		m_cap.release();
		// 增加短暂延迟，确保摄像头完全释放
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	// 重新打开摄像头（指定CAP_DSHOW避免占用）
	m_cap.open(0, cv::CAP_DSHOW);
	if (!m_cap.isOpened()) {
		AfxMessageBox(_T("摄像头打开失败！"));
		return;
	}
	// 设置固定尺寸（匹配接收端）
	m_cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
	m_cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);

	// 关键修改：启动视频时重建OpenCV窗口
	if (cv::getWindowProperty("发送端画面", cv::WND_PROP_VISIBLE) < 0) {
		cv::namedWindow("发送端画面", cv::WINDOW_AUTOSIZE);
		cv::moveWindow("发送端画面", 800, 100); // 保持窗口位置一致
	}

	// 初始化视频写入器
	std::string videoPath = CT2A(m_strVideoPath.GetString());
	double fps = m_cap.get(cv::CAP_PROP_FPS);
	if (fps <= 0) fps = 30.0;
	m_wri_video.open(videoPath, cv::VideoWriter::fourcc('m', 'p', '4', 'v'),
		fps / 2, cv::Size(640, 480), true);

	// 标记启动
	m_bVideoRunning = true;
	m_start_time = CTime::GetCurrentTime();
	//m_btnStartVideo.EnableWindow(FALSE);
	AfxMessageBox(_T("视频发送已启动！"));
}

void CMy2023212000SERVERDlg::OnBnClickedSave()
{
	// TODO: 在此添加控件通知处理程序代码
	if (!my_db.IsOpen())
	{
		AfxMessageBox(_T("数据库未连接，请检查连接状态！"));
		return;
	}
	else
	{
		// ========== 核心修改：正确判断CTime是否赋值 ==========
		CTime nullTime; // 默认构造的CTime是1970-01-01 08:00:00
		if (m_start_time == nullTime || m_end_time == nullTime)
		{
			AfxMessageBox(_T("请先开始并结束视频录制，再保存记录！"));
			return;
		}

		CString str_type = _T("视频");
		CString str_start_time = m_start_time.Format(_T("%Y-%m-%d %H:%M:%S"));
		CString str_end_time = m_end_time.Format(_T("%Y-%m-%d %H:%M:%S"));
		CString str_sql;
		CString escapedPath = m_str_1;
		//escapedPath.Replace(_T("\\"), _T("\\\\"));

		str_sql.Format(_T("INSERT INTO cvinformation (cv_type, start_time, end_time, cv_path) VALUES ('%s', '%s', '%s', '%s')"),
			str_type, str_start_time, str_end_time, escapedPath);
		//AfxMessageBox(_T("实际执行的SQL：") + str_sql); // 保留打印，确认SQL

		try
		{
			my_db.ExecuteSQL(str_sql);
			AfxMessageBox(_T("视频记录保存成功！"));
		}
		catch (CDBException* e)
		{
			// ========== 核心修改：打印具体的数据库错误信息 ==========
			AfxMessageBox(_T("保存失败，具体错误：") + e->m_strError);
			e->Delete();
		}
	}
}

//音频保存处理事件
void CMy2023212000SERVERDlg::OnBnClickedSaveSound()
{
	// TODO: 在此添加控件通知处理程序代码
	if (!my_db.IsOpen())
	{
		AfxMessageBox(_T("数据库未连接，请检查连接状态！"));
		return;
	}
	else
	{
		if (m_start_time == NULL || m_end_time == NULL)
		{
			AfxMessageBox(_T("请先开始并结束音频录制，再保存记录！"));
			return;
		}
		CString str_type_s = _T("音频");
		CString str_start_time = m_start_time.Format("%Y-%m-%d %H:%M:%S");
		CString str_end_time = m_end_time.Format("%Y-%m-%d %H:%M:%S");
		CString str_sql;
		CString escapedPath = m_str_2;
		//escapedPath.Replace(_T("\\"), _T("\\\\")); // 把“\”替换成“\\”
		str_sql.Format(_T("INSERT INTO cvinformation (cv_type, start_time, end_time, cv_path) VALUES ('%s', '%s', '%s', '%s')"), str_type_s, str_start_time, str_end_time, escapedPath);
		try
		{
			my_db.ExecuteSQL(str_sql);//执行SQL语句
			AfxMessageBox(_T("音频记录保存成功！"));
		}
		catch (CDBException* e)
		{
			AfxMessageBox(_T("音频记录保存失败，请检查数据库连接状态或SQL语句是否正确！"));
			e->Delete();
		}
	}
}


//视频搜索处理事件
void CMy2023212000SERVERDlg::OnBnClickedSearch1()
{
	// TODO: 在此添加控件通知处理程序代码
	cf1.DoModal();
}

//视频选择处理事件
void CMy2023212000SERVERDlg::OnBnClickedChoose1()
{
	// TODO: 在此添加控件通知处理程序代码
	VideoPath = cf1.VideoPath_get + _T("\\wri.mp4");
	m_strVideoPath = VideoPath;
	m_str_1 = VideoPath;
	//AfxMessageBox(_T("当前m_str_1路径：") + m_str_1); // 新增：打印路径
	m_edit1.SetWindowTextW(m_str_1);
}

//音频搜索处理事件
void CMy2023212000SERVERDlg::OnBnClickedSearch2()
{
	// TODO: 在此添加控件通知处理程序代码
	cf1.DoModal();
}

//音频选择处理事件
void CMy2023212000SERVERDlg::OnBnClickedChoose2()
{
	// TODO: 在此添加控件通知处理程序代码
	SoundPath = cf1.SoundPath_get + _T("\\rec.wav");
	m_strSoundPath = SoundPath;             
	m_str_2 = SoundPath;
	m_edit_2.SetWindowTextW(m_str_2);
}

void CMy2023212000SERVERDlg::OnBnClickedButtonVideoEnd()
{
	// TODO: 在此添加控件通知处理程序代码
	// 停止视频（保留TCP）
	StopVideo();
}

// 音频采集初始化（winmm + FFmpeg编码）
bool CMy2023212000SERVERDlg::InitAudioCapture()
{
	// 1. 初始化winmm音频采集（保留原有代码）
	memset(&m_wfxAudio, 0, sizeof(WAVEFORMATEX));
	m_wfxAudio.wFormatTag = WAVE_FORMAT_PCM;
	m_wfxAudio.nSamplesPerSec = 16000;
	m_wfxAudio.wBitsPerSample = 16;
	m_wfxAudio.nChannels = 1;
	m_wfxAudio.nBlockAlign = (m_wfxAudio.wBitsPerSample / 8) * m_wfxAudio.nChannels;
	m_wfxAudio.nAvgBytesPerSec = m_wfxAudio.nSamplesPerSec * m_wfxAudio.nBlockAlign;
	m_wfxAudio.cbSize = 0;

	if (waveInOpen(&m_hWaveIn, WAVE_MAPPER, &m_wfxAudio, (DWORD_PTR)WaveInProc, (DWORD_PTR)this, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
		AfxMessageBox(_T("打开麦克风失败！"));
		return false;
	}

	for (int i = 0; i < BUFFER_COUNT_SOUND; i++) {
		memset(&m_waveHeaders[i], 0, sizeof(WAVEHDR));
		m_waveHeaders[i].lpData = m_audioBuffers[i]; // 绑定指针数组
		m_waveHeaders[i].dwBufferLength = BUFFER_SIZE_SOUND;
		waveInPrepareHeader(m_hWaveIn, &m_waveHeaders[i], sizeof(WAVEHDR));
		waveInAddBuffer(m_hWaveIn, &m_waveHeaders[i], sizeof(WAVEHDR));
	}

	// 2. 初始化WAV文件（保留原有代码）
	std::string savePath = CT2A(m_strSoundPath.GetString());
	errno_t err = fopen_s(&m_pAudioFile, savePath.c_str(), "wb");
	if (err != 0 || m_pAudioFile == NULL) {
		AfxMessageBox(_T("创建音频文件失败！"));
		waveInClose(m_hWaveIn);
		m_hWaveIn = nullptr;
		return false;
	}

	// 预留WAV头
	WavHeader header;
	memset(&header, 0, sizeof(WavHeader));
	fwrite(&header, sizeof(WavHeader), 1, m_pAudioFile);
	m_totalAudioDataSize = 0;

	return true; // 无需FFmpeg，直接返回成功
}

void CALLBACK CMy2023212000SERVERDlg::WaveInProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
	CMy2023212000SERVERDlg* pDlg = (CMy2023212000SERVERDlg*)dwInstance;
	// 补充：增加m_hWaveIn空校验（核心！避免操作已释放的句柄）
	if (!pDlg || !pDlg->m_bAudioRunning || !pDlg->m_bClientConnected || pDlg->m_hWaveIn == nullptr) return;

	switch (uMsg)
	{
	case WIM_DATA: // 缓冲区满
	{
		WAVEHDR* pHeader = (WAVEHDR*)dwParam1;
		if (pHeader->dwBytesRecorded > 0)
		{
			// 关键：改用音频专用锁
			std::lock_guard<std::mutex> guard(pDlg->m_mtxAudioTcp);
			// 双重校验Socket有效性
			if (!pDlg->m_bClientConnected || pDlg->m_clientSocket == INVALID_SOCKET) {
				// 重新加入缓冲区，避免采集中断
				waveInUnprepareHeader(hwi, pHeader, sizeof(WAVEHDR));
				memset(pHeader, 0, sizeof(WAVEHDR));
				pHeader->lpData = pDlg->m_audioBuffers[pHeader - pDlg->m_waveHeaders];
				pHeader->dwBufferLength = BUFFER_SIZE_SOUND;
				waveInPrepareHeader(hwi, pHeader, sizeof(WAVEHDR));
				waveInAddBuffer(hwi, pHeader, sizeof(WAVEHDR));
				return;
			}
			// 1. 写入WAV文件（保留）
			fwrite(pHeader->lpData, 1, pHeader->dwBytesRecorded, pDlg->m_pAudioFile);
			pDlg->m_totalAudioDataSize += pHeader->dwBytesRecorded;

			// 2. 直接发送PCM原始数据（带魔数，适配之前的包格式）
			uint32_t magic = htonl(PACKET_MAGIC); // 补充魔数（和你之前的包格式对齐）
			uint8_t audioType = PACKET_AUDIO;
			int lenNet = htonl(pHeader->dwBytesRecorded);
			if (pDlg->m_clientSocket != INVALID_SOCKET) {
				send(pDlg->m_clientSocket, (char*)&magic, sizeof(magic), 0); // 加魔数
				send(pDlg->m_clientSocket, (char*)&audioType, sizeof(audioType), 0);
				send(pDlg->m_clientSocket, (char*)&lenNet, sizeof(lenNet), 0);
				send(pDlg->m_clientSocket, pHeader->lpData, pHeader->dwBytesRecorded, 0);
			}

			// 3. 核心修正：重新准备缓冲区并加入队列（循环复用）
			waveInUnprepareHeader(hwi, pHeader, sizeof(WAVEHDR));
			memset(pHeader, 0, sizeof(WAVEHDR));
			pHeader->lpData = pDlg->m_audioBuffers[pHeader - pDlg->m_waveHeaders]; // 绑定原缓冲区
			pHeader->dwBufferLength = BUFFER_SIZE_SOUND;
			waveInPrepareHeader(hwi, pHeader, sizeof(WAVEHDR));
			waveInAddBuffer(hwi, pHeader, sizeof(WAVEHDR));
		}
		break;
	}
	default:
		break;
	}
}

//void CMy2023212000SERVERDlg::OnBnClickedStartSound()
//{
//	// TODO: 在此添加控件通知处理程序代码
//	if (m_bAudioRunning) {
//		AfxMessageBox(_T("音频已在发送中！"));
//		return;
//	}
//	if (m_strSoundPath.IsEmpty()) {
//		AfxMessageBox(_T("请先选择音频保存路径！"));
//		return;
//	}
//	if (!m_bClientConnected) {
//		AfxMessageBox(_T("暂无客户端连接！"));
//		return;
//	}
//
//	// 初始化音频资源前，先重置状态
//	m_totalAudioDataSize = 0;
//	m_pAudioFile = nullptr;
//	memset(m_waveHeaders, 0, sizeof(m_waveHeaders)); // 重置缓冲区头
//
//	if (InitAudioCapture()) {
//		m_bAudioRunning = true;
//		waveInStart(m_hWaveIn);
//		m_start_time_s = CTime::GetCurrentTime();
//		AfxMessageBox(_T("音频发送/已启动！"));
//	}
//}

void CMy2023212000SERVERDlg::OnBnClickedStartSound()
{
	// 原有校验逻辑完整保留
	if (m_bAudioRunning) {
		AfxMessageBox(_T("音频已在发送中！"));
		return;
	}
	if (m_strSoundPath.IsEmpty()) {
		AfxMessageBox(_T("请先选择音频保存路径！"));
		return;
	}
	if (!m_bClientConnected) {
		AfxMessageBox(_T("暂无客户端连接！"));
		return;
	}

	// 初始化音频资源前，先重置状态
	m_totalAudioDataSize = 0;
	m_pAudioFile = nullptr;
	memset(m_waveHeaders, 0, sizeof(m_waveHeaders)); // 重置缓冲区头

	if (InitAudioCapture()) {
		m_bAudioRunning = true;
		waveInStart(m_hWaveIn);
		m_start_time_s = CTime::GetCurrentTime();

		// 移除原有的 StartAudioPythonServer() 调用
		AfxMessageBox(_T("音频发送+人声检测已启动！"));
	}
}

void CMy2023212000SERVERDlg::OnBnClickedButtonSoundEnd()
{
	// TODO: 在此添加控件通知处理程序代码
	StopAudio();
	m_end_time_s = CTime::GetCurrentTime(); // 音频结束时间
	GetDlgItem(IDC_START_SOUND)->EnableWindow(TRUE);
	//AfxMessageBox(_T("音频发送已停止，人声检测服务（Python）仍运行！"));
}

void CMy2023212000SERVERDlg::StopAudio()
{
	if (!m_bAudioRunning) return;

	// 1. 先标记停止，让回调立即终止（volatile确保多线程可见）
	volatile bool bOldAudioRunning = m_bAudioRunning;
	m_bAudioRunning = false;

	// 2. 移除无效的KillTimer（因为未启动该定时器）
	// KillTimer(ID_TIMER_AUDIO_SEND); 

	// 3. 等待回调线程处理完所有缓冲区（最多等待1秒，避免死等）
	DWORD dwWaitStart = GetTickCount();
	while (GetTickCount() - dwWaitStart < 1000) {
		// 检查是否还有未处理的音频缓冲区
		bool bHasPendingBuffers = false;
		if (m_hWaveIn) {
			for (int i = 0; i < BUFFER_COUNT_SOUND; i++) {
				if (m_waveHeaders[i].dwFlags & (WHDR_INQUEUE | WHDR_PREPARED)) {
					bHasPendingBuffers = true;
					break;
				}
			}
		}
		if (!bHasPendingBuffers) break;
		Sleep(10); // 短暂休眠，让出CPU给回调线程
	}

	// 4. 安全停止音频采集（改用音频专用锁，对齐视频逻辑）
	std::lock_guard<std::mutex> guard(m_mtxAudioTcp);
	if (m_hWaveIn) {
		waveInStop(m_hWaveIn);
		waveInReset(m_hWaveIn); // 强制清空所有待处理缓冲区
		// 释放所有缓冲区（仅unprepare，不delete内存）
		for (int i = 0; i < BUFFER_COUNT_SOUND; i++) {
			if (m_waveHeaders[i].dwFlags & WHDR_PREPARED) {
				waveInUnprepareHeader(m_hWaveIn, &m_waveHeaders[i], sizeof(WAVEHDR));
			}
		}
		waveInClose(m_hWaveIn);
		m_hWaveIn = nullptr; // 释放后置空
	}

	// 5. 安全处理音频文件
	if (m_pAudioFile) {
		fseek(m_pAudioFile, 0, SEEK_SET);
		WavHeader header;
		InitWavHeader(&header, &m_wfxAudio, m_totalAudioDataSize);
		fwrite(&header, sizeof(WavHeader), 1, m_pAudioFile);
		fclose(m_pAudioFile);
		m_pAudioFile = nullptr;
	}

	// 6. 发送音频停止包（确保Socket有效）
	if (m_clientSocket != INVALID_SOCKET) {
		uint32_t magic = htonl(PACKET_MAGIC);
		uint8_t type = PACKET_AUDIO;
		int stopLen = htonl(0);
		// 发送时增加返回值校验，避免Socket已断开
		send(m_clientSocket, (char*)&magic, sizeof(magic), 0);
		send(m_clientSocket, (char*)&type, sizeof(type), 0);
		send(m_clientSocket, (char*)&stopLen, sizeof(stopLen), 0);
	}

	// 7. 重置状态+启用按钮
	GetDlgItem(IDC_START_SOUND)->EnableWindow(TRUE);
	m_end_time_s = CTime::GetCurrentTime();
	AfxMessageBox(_T("音频发送已停止！"));
}

// 初始化WAV文件头	
// WAV头初始化
void CMy2023212000SERVERDlg::InitWavHeader(WavHeader* header, WAVEFORMATEX* wf, DWORD dataSize) {
	if (!header || !wf) return; 
	memcpy(header->riff, "RIFF", 4);
	memcpy(header->wave, "WAVE", 4);
	memcpy(header->fmt, "fmt ", 4);
	memcpy(header->data, "data", 4);

	header->fmtSize = 16;
	header->audioFormat = 1;
	header->numChannels = wf->nChannels;
	header->sampleRate = wf->nSamplesPerSec;
	header->bitsPerSample = wf->wBitsPerSample;
	header->blockAlign = wf->nBlockAlign;
	header->byteRate = wf->nAvgBytesPerSec;
	header->dataSize = dataSize;
	header->fileSize = 36 + dataSize;
}

void CMy2023212000SERVERDlg::OnBnClickedButtonInformation()
{
	// TODO: 在此添加控件通知处理程序代码
	myinfo.DoModal();
}

void CMy2023212000SERVERDlg::GetLocalIP()
{
	char HostName[128] = { 0 };
	if (gethostname(HostName, sizeof(HostName)) != 0) {
		AfxMessageBox(_T("获取主机名失败！"));
		return;
	}

	struct addrinfo hints = { 0 };
	hints.ai_family = AF_INET;         // 只获取IPv4地址
	hints.ai_socktype = SOCK_STREAM;   // TCP类型
	hints.ai_protocol = IPPROTO_TCP;

	struct addrinfo* pAddrInfo = nullptr;
	if (getaddrinfo(HostName, nullptr, &hints, &pAddrInfo) != 0) {
		AfxMessageBox(_T("获取IP地址失败！"));
		return;
	}

	// 提取IPv4地址并保存到成员变量
	for (struct addrinfo* pAddr = pAddrInfo; pAddr != nullptr; pAddr = pAddr->ai_next) {
		if (pAddr->ai_family == AF_INET) {
			struct sockaddr_in* pSockAddr = (struct sockaddr_in*)pAddr->ai_addr;

			// 1. 保存in_addr格式（用于socket绑定）
			m_localInAddr = pSockAddr->sin_addr;

			// 2. 转换为点分十进制字符串（用于显示/日志）
			char szIP[16] = { 0 };
			inet_ntop(AF_INET, &m_localInAddr, szIP, sizeof(szIP));
			m_strLocalIP = szIP; // 保存为CString

			// 3. 设置IPAddressCtrl显示（原有逻辑保留）
			BYTE add1 = (pSockAddr->sin_addr.S_un.S_addr >> 0) & 0xFF;
			BYTE add2 = (pSockAddr->sin_addr.S_un.S_addr >> 8) & 0xFF;
			BYTE add3 = (pSockAddr->sin_addr.S_un.S_addr >> 16) & 0xFF;
			BYTE add4 = (pSockAddr->sin_addr.S_un.S_addr >> 24) & 0xFF;
			my_IP_sender.SetAddress(add1, add2, add3, add4);
			UpdateData(FALSE);

			break;
		}
	}

	freeaddrinfo(pAddrInfo);
}