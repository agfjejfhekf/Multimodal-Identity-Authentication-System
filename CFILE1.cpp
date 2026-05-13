// CFILE1.cpp: 实现文件
//

#include "pch.h"
#include "2023212000SERVER.h"
#include "afxdialogex.h"
#include "CFILE1.h"

// CFILE1 对话框

IMPLEMENT_DYNAMIC(CFILE1, CDialogEx)

CFILE1::CFILE1(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_FILE1, pParent)
{

}

CFILE1::~CFILE1()
{
}

void CFILE1::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_MFCSHELLTREE1, shell_video);
	DDX_Control(pDX, IDC_MFCSHELLLIST1, list_video);
}


BEGIN_MESSAGE_MAP(CFILE1, CDialogEx)
	ON_NOTIFY(TVN_SELCHANGED, IDC_MFCSHELLTREE1, &CFILE1::OnTvnSelchangedMfcshelltree1)
	ON_NOTIFY(NM_CLICK, IDC_MFCSHELLLIST1, &CFILE1::OnNMClickMfcshelllist1_video)
END_MESSAGE_MAP()



// CFILE1 消息处理程序
//视频待存本地文件浏览
void CFILE1::OnTvnSelchangedMfcshelltree1(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTREEVIEW pNMTreeView = reinterpret_cast<LPNMTREEVIEW>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	shell_video.GetItemPath(VideoPath_get, pNMTreeView->itemNew.hItem);   //获取选中目录路径
	list_video.DisplayFolder(VideoPath_get);
	*pResult = 0;
}

//点击视频待存本地文件列表
void CFILE1::OnNMClickMfcshelllist1_video(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	if (VideoPath_get.IsEmpty())
	{
		MessageBox(_T("请先选择视频本地保存路径"));
		return;
	}
	CString filename;
	for (int i = 0; i < list_video.GetItemCount(); i++)
	{
		if (list_video.GetItemState(i, LVIS_SELECTED) == LVIS_SELECTED)
		{
			list_video.GetItemPath(filename, i); //获取选中文件名
			MessageBox(TEXT("已选中存储路径：" + filename + "，请退出窗口"));
			VideoPath_get = filename;
			SoundPath_get = filename;
		}
	}
	*pResult = 0;
}
