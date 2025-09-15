#define UNICODE

#define MARGIN_INNER  30
#define MARGIN_OUTTER  15
#define PI      3.141593

#include "app.h"
#include "about.h"

#pragma region 声明及定义

VideoCapture cap;
Mat frame;
Mat anaFrame;
//采样计时器句柄
HANDLE phTimer;
int yMin;
//子线程Handler
HANDLE thVideoThread;
//子线程ID
DWORD dwVideoThread;

DashChart *pChart;

HWND hMonitorGroup;   //显示窗口Group
HWND hOrgMonitor;     //原始图像显示窗口句柄
//HWND hAnaMonitor;   //分析图像显示窗口句柄
HWND hCtrlPanel;      //试验控制面板句柄
HWND hChartWnd;       //曲线窗口句柄

Scalar corCnts(0, 255, 0);

//2019-4-12
HBITMAP bm;
//2019-4-12

//界面组件显示数据
CString strVideoAdd;
UINT iFrameWidth;     //视频画面宽度(像素)
UINT iFrameHeight;    //视频画面高度(像素)
UINT iPanelWidth;     //试验面板显示宽度(像素)
UINT iPanelHeight;    //试验面板显示高度(像素)

//主窗体组件显示区域
RECT rcMainArea;
RECT rcChartArea;
RECT rcPanelArea;
int iCnt = 0;

int iCmd; //0:子线程退出指令;  1:常规实时显示指令;  2:启动分析指令
//=====================试验参数====================
int iBaseLine;     //测量基线纵坐标
int iThreshValue;  //火焰亮度阀值
float fScale;      //像素-物理长度转换系数(单位像素对应的cm值)
int iBorder;       //检测范围标线

int iSecondCnt;    //采样秒计数

BOOL bPanelInitialized;
BOOL bFrameReady;
BOOL bSampling;

vector<PointF> vData;
vector<float> vHeightVal;

//仰角修正量
float fAdjust10;
float fAdjust15;
float fAdjust20;
float fAdjust25;
float fAdjust35;

#pragma endregion

#pragma region 内部辅助函数

