#pragma once
#include "afxdialogex.h"


// MyLogin 对话框

class MyLogin : public CDialogEx
{
	DECLARE_DYNAMIC(MyLogin)

public:
	MyLogin(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~MyLogin();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DIALOG_MYLOGIN };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnBnClickedButtonLogin();
	afx_msg void OnBnClickedButtonFacelog();
	afx_msg void OnBnClickedButtonSoundlog();
};
