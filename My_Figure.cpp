// My_Figure.cpp: 实现文件
//

#include "pch.h"
#include "afxdialogex.h"
#include "My_Figure.h"
#include "Resource.h"


// My_Figure 对话框

IMPLEMENT_DYNAMIC(My_Figure, CDialogEx)

My_Figure::My_Figure(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DIALOG_FIGURE, pParent)
	, m_haar_lbph(FALSE)
	, m_onnx_arcface(FALSE)
	, m_ECAPA_TDNN(FALSE)
	, m_selectedFaceAlgorithm(_T("")) // 初始化空
{

}

My_Figure::~My_Figure()
{
}

void My_Figure::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Check(pDX, IDC_CHECK_HAAR_LBPH, m_haar_lbph);
	DDX_Check(pDX, IDC_CHECK_ONNX_ARCFACE, m_onnx_arcface);
	DDX_Check(pDX, IDC_CHECK_AUDIO1, m_ECAPA_TDNN);
	DDX_Control(pDX, IDC_CHECK4, m_AUDIO2);
	DDX_Control(pDX, IDC_CHECK_HAAR_LBPH, m_LBPH);
	DDX_Control(pDX, IDC_CHECK_ONNX_ARCFACE, m_ArcFace);
}


BEGIN_MESSAGE_MAP(My_Figure, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON_CHOOSEFACE, &My_Figure::OnBnClickedButtonChooseface)
	ON_BN_CLICKED(IDC_BUTTON_CHOOSESOUND, &My_Figure::OnBnClickedButtonChoosesound)
END_MESSAGE_MAP()


// My_Figure 消息处理程序

void My_Figure::OnBnClickedButtonChooseface()
{
	// TODO: 在此添加控件通知处理程序代码
	// 互斥选择：只能选一个人脸算法
	 // 互斥选择：只能选一个算法
	if (m_LBPH.GetCheck()) {
		m_ArcFace.SetCheck(FALSE);
		m_selectedFaceAlgorithm = _T("lbph"); // 仅记录字符串
		OnOK(); // 选完直接关闭子对话框，无需用户再点OK
	}
	else if (m_ArcFace.GetCheck()) {
		m_LBPH.SetCheck(FALSE);
		m_selectedFaceAlgorithm = _T("arcface");
		OnOK();
	}
	else {
		AfxMessageBox(_T("请选择一个人脸算法！"));
	}
}

void My_Figure::OnBnClickedButtonChoosesound()
{
	// TODO: 在此添加控件通知处理程序代码
}