//全局初始化函数
BOOL GlobalInitialize()
{
	//加载进度条
	HWND hHint = CreateDialog(instance, MAKEINTRESOURCE(IDD_INITHINT), NULL, NULL);
	HWND hPb = GetDlgItem(hHint, IDC_PROGRESS);
	HWND hMsg = GetDlgItem(hHint, IDC_STATICHINT);
	//初始化进度条参数
	SendMessage(hPb, PBM_SETRANGE, 0, MAKELPARAM(0, 70));
	SendMessage(hPb, PBM_SETSTEP, (WPARAM)10, 0);
	//step 1 - 读取全局配置文件
	Edit_SetText(hMsg, TEXT("读取配置文件..."));
	//获取摄像头rtsp路径
	CHAR videoAddr[256];
	GetPrivateProfileStringA("global","videoaddress","0", videoAddr,sizeof(videoAddr),
		"D:\\FireHeight\\fireheight.ini");
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);
	//获取指定显示画面宽度
	iFrameWidth = GetPrivateProfileInt(TEXT("global"), TEXT("monitorwidth"),640,
		TEXT("D:\\FireHeight\\fireheight.ini"));
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);
	//获取指定显示画面高度
	iFrameHeight = GetPrivateProfileInt(TEXT("global"), TEXT("monitorheight"), 480,
		TEXT("D:\\FireHeight\\fireheight.ini"));
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);

	//step 2 - 定义主窗体结构体并注册
	Edit_SetText(hMsg, TEXT("注册主程序窗体..."));
	wndClass.style = CS_HREDRAW | CS_VREDRAW;
	wndClass.lpfnWndProc = MainWinProc;
	wndClass.cbClsExtra = 0;
	wndClass.cbWndExtra = 0;
	wndClass.hInstance = instance;
	wndClass.hIcon = (HICON)LoadIcon(instance,MAKEINTRESOURCE(IDI_APPICON));
	wndClass.hCursor = LoadCursor(instance, IDC_ARROW);
	wndClass.hbrBackground = (HBRUSH)COLOR_WINDOW;
	wndClass.lpszMenuName = szWndCls_MainFrame;
	wndClass.lpszClassName = szWndCls_MainFrame;

	if (!RegisterClass(&wndClass))
	{
		strErrMsg = TEXT("注册主窗体失败，不是Windows NT支持的版本!");
		return FALSE;
	}
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);

	//step 3 - 初始化控件库
	/*INITCOMMONCONTROLSEX pComCtrl;
	pComCtrl.dwSize = sizeof(pComCtrl);
	pComCtrl.dwICC = ICC_BAR_CLASSES | ICC_DATE_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS;
	if (!InitCommonControlsEx(&pComCtrl))
	{
		strErrMsg = TEXT("初始化Common Control失败!");
		return FALSE;
	}*/

	//step 3 - 启动OLE
	Edit_SetText(hMsg, TEXT("初始化OLE..."));
	if (S_OK != CoInitializeEx(NULL, COINIT::COINIT_MULTITHREADED))
	{
		strErrMsg = TEXT("初始化OLE失败!");
		CoUninitialize();
		return FALSE;
	}
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);

	//step 4 - 启动GDI+
	Edit_SetText(hMsg, TEXT("启动GDI..."));
	if (Status::Ok != GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL))
	{
		strErrMsg = TEXT("初始化GDI+失败!");
		return FALSE;
	}
	SendMessage(hPb, PBM_STEPIT, 0, 0);
	Sleep(100);
	//step 5 - 连接摄像头
	Edit_SetText(hMsg, TEXT("连接摄像头..."));
	//string strTmp = CW2A(strVideoAdd.GetString());
	//MessageBox(NULL, strVideoAdd.GetBuffer(),TEXT(""),MB_OK);
	//MessageBoxA(NULL, strTmp.c_str(), "", MB_OK);
	//cap.open("rtsp://admin:@192.168.1.101:554/h264/ch1/main/av_stream");
	cap.open(videoAddr);
	if (!cap.isOpened())
	{
		strErrMsg = TEXT("尝试连接摄像头失败!");
		return FALSE;
	}
	else
	{
		//指定子线程起始指令为常规显示指令
		iCmd = 1; 
		//初始化测量基线y坐标
		iBaseLine = 420;
		iBorder = iFrameWidth / 2;
		iThreshValue = 200;
		//在当前摄像头安装位置,单位像素对应0.343917cm
		fScale = 0.343917f; 
		yMin = iFrameHeight;
		bPanelInitialized = FALSE;
		bFrameReady = FALSE;
		bSampling = FALSE;
		iSecondCnt = 0;

		SendMessage(hPb, PBM_STEPIT, 0, 0);
		Sleep(100);
	}

	DestroyWindow(hHint);

	//初始化仰角修正量
	//fAdjust10 = cosf((10.0 / 180) * PI);  
	fAdjust15 = cosf(static_cast<float>((15.0 / 180) * PI));  // 60cm < height <= 80cm
	fAdjust20 = cosf(static_cast<float>((20.0 / 180) * PI));  // 80cm < height <= 100cm
	fAdjust25 = cosf(static_cast<float>((25.0 / 180) * PI));  // 100cm < height <= 120cm
	fAdjust35 = cosf(static_cast<float>((35.0 / 180) * PI));  // > 120cm

	return TRUE;
}

// 实现cv::Mat结构到ATL::CImage结构的转化(适用于多通道及单通道图像O(N^2))
/*void MatToCImage(Mat& mat, CImage& cImage)
{
	int width = mat.cols;
	int height = mat.rows;
	int channels = mat.channels();
	
	cImage.Destroy();                            //这一步是防止重复利用造成内存问题
	cImage.Create(width, height, 8 * channels);

	uchar* ps;
	uchar* pimg = (uchar*)cImage.GetBits();      //获取CImage的像素存贮区的指针
	int step = cImage.GetPitch();                //每行的字节数,注意这个返回值有正有负

	// 如果是1个通道的图像(灰度图像) DIB格式才需要对调色板设置  
	// CImage中内置了调色板，我们要对他进行赋值：
	if (1 == channels)
	{
		RGBQUAD* ColorTable;
		int MaxColors = 256;
		//这里可以通过CI.GetMaxColorTableEntries()得到大小(如果你是CI.Load读入图像的话)  
		ColorTable = new RGBQUAD[MaxColors];
		cImage.GetColorTable(0, MaxColors, ColorTable);//这里是取得指针  
		for (int i = 0; i<MaxColors; i++)
		{
			ColorTable[i].rgbBlue = (BYTE)i;
			//BYTE和uchar一回事，但MFC中都用它  
			ColorTable[i].rgbGreen = (BYTE)i;
			ColorTable[i].rgbRed = (BYTE)i;
		}
		cImage.SetColorTable(0, MaxColors, ColorTable);
		delete[] ColorTable;
	}
	//复制位图像素
	for (int i = 0; i < height; i++)
	{
		ps = mat.ptr<uchar>(i);
		for (int j = 0; j < width; j++)
		{
			try
			{
				if (1 == channels)
				{
					*(pimg + i*step + j) = ps[j];
					//*(pimg + i*step + j) = 105;
				}
				else if (3 == channels)
				{
					*(pimg + i*step + j * 3) = ps[j * 3];
					*(pimg + i*step + j * 3 + 1) = ps[j * 3 + 1];
					*(pimg + i*step + j * 3 + 2) = ps[j * 3 + 2];
				}
			}
			catch (const std::exception&)
			{
				continue;
			}
		}
	}
}
*/

