#pragma once
#include "afxdialogex.h"


// CFILE1 对话框

class CFILE1 : public CDialogEx
{
	DECLARE_DYNAMIC(CFILE1)

public:
	CFILE1(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~CFILE1();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_FILE1 };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持
	DECLARE_MESSAGE_MAP()
public:
	CMFCShellTreeCtrl shell_video;
	CMFCShellListCtrl list_video;
	afx_msg void OnTvnSelchangedMfcshelltree1(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnNMClickMfcshelllist1_video(NMHDR* pNMHDR, LRESULT* pResult);
	CString VideoPath_get;
	CString SoundPath_get;
};
