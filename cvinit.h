#include <opencv2/opencv.hpp>
#include<iostream>

#include <thread>
#include <winsock2.h>

#include <Windows.h>
#include <mmsystem.h>
#include <fstream>
#include <vector>

using namespace cv;
using namespace std;

//视频参数
VideoCapture cap;    //视频捕捉对象
VideoWriter wri_video; //视频写入对象
Mat frame;  //视频帧
bool isRunning = true;  // 控制线程运行的标志
mutex mtx; // 互斥锁，保护共享资源
mutex videoMutex; // 互斥锁，保护视频资源
int besent;   //判断视频传输是否结束
int cameraId = 0;
CString VideoPath;
CString SoundPath;
//const int PORT = 8080;
const int AUDIO_PORT = 8081;
const int BUFFER_SIZE = 4096; // 64KB缓冲区65536