// 实现cv::Mat结构到ATL::CImage结构的转化(不适用于单通道图像)
void MatToCImage(Mat& mat, CImage& cImage)
{
	BITMAPINFO bitInfo;
	Mat matTmp = mat.clone();
	int iWidth = mat.cols;
	int iHeight = mat.rows;
	int channels = mat.channels();

	//设置DIB信息头
	bitInfo.bmiHeader.biBitCount = 8 * channels;
	bitInfo.bmiHeader.biWidth = iWidth;
	bitInfo.bmiHeader.biHeight = iHeight;
	bitInfo.bmiHeader.biPlanes = 1;
	bitInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bitInfo.bmiHeader.biCompression = BI_RGB;
	bitInfo.bmiHeader.biClrImportant =
		bitInfo.bmiHeader.biClrUsed =
		bitInfo.bmiHeader.biSizeImage =
		bitInfo.bmiHeader.biXPelsPerMeter =
		bitInfo.bmiHeader.biYPelsPerMeter = 0;
	
	//如果图像是单通道的,则设置调色板
	/*RGBQUAD rgb[256];
	for (int i = 0; i < 256; i++)
	{
		rgb[i].rgbBlue = (byte)i;
		rgb[i].rgbGreen = (byte)i;
		rgb[i].rgbRed = (byte)i;
	}*/

	if (!cImage.IsNull())
	{
		cImage.ReleaseDC();
		cImage.Destroy();
	}
	cImage.Create(iWidth, iHeight,8 * channels);
	//if(channels == 1)
	    //cImage.SetColorTable(0, 256, rgb);
	flip(matTmp, matTmp,0);
	StretchDIBits(cImage.GetDC(), 0, 0, iWidth, iHeight, 0, 0, iWidth, iHeight, matTmp.data,
		&bitInfo, DIB_RGB_COLORS, SRCCOPY);
}

//定时采样函数
void CALLBACK TakeSample(PVOID lpParameter, BOOLEAN TimerOrWaitFired = TRUE)
{
	float fSum = 0.0;
	Gdiplus::PointF pt;
	//取出缓冲区内数据并求平均值
	if (!vHeightVal.empty())
	{
		bSampling = TRUE;
		size_t size = vHeightVal.size();
		for (size_t i = 0; i < size; i++)
		{
			fSum += vHeightVal[i];
		}
		vHeightVal.clear();
		bSampling = FALSE;
		//更新图表曲线
		pt.X = (float)iSecondCnt;
		pt.Y = fSum / size;
		vData.push_back(pt);
		pChart->Refresh();
		iSecondCnt++;
	}
	else
	{
		//本次采样失败,应做出相应处理
		//...
		//MessageBox(NULL, TEXT("empty"), TEXT(""), MB_OK);
	}
}

