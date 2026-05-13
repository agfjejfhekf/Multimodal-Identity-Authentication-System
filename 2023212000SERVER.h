
// 2023212000SERVER.h: PROJECT_NAME 应用程序的主头文件
//

#pragma once

#ifndef __AFXWIN_H__
	#error "在包含此文件之前包含 'pch.h' 以生成 PCH"
#endif

#include "resource.h"		// 主符号


// CMy2023212000SERVERApp:
// 有关此类的实现，请参阅 2023212000SERVER.cpp
//

class CMy2023212000SERVERApp : public CWinApp
{
public:
	CMy2023212000SERVERApp();

// 重写
public:
	virtual BOOL InitInstance();

// 实现

	DECLARE_MESSAGE_MAP()
};

extern CMy2023212000SERVERApp theApp;
