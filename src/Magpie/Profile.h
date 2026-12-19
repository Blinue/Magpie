#pragma once
#include "ScalingOptions.h"

namespace Magpie {

enum class InitialWindowedScaleFactor {
	Auto,
	x1_25,
	x1_5,
	x1_75,
	x2,
	x3,
	Custom,
	COUNT
};

enum class CursorScaling {
	x0_5,
	x0_75,
	NoScaling,
	x1_25,
	x1_5,
	x2,
	Source,
	Custom,
	COUNT
};

enum class AutoScale {
	Disabled,
	Fullscreen,
	Windowed,
	COUNT
};

struct Profile {
	void Copy(const Profile& other) noexcept {
		scalingMode = other.scalingMode;
		autoScale = other.autoScale;
		initialWindowedScaleFactor = other.initialWindowedScaleFactor;
		customInitialWindowedScaleFactor = other.customInitialWindowedScaleFactor;
		fullscreenInitialToolbarState = other.fullscreenInitialToolbarState;
		windowedInitialToolbarState = other.windowedInitialToolbarState;
		screenshotsDir = other.screenshotsDir;
		screenshotFilenameTemplate = other.screenshotFilenameTemplate;
		cursorScaling = other.cursorScaling;
		customCursorScaleFactor = other.customCursorScaleFactor;
		autoHideCursorDelay = other.autoHideCursorDelay;
		cropping = other.cropping;
		captureMethod = other.captureMethod;
		graphicsCardId = other.graphicsCardId;
		maxFrameRate = other.maxFrameRate;
		multiMonitorUsage = other.multiMonitorUsage;
		cursorInterpolationMode = other.cursorInterpolationMode;
		launchParameters = other.launchParameters;
		outputAlignment = other.outputAlignment;
		scalingFlags = other.scalingFlags;
		
		isCroppingEnabled = other.isCroppingEnabled;
		isFrameRateLimiterEnabled = other.isFrameRateLimiterEnabled;
		isAutoHideCursorEnabled = other.isAutoHideCursorEnabled;
	}

	DEFINE_FLAG_ACCESSOR(Is3DGameMode, ScalingFlags::Is3DGameMode, scalingFlags)
	DEFINE_FLAG_ACCESSOR(IsAdvancedColorScreenshot, ScalingFlags::AdvancedColorScreenshot, scalingFlags)
	DEFINE_FLAG_ACCESSOR(IsCaptureTitleBar, ScalingFlags::CaptureTitleBar, scalingFlags)
	DEFINE_FLAG_ACCESSOR(IsAdjustCursorSpeed, ScalingFlags::AdjustCursorSpeed, scalingFlags)
	DEFINE_FLAG_ACCESSOR(IsDirectFlipDisabled, ScalingFlags::DisableDirectFlip, scalingFlags)

	// 出错时返回空
	std::filesystem::path GetScreenshotsDir() const noexcept;

	void SetScreenshotsDir(const std::filesystem::path& value) noexcept;

	bool CanLaunch() const noexcept;

	void Launch() const noexcept;

	winrt::fire_and_forget OpenProgramLocation() const noexcept;

	// 默认规则 name、pathRule 和 classNameRule 均为空
	std::wstring name;

	// 对于打包应用，pathRule 存储 AUMID
	std::wstring pathRule;
	std::wstring classNameRule;

	// 允许 exe 和 lnk
	std::filesystem::path launcherPath;

	AutoScale autoScale = AutoScale::Disabled;

	InitialWindowedScaleFactor initialWindowedScaleFactor = InitialWindowedScaleFactor::Auto;
	float customInitialWindowedScaleFactor = 1.25f;

	ToolbarState fullscreenInitialToolbarState = ToolbarState::AutoHide;
	ToolbarState windowedInitialToolbarState = ToolbarState::AutoHide;
	// 为空表示 FOLDERID_Screenshots，支持绝对路径和相对路径
	std::filesystem::path screenshotsDir;
	std::string screenshotFilenameTemplate;
	std::string screenshotEncoderId = "*/png";
	// imageEncoderFullId -> (optionId -> value)
	phmap::flat_hash_map<std::string, phmap::flat_hash_map<std::string, OptionValue>> screenshotEncoderParams;

	CursorScaling cursorScaling = CursorScaling::NoScaling;
	float customCursorScaleFactor = 1.0;

	// 0.1~5
	float autoHideCursorDelay = 3.0f;

	Cropping cropping{};
	// -1 表示原样
	int scalingMode = -1;
	CaptureMethod captureMethod = CaptureMethod::GraphicsCapture;
	GraphicsCardId graphicsCardId;
	MultiMonitorUsage multiMonitorUsage = MultiMonitorUsage::Closest;
	CursorInterpolationMode cursorInterpolationMode = CursorInterpolationMode::Bicubic;

	// 10~1000
	float maxFrameRate = 60.0f;

	std::wstring launchParameters;
	OutputAlignment outputAlignment = OutputAlignment::Center;

	ScalingFlags scalingFlags = ScalingFlags::AdjustCursorSpeed;

	bool isPackaged = false;
	bool isCroppingEnabled = false;
	bool isFrameRateLimiterEnabled = false;
	bool isAutoHideCursorEnabled = false;
};

}