//测量当前帧中火焰的高度
void MeasureFireInCurFrame(Mat& orgFrame)
{
	int tTmpYMin = iBaseLine;
	Mat tmpFrame = orgFrame.clone();
	//剪切当前帧，只分析画面中央的火焰部分
	tmpFrame = tmpFrame(cv::Rect((iFrameWidth - iBorder) / 2, 0, iBorder, iBaseLine));
	cv::String strHeight;
	cv::Rect rcMax;
	vector<vector<cv::Point> > cnts;
	cv::Point p1, p2;
	cv::cvtColor(tmpFrame, tmpFrame, cv::COLOR_BGR2GRAY);
	cv::GaussianBlur(tmpFrame, tmpFrame, cv::Size(11, 11), 0);
	//cv::medianBlur(frame, frame, 21);
	//cv::dilate(frame, frame, NULL);
	//cv::erode(frame, frame, NULL);
	cv::threshold(tmpFrame, tmpFrame, iThreshValue, 255, 0);
	/*cv::imshow("frame", tmpFrame);
	cv::waitKey(10);*/
	//提取火焰轮廓
	cv::Rect rect;
	findContours(tmpFrame, cnts, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);
	for (size_t s = 0; s < cnts.size(); s++)
	{
	    rect = cv::boundingRect(cnts[s]);
		//排序轮廓坐标，取得纵坐标最低者
		if (rect.y < tTmpYMin)
		{
			tTmpYMin = rect.y;
			rcMax = rect;
		}
	}
	//更新最高火焰记录
	if (tTmpYMin < yMin)
	{
		yMin = tTmpYMin;
	}
	//画测量基线
	cv::line(orgFrame,cv::Point(0, iBaseLine),cv::Point(iFrameWidth, iBaseLine), corCnts,1);
	cv::putText(orgFrame,"Base Line",cv::Point(0, iBaseLine - 15), FONT_HERSHEY_COMPLEX_SMALL,1,corCnts);
	//画检测边界线
	cv::line(orgFrame, cv::Point((iFrameWidth - iBorder) / 2, iBaseLine - 30), cv::Point((iFrameWidth - iBorder) / 2, iBaseLine), corCnts, 1);
	cv::line(orgFrame, cv::Point((iFrameWidth + iBorder) / 2, iBaseLine - 30), cv::Point((iFrameWidth + iBorder) / 2, iBaseLine), corCnts, 1);
	//画实时测量高度	
	p1.x = p2.x = rcMax.x + rcMax.width / 2 + (iFrameWidth - iBorder) / 2;
	p1.y = rcMax.y;
	p2.y = iBaseLine;
	cv::line(orgFrame, p1, p2, corCnts, 1);   //纵向测量线
	cv::line(orgFrame, cv::Point(p1.x - 15, p1.y), cv::Point(p1.x + 15, p1.y), corCnts, 1);  //横向测量线
	//计算总坐标像素差，转换为实际距离
	float fFireHeight = (p2.y - p1.y) * fScale;
	if (fFireHeight > 120.0) {
		fFireHeight /= fAdjust35;
	} else if (fFireHeight > 100.0 && fFireHeight <= 120.0) {
		fFireHeight /= fAdjust25;
	} else if (fFireHeight > 80.0 && fFireHeight <= 100.0) {
		fFireHeight /= fAdjust20;
	} else if (fFireHeight > 60.0 && fFireHeight <= 80.0) {
		fFireHeight /= fAdjust15;
	}

	if (!bSampling)
	{
		vHeightVal.push_back(fFireHeight);
	}
	//输出测量结果
	CHAR szFireHeight[10];
	sprintf_s(szFireHeight, "%.1f cm", fFireHeight);
	cv::putText(orgFrame, szFireHeight, cv::Point(p1.x - 60, p1.y - 15), FONT_HERSHEY_COMPLEX_SMALL, 1, corCnts);
}

