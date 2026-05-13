// MyLogin.cpp: 实现文件
//

#include "pch.h"
#include "afxdialogex.h"
#include "Resource.h"
#include "MyLogin.h"


// MyLogin 对话框

IMPLEMENT_DYNAMIC(MyLogin, CDialogEx)

MyLogin::MyLogin(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DIALOG_MYLOGIN, pParent)
{

}

MyLogin::~MyLogin()
{
}

void MyLogin::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}


BEGIN_MESSAGE_MAP(MyLogin, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON_LOGIN, &MyLogin::OnBnClickedButtonLogin)
	ON_BN_CLICKED(IDC_BUTTON_FACELOG, &MyLogin::OnBnClickedButtonFacelog)
	ON_BN_CLICKED(IDC_BUTTON_SOUNDLOG, &MyLogin::OnBnClickedButtonSoundlog)
END_MESSAGE_MAP()


// MyLogin 消息处理程序

void MyLogin::OnBnClickedButtonLogin()
{
	// TODO: 在此添加控件通知处理程序代码
	CDialogEx::OnOK(); // 关闭当前登录对话框，并返回IDOK给InitInstance
}

void MyLogin::OnBnClickedButtonFacelog()
{
	// TODO: 在此添加控件通知处理程序代码
}

void MyLogin::OnBnClickedButtonSoundlog()
{
	// TODO: 在此添加控件通知处理程序代码
}
