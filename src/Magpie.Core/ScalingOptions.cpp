#include "pch.h"
#include "ScalingOptions.h"
#include "Logger.h"
#include "StrHelper.h"

namespace Magpie {

static std::string LogParameters(const phmap::flat_hash_map<std::string, float>& params) noexcept {
	std::string result;

	if (params.empty()) {
		result = "无";
	} else {
		for (const auto& pair : params) {
			result.append(fmt::format("\n\t\t\t\t{}: {}", pair.first, pair.second));
		}
	}
	
	return result;
}

static std::string LogEffects(const SmallVectorImpl<EffectOption>& effects) noexcept {
	std::string result;
	for (const EffectOption& effect : effects) {
		result.append(fmt::format(R"(
		{}
			scalingType: {}
			scale: {},{}
			parameters: {})",
			effect.name,
			(int)effect.scalingType,
			effect.scale.first, effect.scale.second,
			LogParameters(effect.parameters)
		));
	}
	return result;
}

static std::string LogOptionValues(const phmap::flat_hash_map<std::string, OptionValue>& options) noexcept {
	std::string result;
	for (const auto& pair : options) {
		result.append("\n\t\t");
		result.append(pair.first);
		result.append(": ");
		switch (pair.second.index()) {
		case 0:
			result.append(std::get<0>(pair.second) ? "true" : "false");
			break;
		case 1:
			result.append(StrHelper::ToString(std::get<1>(pair.second)));
			break;
		case 2:
			result.append(StrHelper::ToString(std::get<2>(pair.second)));
			break;
		default:
			result.append(std::get<3>(pair.second));
			break;
		}
	}
	return result;
}

void ScalingOptions::Prepare() noexcept {
	assert(!effects.empty());
	assert(cropping.Left >= 0 && cropping.Top >= 0 &&
		cropping.Right >= 0 && cropping.Bottom >= 0);
	assert(minFrameRate >= 0);
	assert(!maxFrameRate.has_value() || *maxFrameRate > 0);
	assert(cursorScaleFactor >= 0);
	assert(!autoHideCursorDelay.has_value() || *autoHideCursorDelay > 0);
	assert(initialWindowedScaleFactor >= 0);
	assert(!overlayOptions.scaleShortcut.empty());
	assert(!overlayOptions.windowedModeScaleShortcut.empty());
	assert(!overlayOptions.takeScreenshotShortcut.empty());
	assert(showToast && showError && save);
	assert(maxProducerInFlightFrames >= 1 && maxProducerInFlightFrames <= 3);

	// GDI 和 DwmSharedSurface 不支持捕获标题栏
	IsCaptureTitleBar(IsCaptureTitleBar() &&
		captureMethod != CaptureMethod::GDI && captureMethod != CaptureMethod::DwmSharedSurface);

	if (IsWindowedMode()) {
		IsAllowScalingMaximized(false);
		IsSimulateExclusiveFullscreen(false);
	}

	if (Is3DGameMode()) {
		duplicateFrameDetectionMode = DuplicateFrameDetectionMode::Never;
	}

	// 为 screenshotFilenameTemplate 设置默认值。screenshotsDir 可以为空，
	// 将显示错误消息。
	if (screenshotFilenameTemplate.empty()) {
		screenshotFilenameTemplate = "%PN:20%";
	}

	// 默认导出截图为 PNG
	if (screenshotEncoderId.empty()) {
		screenshotEncoderId = "*/png";
	}

	Logger::Get().Info(fmt::format(R"(缩放选项
	effects: {}
	IsWindowedMode: {}
	IsDebugMode: {}
	IsBenchmarkMode: {}
	UseWarp: {}
	IsTopmostDisabled: {}
	IsFP16Disabled: {}
	IsEffectCacheDisabled: {}
	IsFontCacheDisabled: {}
	IsSaveEffectSources: {}
	IsWarningsAreErrors: {}
	IsInlineParams: {}
	IsTouchSupportEnabled: {}
	IsAllowScalingMaximized: {}
	IsSimulateExclusiveFullscreen: {}
	Is3DGameMode: {}
	IsCaptureTitleBar: {}
	IsAdjustCursorSpeed: {}
	IsDirectFlipDisabled: {}
	cropping: {},{},{},{}
	graphicsCardId:
		idx: {}
		venderId: {}
		deviceId: {}
	minFrameRate: {}
	maxFrameRate: {}
	cursorScaleFactor: {}
	captureMethod: {}
	multiMonitorUsage: {}
	cursorInterpolationMode: {}
	autoHideCursorDelay: {}
	duplicateFrameDetectionMode: {}
	fullscreenInitialToolbarState: {}
	windowedInitialToolbarState: {}
	initialWindowedScaleFactor: {}
	highestShaderModel: {}
	screenshotsDir: {}
	screenshotFilenameTemplate: {}
	screenshotEncoderId: {}
	screenshotEncoderOptions: {})",
		LogEffects(effects),
		IsWindowedMode(),
		IsDebugMode(),
		IsBenchmarkMode(),
		UseWarp(),
		IsTopmostDisabled(),
		IsFP16Disabled(),
		IsEffectCacheDisabled(),
		IsFontCacheDisabled(),
		IsSaveEffectSources(),
		IsWarningsAreErrors(),
		IsInlineParams(),
		IsTouchSupportEnabled(),
		IsAllowScalingMaximized(),
		IsSimulateExclusiveFullscreen(),
		Is3DGameMode(),
		IsCaptureTitleBar(),
		IsAdjustCursorSpeed(),
		IsDirectFlipDisabled(),
		cropping.Left, cropping.Top, cropping.Right, cropping.Bottom,
		graphicsCardId.idx,
		graphicsCardId.vendorId,
		graphicsCardId.deviceId,
		minFrameRate,
		maxFrameRate.value_or(0.0f),
		cursorScaleFactor,
		(uint32_t)captureMethod,
		(uint32_t)multiMonitorUsage,
		(uint32_t)cursorInterpolationMode,
		autoHideCursorDelay.value_or(0.0f),
		(uint32_t)duplicateFrameDetectionMode,
		(uint32_t)fullscreenInitialToolbarState,
		(uint32_t)windowedInitialToolbarState,
		initialWindowedScaleFactor,
		(uint32_t)highestShaderModel,
		StrHelper::UTF16ToUTF8(screenshotsDir.native()),
		screenshotFilenameTemplate,
		screenshotEncoderId,
		LogOptionValues(screenshotEncoderOptions)
	));
}

}