//通信线程函数
DWORD WINAPI MeasureFire(PVOID pParam)
{
	CImage cImg;
	HDC dcMonitor;
	HDC dcMem;
	dcMonitor = GetDC(hOrgMonitor);
	dcMem = CreateCompatibleDC(dcMonitor);
	bm = CreateCompatibleBitmap(dcMonitor, iFrameWidth,iFrameHeight);
	SelectObject(dcMem, bm);
	//dcAnaMonitor = GetDC(hAnaMonitor);
	while (true)
	{
		switch (iCmd)
		{
		case 0:  //退出分析线程
			//释放内存资源
			if (!cImg.IsNull())
			{
				cImg.ReleaseDC();
				cImg.Destroy();
			}
			DeleteObject(bm);
			DeleteObject(dcMem);
			ReleaseDC(hOrgMonitor, dcMonitor);
			return 0;
			//break;
		case 1:  //实时显示当前画面
			if (cap.read(frame) && !frame.empty())
			{
				try
				{
					cv::resize(frame, frame, cv::Size(iFrameWidth, iFrameHeight), 0, 0, INTER_AREA);
					//画测量基线
					cv::line(frame, cv::Point(0, iBaseLine), cv::Point(iFrameWidth, iBaseLine), corCnts, 1);
					cv::putText(frame, "Base Line", cv::Point(0, iBaseLine - 15), FONT_HERSHEY_COMPLEX_SMALL, 1, corCnts);
					//画检测边界线
					cv::line(frame, cv::Point((iFrameWidth - iBorder) / 2, iBaseLine - 30), cv::Point((iFrameWidth - iBorder) / 2, iBaseLine), corCnts, 1);
					cv::line(frame, cv::Point((iFrameWidth + iBorder) / 2, iBaseLine - 30), cv::Point((iFrameWidth + iBorder) / 2, iBaseLine), corCnts, 1);
					//更新原始显示画面
					MatToCImage(frame, cImg);
					cImg.Draw(dcMonitor, CRect(0, 0, iFrameWidth, iFrameHeight));
				}
				catch (const std::exception&)
				{
					//发生异常时直接获取下一帧进行处理
					continue;
				}
			}
			break;
		case 2:  //启动火焰高度分析
			bFrameReady = FALSE;
			if (cap.read(frame) && !frame.empty())
			{
				try
				{
					cv::resize(frame, frame, cv::Size(iFrameWidth, iFrameHeight), 0, 0, INTER_AREA);
					anaFrame = frame.clone();
					//处理当前帧,计算其中火焰的高度
					MeasureFireInCurFrame(anaFrame);
					//将当前帧的格式转换为窗体可显示的格式
					//MatToCImage(threshFrame, cImg);
					//更新原始显示画面
					MatToCImage(anaFrame, cImg);
					cImg.Draw(dcMonitor, CRect(0, 0, iFrameWidth, iFrameHeight));
					//cImg.Draw(dcMem, CRect(0, 0, iFrameWidth, iFrameHeight));

					//2019-4-12
					//打开剪贴板
					//OpenClipboard(NULL);
					//EmptyClipboard();
					//写入剪贴板数据			
					//SetClipboardData(CF_BITMAP, bm);
					//关闭剪贴板
					//CloseClipboard();
					//2019-4-12
				}
				catch (const std::exception&)
				{
					//发生异常时直接获取下一帧进行处理
					continue;
				}
			}
			else
			{
				//读取当前帧失败,应做相应处理
				//...
			}
			bFrameReady = TRUE;
			break;
		}
	}
	
	//while (iCmd != 0 && cap.read(frame) && !frame.empty())
	//{
	//	try
	//	{
	//		anaFrame = frame.clone();
	//		cv::resize(frame, frame, cv::Size(iFrameWidth, iFrameHeight),0,0,INTER_AREA);
	//		//cv::rotate(curFrame, curFrame, ROTATE_90_CLOCKWISE);
	//		//处理当前帧,计算其中火焰的高度
	//		MeasureFireInCurFrame(anaFrame, threshFrame);
	//		//将当前帧的格式转换为窗体可显示的格式
	//		//MatToCImage(threshFrame, cImg);
	//		//更新原始显示画面
	//		MatToCImage(frame, cOrgImg);
	//		cOrgImg.Draw(dcOrgMonitor, CRect(0, 0, iFrameWidth, iFrameHeight));
	//		cOrgImg.Draw(dcMem, CRect(0, 0, iFrameWidth, iFrameHeight));

	//		//2019-4-12
	//		//打开剪贴板
	//		OpenClipboard(NULL);
	//		EmptyClipboard();
	//		//写入剪贴板数据			
	//		SetClipboardData(CF_BITMAP, bm);
	//		//关闭剪贴板
	//		CloseClipboard();
	//		//2019-4-12
	//	}
	//	catch (const std::exception&)
	//	{
	//		//发生异常时直接获取下一帧进行处理
	//		continue;
	//	}
	//}
	
	
}
#pragma endregion

#pragma region 窗体事件函数:试验控制面板

