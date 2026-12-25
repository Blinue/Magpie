#pragma once
#ifdef MP_DEBUG_INFO
#include "Singleton.h"

namespace Magpie {

struct DebugInfo : Singleton<DebugInfo> {
	friend Singleton<DebugInfo>;

	// 模拟低速 GPU
	float gpuSlowDownFactor = 0.0f;
	// 缩放窗口的不透明度
	uint8_t scalingWindowOpacity = 255;
	// 启用 GPU-based validation
	bool enableGPUBasedValidation = false;
	// 禁用 GPU 的动态时钟频率调整，需要启用开发人员模式
	bool enableStablePower = false;
	// 窗口模式缩放时把用于调整窗口尺寸的辅助窗口标示出来
	bool highlightBorder = false;
	// 验证 DirtyRectsOptimizer 的正确性，特定路径下消耗大量 CPU 时间
	bool validateDirtyRectsOptimizer = false;
	// 启用动态检查重复帧的预测正确率统计，稍微增加 GPU 负载
	bool enableStatisticsForDynamicDuplicateFrameDetection = false;

	// 用于同步对下面成员的访问
	wil::srwlock lock;

	// 生产者当前帧序号
	uint32_t producerFrameNumber = 1;
	// 消费者者当前帧序号
	uint32_t consumerFrameNumber = 0;
	// 消费者落后生产者的帧数
	uint32_t consumerLatency = 0;

	// 下面几个成员用于测量捕获帧被 DWM 呈现到被 Magpie 呈现的延迟

	// 捕获的帧被 DWM 呈现的时间
	int64_t dtmDwmQPC = 0;
	// 追踪的帧的帧序号
	uint32_t dtmFrameNumer = 0;
	// 此帧被呈现前的交换链 VSync 计数，用于判断是否已被呈现
	uint32_t dtmSwapChainRefreshCount = 0;
	// 单位为微秒。允许小于 0，即 Magpie 比 DWM 更早呈现
	int32_t dwmToMagpieLatency = 0;

	// 下面几个成员用于测量从捕获到呈现的耗时

	// 捕获帧到达时间
	int64_t ctpCaptureQPC = 0;
	// 捕获帧
	void* ctpCapturedFrame = nullptr;
	// 追踪的帧的帧序号
	uint32_t ctpFrameNumer = 0;
	// 单位为微秒
	uint32_t captureToPresentLatency = 0;

	// 下面几个成员用于统计动态检测重复帧时预测的正确率

	// 总计跳过的帧数量
	uint32_t ddfdSkippedFrameCount = 0;
	// 跳过的帧中预测错误的帧数量
	uint32_t ddfdWrongPredictionCount = 0;

	// 下面几个成员用于调试截图功能

	// 统计最大亮度的着色器的用时
	float ssFindMaxLuminaceTiming = 0.0f;
	// 制作颜色数据缓冲区的着色器的用时
	float ssPackTiming = 0.0f;
	// 统计出的最大色度偏移比例
	float ssMaxRRatio = 0.0f;
	float ssMaxGRatio = 0.0f;
	float ssMaxBRatio = 0.0f;
	// 统计出的最大亮度
	float ssMaxLuminace = 0.0f;

private:
	DebugInfo() = default;
};

}

#endif
