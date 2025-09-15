#pragma once

#ifndef _APP_H_
#define _APP_H_

#include <Windows.h>
#include <windowsx.h>
#include <CommCtrl.h>
#include <gdiplus.h>
#include <atlstr.h>
#include <atlimage.h>
#include <vector>
#include <opencv2\opencv.hpp>
#include "report.h"
#include "DashChart.h"
#include "resource.h"


#pragma comment (lib,"Comctl32.lib")
#pragma comment (lib,"Gdiplus.lib")

#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")


using namespace std;
using namespace Gdiplus;
using namespace cv;

GdiplusStartupInput gdiplusStartupInput;
ULONG_PTR           gdiplusToken;
HINSTANCE instance;
HWND hWndMain;
MSG msg;
WNDCLASS wndClass;
TCHAR szWndCls_MainFrame[] = TEXT("MainWnd"); //主窗体类名
TCHAR szAppTitle[] = TEXT("建材单体燃烧试验-火焰高度实时测量系统"); //主窗标签
CString strErrMsg;
LRESULT CALLBACK MainWinProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
#endif // _APP_H_