BOOL OnCtrlPanelInit(HWND hWndDlg, HWND hwndFocus, LPARAM lParam)
{
	WCHAR valBaseLine[4] = { 0 };  //基线位置
	WCHAR valBorder[4] = { 0 };    //检测边界
	WCHAR valThresh[4] = { 0 };    //亮度阀值
	WCHAR valScale[9] = { 0 };     //转换系数
	//设置基线范围
	SendMessage(GetDlgItem(hWndDlg,IDC_SPINBASELINE), UDM_SETRANGE,0L, MAKELPARAM(iFrameHeight,0));
	//设置可检测范围
	SendMessage(GetDlgItem(hWndDlg, IDC_SPINBORDER), UDM_SETRANGE, 0L, MAKELPARAM(iFrameWidth / 2, 0));
	//设置初始基线值
	swprintf_s(valBaseLine, L"%d", iBaseLine);
	Edit_SetText(GetDlgItem(hWndDlg, IDC_EDITBASELINE), valBaseLine);
	//设置初始检测边界位置
	swprintf_s(valBorder, L"%d", iBorder);
	Edit_SetText(GetDlgItem(hWndDlg, IDC_EDITBORDER), valBorder);
	//设置亮度阀值
	swprintf_s(valThresh, L"%d", iThreshValue);
	Edit_SetText(GetDlgItem(hWndDlg, IDC_EDITTHRESH), valThresh);
	//设置转换系数
	swprintf_s(valScale, L"%.6f", fScale);
	Edit_SetText(GetDlgItem(hWndDlg, IDC_EDITSCALE), valScale);

	bPanelInitialized = TRUE;
	return TRUE;
}

//UINT OnCtrlPanelNCHitTest(HWND hwnd, int x, int y)
//{
//	return TRUE;
//}

long OnCtrlPanelCommand(HWND hWndDlg, int id, HWND hWndCtl, UINT codeNotify)
{
	switch (id)
	{
	case IDC_BTNSTARTSTOP:
		if (iCmd == 1)
		{
			//启动高度分析
			iCmd = 2;
			//更改按钮显示
			Button_SetText(GetDlgItem(hWndDlg, IDC_BTNSTARTSTOP),TEXT("停止检测"));
			//开始采样,采样周期为1秒
			CreateTimerQueueTimer(&phTimer, NULL, TakeSample, NULL, 0, 1000, WT_EXECUTEDEFAULT);
		}
		else if(iCmd == 2)
		{
			//停止高度分析
			iCmd = 1;
			//更改按钮显示
			Button_SetText(GetDlgItem(hWndDlg, IDC_BTNSTARTSTOP), TEXT("开始检测"));
			//关闭定时器
			if (phTimer)
			{
				DeleteTimerQueueTimer(NULL, phTimer, NULL);
				phTimer = NULL;
			}
			//此为非试验自然结束的终止,应弹出对话框,询问是否打印报告
			PrintPDFFromExcel(L"",vData);
		}
		
		break;
	//基线位置更新
	case IDC_EDITBASELINE:
		//排除先于WM_INITDIALOG执行的响应
		if (!bPanelInitialized)
			break;
		if (codeNotify == EN_CHANGE)
		{
			//更新Base Line位置
			WCHAR newValue[4] = { 0 };
			Edit_GetText(GetDlgItem(hWndDlg, IDC_EDITBASELINE), newValue, 4);
			iBaseLine = _wtoi(newValue);
		}
		break;
	//检测边界位置更新
	case IDC_EDITBORDER:
		//排除先于WM_INITDIALOG执行的响应
		if (!bPanelInitialized)
			break;
		if (codeNotify == EN_CHANGE)
		{
			//更新Border位置
			WCHAR newValue[4] = { 0 };
			Edit_GetText(GetDlgItem(hWndDlg, IDC_EDITBORDER), newValue, 4);
			iBorder = _wtoi(newValue);
		}
		break;
	//火焰高度转换系数更新
	case IDC_EDITSCALE:
		//排除先于WM_INITDIALOG执行的响应
		if (!bPanelInitialized)
			break;
		if (codeNotify == EN_CHANGE)
		{
			//更新火焰高度转换系数
			WCHAR newValue[9] = { 0 };
			Edit_GetText(GetDlgItem(hWndDlg, IDC_EDITSCALE), newValue, 9);
			fScale = static_cast<float>(_wtof(newValue));
		}
		break;
	//火焰轮廓提取阀值更新
	case IDC_EDITTHRESH:
		//排除先于WM_INITDIALOG执行的响应
		if (!bPanelInitialized)
			break;
		if (codeNotify == EN_CHANGE)
		{
			//更新火焰高度转换系数
			WCHAR newValue[4] = { 0 };
			Edit_GetText(GetDlgItem(hWndDlg, IDC_EDITTHRESH), newValue, 4);
			iThreshValue = _wtoi(newValue);
		}
		break;
	default:
		break;
	}
	return TRUE;
}

#pragma endregion

#pragma region 窗体函数:试验控制面板

INT_PTR CALLBACK CtrlPanelProc(HWND hWndDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
		//WM_INITDIALOG
		HANDLE_MSG(hWndDlg, WM_INITDIALOG, OnCtrlPanelInit);
		//WM_NCHITTEST
		//HANDLE_MSG(hWndDlg, WM_NCHITTEST, OnCtrlPanelNCHitTest);
		//WM_COMMAND
		HANDLE_MSG(hWndDlg, WM_COMMAND, OnCtrlPanelCommand);
		//WM_NOTIFY
		//HANDLE_MSG(hWndDlg, WM_NOTIFY, OnExpPanelNotify);
	}


	return FALSE;
}

#pragma endregion

#pragma region 窗体事件函数: 主窗体...

//WM_CREATE
BOOL OnAppCreate(HWND hWnd, LPCREATESTRUCT lpCreateStruct)
{
	//TEXTMETRIC tm;

	//HDC hDC = GetDC(hWnd);
	//GetTextMetrics(hDC, &tm);
	//ReleaseDC(hWnd, hDC);
	GetClientRect(hWnd, &rcMainArea);

	/*rcArea.right = 20 + iFrameWidth + (10 + (tm.tmHeight + tm.tmExternalLeading) + 6 * tm.tmAveCharWidth + 5);
	iStartX = ((rcMainArea.right - rcMainArea.left) - 2 * iFrameWidth - MARGIN_MONITOR_H) / 2;
	rcArea.left = iStartX + iFrameWidth + (10 + (tm.tmHeight + tm.tmExternalLeading) + 5) + MARGIN_MONITOR_H - 20;
	rcArea.top = MARGIN_MONITOR_V - 15;
	rcArea.bottom = 15 + iFrameHeight + (10 + 2 * (tm.tmHeight + tm.tmExternalLeading) + 5);*/

	//创建显示
	//1.创建原始画面显示控件
	hOrgMonitor = CreateWindow(TEXT("STATIC"), NULL,WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
		MARGIN_OUTTER, MARGIN_OUTTER, iFrameWidth, iFrameHeight, hWnd, (HMENU)NULL, instance, NULL);

	//2.创建分析画面显示组件
	//hAnaMonitor = CreateWindow(TEXT("STATIC"), NULL, WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
		//0, 0, 0, 0, hWnd, (HMENU)NULL, instance, NULL);

	//3.创建控制面板
	hCtrlPanel = CreateDialog(instance, MAKEINTRESOURCE(IDD_CTRLPANEL), hWnd, CtrlPanelProc);
	//获取试验控制面板最小显示尺寸
	GetClientRect(hCtrlPanel, &rcPanelArea);
	iPanelWidth = rcPanelArea.right - rcPanelArea.left;
	iPanelHeight = rcPanelArea.bottom - rcPanelArea.top;
	ShowWindow(hCtrlPanel, SW_SHOW);
	//4.创建曲线显示窗口
	rcChartArea.left = MARGIN_OUTTER + MARGIN_INNER + iFrameWidth;
	rcChartArea.right = (LONG)(1.6 * iFrameWidth) - MARGIN_OUTTER;
	rcChartArea.top = MARGIN_OUTTER;
	rcChartArea.bottom = rcChartArea.top + iFrameHeight;
	DashChart::Initialze(instance);
	pChart = DashChart::CreateChart(hWnd, _T(""), _T("Time(s)"), _T("Height(cm)"), 0, 1800, 0, 400, 180, 50, rcChartArea);
	hChartWnd = pChart->GetWindowHandle();
	//增加显示序列,以显示火焰高度曲线
	pChart->AddSerial(Serial(TEXT("Height"), vData, Color(255, 0, 0), 2));
	//创建子线程负责测量火焰高度
	thVideoThread = CreateThread(NULL, 0, MeasureFire, (PVOID)hWnd, 0, (LPDWORD)&dwVideoThread);
	//thVideoThread = CreateThread(NULL, 0, MeasureFire, (PVOID)hWnd, CREATE_SUSPENDED, (LPDWORD)&dwVideoThread);

	return TRUE;
}

long OnAppSize(HWND hWnd, UINT state, int cx, int cy)
{
	MoveWindow(hCtrlPanel, (cx - iPanelWidth) / 2, MARGIN_OUTTER + MARGIN_INNER + iFrameHeight,
		iPanelWidth, iPanelHeight, TRUE);
	
	return 0;
}

long OnAppCommand(HWND hWnd, int id, HWND hWndCtl, UINT codeNotify)
{
	switch (id)
	{
	case ID_ABOUT:
		//显示"关于"对话框
		DialogBoxParamW(instance, MAKEINTRESOURCE(IDD_ABOUT), hWnd, AboutWndProc, (LPARAM)0L);
		break;

	case ID_QUIT:
		//关闭定时器
		if (phTimer)
		{
			DeleteTimerQueueTimer(NULL, phTimer, NULL);
			phTimer = NULL;
		}
		iCmd = 0;//指定退出命令
		Sleep(100);
		//关闭摄像头
		if (cap.isOpened())
			cap.release();
		//等待视频线程退出
		WaitForSingleObject(thVideoThread, INFINITE);
		//关闭GDI+
		GdiplusShutdown(gdiplusToken);
		//关闭OLE服务
		CoUninitialize();
		//退出主程序
		PostQuitMessage(0);
		//终止程序
		/*if (hWndMain == hWnd)
			PostQuitMessage(0);
		else
			DestroyWindow(hWnd);*/
		break;
	case IDC_SPINBASELINE:
		MessageBox(NULL, TEXT("hello"), TEXT(""), MB_OK);
		break;
	default:
		break;
	}
	return 0;
}

long OnAppDestroy(HWND hWnd)
{
	//关闭定时器
	if (phTimer)
	{
		DeleteTimerQueueTimer(NULL, phTimer, NULL);
		phTimer = NULL;
	}
	iCmd = 0;//指定推出命令
	Sleep(100);
	//关闭摄像头
	if (cap.isOpened())
		cap.release();
	//等待视频线程退出
	WaitForSingleObject(thVideoThread, INFINITE);
	//关闭GDI+
	GdiplusShutdown(gdiplusToken);
	//关闭OLE服务
	CoUninitialize();
	//退出主程序
	PostQuitMessage(0);
	/*if (hWndMain == hWnd)
		PostQuitMessage(0);
	else
		DestroyWindow(hWnd);*/

	return 0;
}

#pragma endregion

#pragma region 窗体函数:主窗体

//主窗体函数
LRESULT CALLBACK MainWinProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_MOUSEWHEEL)
	{
		SendMessage(pChart->GetWindowHandle(), message, wParam, lParam);
	}
	switch (message)
	{
		//WM_CREATE
		HANDLE_MSG(hWnd, WM_CREATE, OnAppCreate);
		//WM_SIZE
		HANDLE_MSG(hWnd, WM_SIZE, OnAppSize);
		//WM_COMMAND
		HANDLE_MSG(hWnd, WM_COMMAND, OnAppCommand);
		//WM_PAINT
		//HANDLE_MSG(hWnd, WM_PAINT, OnPaint);
		//WM_ERASEBKGND 
		//HANDLE_MSG(hWnd, WM_ERASEBKGND, OnChartEraseBG);
		//WM_DESTROY
		HANDLE_MSG(hWnd, WM_DESTROY, OnAppDestroy);
	}
	return DefWindowProc(hWnd, message, wParam, lParam);
}

#pragma endregion

#pragma region 主程序入口

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR szCmdLine, int iCmdShow)
{
	instance = hInstance;
	//全局初始化
	if (!GlobalInitialize())
	{
		MessageBox(NULL, (strErrMsg += TEXT("\n请联系管理员!")), szAppTitle, MB_ICONERROR);
		return 0;
	}
	//创建主窗体实例
	int iWidth = (int)iFrameWidth * 2.6 + MARGIN_INNER + 2 * MARGIN_OUTTER;
	int iHeight = iFrameHeight + 180 + MARGIN_INNER + 2 * MARGIN_OUTTER;
	hWndMain = CreateWindow(szWndCls_MainFrame,
		szAppTitle,
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN |
		WS_CLIPSIBLINGS | WS_MINIMIZEBOX,
		0,
		0,
		iWidth,
		iHeight,
		NULL,
		LoadMenu(hInstance,MAKEINTRESOURCE(IDR_MAINMENU)),
		hInstance,
		NULL);

	RECT rect;
	SystemParametersInfo(SPI_GETWORKAREA, 0, &rect, 0);
	MoveWindow(hWndMain, (rect.right - rect.left - iWidth) / 2, (rect.bottom - rect.top - iHeight) / 2,
		iWidth, iHeight, FALSE);
	//显示主窗体
	ShowWindow(hWndMain, SW_SHOW);
	UpdateWindow(hWndMain);

	//开始主窗体消息循环
	while (GetMessage(&msg, NULL, 0, 0))
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	return static_cast<int>(msg.wParam);
}

#pragma endregion
