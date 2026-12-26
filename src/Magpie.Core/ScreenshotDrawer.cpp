#include "pch.h"
#include "ScreenshotDrawer.h"
#include "CommandContext.h"
#include "DebugInfo.h"
#include "DescriptorHeap.h"
#include "DirectXHelper.h"
#include "EffectDrawerBase.h"
#include "GpuResourceManager.h"
#include "ImageEncoderFactory.h"
#include "LocalizationService.h"
#include "ScalingWindow.h"
#include "ScreenshotFilenameTemplateHelper.h"
#include "shaders/ScreenshotCS.h"
#include "shaders/ScreenshotCS_HDR.h"
#include "shaders/ScreenshotCS_HDR_SM5.h"
#include "shaders/ScreenshotCS_SM5.h"
#include "shaders/ScreenshotCS_Tonemapping_HDR.h"
#include "shaders/ScreenshotCS_Tonemapping_HDR_SM5.h"
#include "shaders/ScreenshotCS_Tonemapping_WCG.h"
#include "shaders/ScreenshotCS_Tonemapping_WCG_SM5.h"
#include "shaders/ScreenshotCS_WCG.h"
#include "shaders/ScreenshotCS_WCG_SM5.h"
#include "shaders/StatisticsCS.h"
#include "shaders/StatisticsCS_NoLuminance.h"
#include "shaders/StatisticsCS_NoLuminance_SM5.h"
#include "shaders/StatisticsCS_SM5.h"
#include "TextureHelper.h"
#include "Win32Helper.h"

namespace Magpie {

ScreenshotDrawer::~ScreenshotDrawer() {
	// 等待截图完成
	MSG msg;
	while (_pendingScreenshotCount != 0) {
		// 必须处理消息队列，否则协程无法执行
		WaitMessage();

		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
			DispatchMessage(&msg);
		}
	}

	assert(_screenshotDatas.empty());
}

bool ScreenshotDrawer::Initialize(
	D3D12Context& d3d12Context,
	const winrt::DispatcherQueue& dispatcher,
	const ColorInfo& colorInfo
) noexcept {
	_d3d12Context = &d3d12Context;
	_dispatcher = dispatcher;
	_colorInfo = colorInfo;

#ifdef MP_DEBUG_INFO
	// 最多两个 pass
	D3D12_QUERY_HEAP_DESC queryHeapDesc = {
		.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP,
		.Count = 3
	};
	HRESULT hr = _d3d12Context->GetDevice()->CreateQueryHeap(
		&queryHeapDesc, IID_PPV_ARGS(&_debugQueryHeap));
	if (FAILED(hr)) {
		Logger::Get().ComError("CreateQueryHeap 失败", hr);
		return false;
	}

	hr = d3d12Context.GetCommandQueue()->GetTimestampFrequency(&_debugTimestampFrequency);
	if (FAILED(hr)) {
		Logger::Get().ComError("ID3D12CommandQueue::GetTimestampFrequency 失败", hr);
		return false;
	}
#endif

	return true;
}

HRESULT ScreenshotDrawer::Draw(
	ComputeContext& computeContext,
	uint32_t textureSrvOffset,
	SizeU textureSize,
	uint64_t frameFenceValue
) noexcept {
	return _DrawImpl(computeContext, textureSrvOffset,
		nullptr, EffectTextureFormat::UNKNOWN, textureSize, frameFenceValue);
}

HRESULT ScreenshotDrawer::Draw(
	ComputeContext& computeContext,
	ID3D12Resource* texture,
	EffectTextureFormat textureFormat,
	SizeU textureSize,
	uint64_t frameFenceValue)
	noexcept {
	return _DrawImpl(computeContext, UINT_MAX,
		texture, textureFormat, textureSize, frameFenceValue);
}

static bool IsExportDataValid(
	const EffectDrawerExportData& exportData,
	uint64_t& bufferSize,
	void*& readbackBufferData
) noexcept {
	if (!exportData.readbackBufferAllocation ||
		exportData.textureSize == SizeU{} ||
		exportData.textureSize.width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
		exportData.textureSize.height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
		exportData.textureFormat <= EffectTextureFormat::COLOR_SPACE_ADAPTIVE ||
		exportData.textureFormat >= EffectTextureFormat::COUNT) {
		return false;
	}

	uint32_t texelSize = EFFECT_TEXTURE_FORMAT_PROPS[(uint32_t)exportData.textureFormat].texelSize;
	uint32_t rowSize = exportData.textureSize.width * texelSize;

	if (exportData.rowPitch < rowSize) {
		return false;
	}

	ID3D12Resource* buffer = exportData.readbackBufferAllocation->GetResource();
	D3D12_RESOURCE_DESC desc = buffer->GetDesc();

	if (desc.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER) {
		return false;
	}

	bufferSize = exportData.rowPitch * size_t(exportData.textureSize.height - 1) + rowSize;
	if (desc.Width < bufferSize) {
		return false;
	}

	// CPU 需读取整个缓冲区
	HRESULT hr = buffer->Map(0, nullptr, &readbackBufferData);
	if (FAILED(hr)) {
		Logger::Get().ComError("ID3D12Resource::Map 失败", hr);
		return false;
	}

	return true;
}

void ScreenshotDrawer::ExportInternalTexture(
	EffectDrawerExportData&& exportData,
	uint64_t frameFenceValue,
	uint32_t effectIdx
) noexcept {
	uint64_t bufferSize;
	void* readbackBufferData;
	if (IsExportDataValid(exportData, bufferSize, readbackBufferData)) {
		_screenshotDatas.push_back(_ScreenshotData{
			.fenceValue = frameFenceValue,
			.readbackBufferAllocation = std::move(exportData.readbackBufferAllocation),
			.readbackBufferData = readbackBufferData,
			.textureSize = exportData.textureSize,
			.textureFormat = exportData.textureFormat,
			.rowPitch = exportData.rowPitch,
			.bufferSize = bufferSize,
			.colorInfo = _colorInfo
		});
	} else {
		Logger::Get().Error(fmt::format("EffectDrawer[{}] 导出内部纹理失败", effectIdx));

		if (exportData.readbackBufferAllocation) {
			_d3d12Context->GetGpuResourceManager().RetireResource(
				std::move(exportData.readbackBufferAllocation), false);
		}

		// readbackBufferData 为空表示截图失败
		_screenshotDatas.push_back(_ScreenshotData{});
	}
}

void ScreenshotDrawer::OnColorInfoChanged(const ColorInfo& colorInfo) noexcept {
	const winrt::AdvancedColorKind oldKind = _colorInfo.kind;

	_colorInfo = colorInfo;

	if (colorInfo.kind != oldKind) {
		_statisticsPSO = nullptr;
		_screenshotPSO = nullptr;
	}
}

static void AppendSuffixToScreenshotFilename(std::wstring& screenshotFileName) noexcept {
	const ScalingOptions& options = ScalingWindow::Get().Options();

	uint32_t suffixNum = 1;

	WIN32_FIND_DATA findData{};
	wil::unique_hfind hFind(FindFirstFileEx(
		StrHelper::Concat(options.screenshotsDir.native(), L"\\", screenshotFileName, L"*").c_str(),
		FindExInfoBasic, &findData, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH));
	if (hFind) {
		do {
			std::wstring_view fileName(findData.cFileName);

			// 不考虑扩展名
			if (size_t dotPos = fileName.find_last_of(L'.'); dotPos != std::wstring_view::npos) {
				fileName.remove_suffix(fileName.size() - dotPos);
			}

			// 文件名重复时格式为 "{baseFileName} ({suffixNum})"

			// 原始文件名视为 1
			if (fileName.size() == screenshotFileName.size()) {
				assert(fileName == screenshotFileName);
				suffixNum = std::max(suffixNum, 2u);
				continue;
			}

			// 后缀至少 4 个字符
			if (fileName.size() < screenshotFileName.size() + 4) {
				continue;
			}

			fileName.remove_prefix(screenshotFileName.size());

			if (!fileName.starts_with(L" (") || !fileName.ends_with(L')')) {
				continue;
			}

			uint32_t curSuffixNum;
			std::string curSuffixNumStr = StrHelper::UTF16ToUTF8(
				std::wstring_view(fileName.data() + 2, fileName.size() - 3));
			const char* end = curSuffixNumStr.data() + curSuffixNumStr.size();

			std::from_chars_result result = std::from_chars(
				curSuffixNumStr.data(), end, curSuffixNum);
			if (result.ec != std::errc{} || result.ptr != end || curSuffixNum < 2) {
				continue;
			}

			suffixNum = std::max(suffixNum, curSuffixNum + 1);
		} while (FindNextFile(hFind.get(), &findData));
	}

	if (suffixNum > 1) {
		screenshotFileName += L" (";
		screenshotFileName += StrHelper::ToWString(suffixNum);
		screenshotFileName += L')';
	}
}

enum class TakeScreenshotResult {
	Success,
	InvalidDirectory,
	InvalidFilenameTemplate,
	InternalError
};

static TakeScreenshotResult ExportScreenshot(
	HWND hwndSrc,
	std::wstring imgFormat,
	SizeU textureSize,
	EffectTextureFormat textureFormat,
	const std::span<uint8_t>& pixelData,
	uint32_t rowPitch,
	const ColorInfo& colorInfo,
	std::wstring& screenshotFileName
) noexcept {
	// 确保截图保存目录存在
	const ScalingOptions& options = ScalingWindow::Get().Options();

	if (options.screenshotsDir.empty()) {
		Logger::Get().Error("screenshotsDir 为空");
		return TakeScreenshotResult::InvalidDirectory;
	}

	if (!Win32Helper::CreateDir(options.screenshotsDir.c_str(), true)) {
		Logger::Get().Error("CreateDir 失败");
		return TakeScreenshotResult::InvalidDirectory;
	}

	// 解析文件名模板
	{
		std::string fileNameUtf8;
		if (!ScreenshotFilenameTemplateHelper::Apply(
			options.screenshotFilenameTemplate, hwndSrc, fileNameUtf8)) {
			Logger::Get().Error("ScreenshotFilenameTemplateHelper::Apply 失败");
			return TakeScreenshotResult::InvalidFilenameTemplate;
		}

		screenshotFileName = StrHelper::UTF8ToUTF16(fileNameUtf8);
	}

	std::filesystem::path screenshotPath;

	// 加锁并提前创建空文件以保证后缀的唯一性
	static wil::srwlock lock;
	{
		auto lk = lock.lock_exclusive();

		AppendSuffixToScreenshotFilename(screenshotFileName);

		screenshotFileName += L'.';
		screenshotFileName += imgFormat;

		screenshotPath = options.screenshotsDir / screenshotFileName;

		CREATEFILE2_EXTENDED_PARAMETERS extendedParams = {
			.dwSize = sizeof(CREATEFILE2_EXTENDED_PARAMETERS),
			.dwFileAttributes = FILE_ATTRIBUTE_NORMAL
		};

		wil::unique_hfile hFile(CreateFile2(
			screenshotPath.c_str(), GENERIC_WRITE, 0, CREATE_ALWAYS, &extendedParams));
		if (!hFile) {
			Logger::Get().Win32Error("CreateFile2 失败");
			return TakeScreenshotResult::InternalError;
		}
	}

	if (textureFormat == EffectTextureFormat::UNKNOWN) {
		HRESULT hr = S_OK;
		uint32_t time = Measure([&] {
			hr = ImageEncoderFactory::Get().EncodeImage(
				options.screenshotEncoderId,
				options.screenshotEncoderParams,
				StrHelper::UTF16ToUTF8(screenshotPath.native()),
				textureSize,
				pixelData,
				rowPitch,
				colorInfo.kind
			);
		});
		if (SUCCEEDED(hr)) {
			Logger::Get().Info(fmt::format("编码 {} 用时 {:.3f}ms",
				StrHelper::UTF16ToUTF8(screenshotFileName), time / 1000.0));
		} else {
			Logger::Get().ComError(StrHelper::Concat("ImageEncoderFactory::EncodeImage(id=\"",
				options.screenshotEncoderId, "\") 失败"), hr);
			return TakeScreenshotResult::InternalError;
		}
	} else {
		HRESULT hr = TextureHelper::SaveDDS(screenshotPath, textureSize, textureFormat, pixelData, rowPitch);
		if (FAILED(hr)) {
			Logger::Get().ComError("TextureHelper::SaveDDS 失败", hr);
			return TakeScreenshotResult::InternalError;
		}
	}

	return TakeScreenshotResult::Success;
}

void ScreenshotDrawer::OnProducerFrameCompleted(uint64_t fenceValue) noexcept {
	for (int i = (int)_screenshotDatas.size() - 1; i >= 0; --i) {
		_ScreenshotData& curData = _screenshotDatas[i];

		if (curData.fenceValue > fenceValue) {
			continue;
		}

#ifdef MP_DEBUG_INFO
		{
			ID3D12Resource* readbackBuffer = curData.debugReadbackBufferAllocation->GetResource();

			void* pData;
			HRESULT hr = readbackBuffer->Map(0, nullptr, &pData);
			if (SUCCEEDED(hr)) {
				UINT64* timestampes = (UINT64*)pData;

				DebugInfo& debugInfo = DebugInfo::Get();

				if (curData.statisticsBufferAllocation) {
					debugInfo.ssFindMaxLuminaceTiming =
						float(timestampes[1] - timestampes[0]) / _debugTimestampFrequency;
					debugInfo.ssPackTiming = float(timestampes[2] - timestampes[1]) / _debugTimestampFrequency;
					debugInfo.ssMaxRRatio = *(float*)(timestampes + 3);
					debugInfo.ssMaxGRatio = *((float*)(timestampes + 3) + 1);
					debugInfo.ssMaxBRatio = *((float*)(timestampes + 3) + 2);
					debugInfo.ssMaxLuminace = *((float*)(timestampes + 3) + 3);
				} else {
					debugInfo.ssFindMaxLuminaceTiming = 0.0f;
					debugInfo.ssPackTiming = float(timestampes[1] - timestampes[0]) / _debugTimestampFrequency;
					debugInfo.ssMaxRRatio = 0.0f;
					debugInfo.ssMaxGRatio = 0.0f;
					debugInfo.ssMaxBRatio = 0.0f;
					debugInfo.ssMaxLuminace = 0.0f;
				}

				CD3DX12_RANGE range = {};
				readbackBuffer->Unmap(0, &range);
			} else {
				Logger::Get().ComError("ID3D12Resource::Map 失败", hr);
			}
		}
#endif

		[&curData, this](winrt::DispatcherQueue dispatcher) -> winrt::fire_and_forget {
			++_pendingScreenshotCount;

			// 确保即使协程出了问题也能恢复 _pendingScreenshotCount
			auto se = wil::scope_exit([&] {
				--_pendingScreenshotCount;
			});

			TakeScreenshotResult result = TakeScreenshotResult::Success;
			std::wstring screenshotFileName;

			if (curData.readbackBufferData) {
				std::wstring imgFormat;
				if (curData.textureFormat == EffectTextureFormat::UNKNOWN) {
					const std::string& encoderId = ScalingWindow::Get().Options().screenshotEncoderId;
					const ImageEncoderMetadata* metadata =
						ImageEncoderFactory::Get().GetEncoderMetadata(encoderId);
					if (metadata) {
						imgFormat = StrHelper::UTF8ToUTF16(metadata->fileExtension);
					} else {
						Logger::Get().Error(StrHelper::Concat("未找到图像编码器 ", encoderId));
						result = TakeScreenshotResult::InternalError;
					}
				} else {
					// 中间纹理导出为 dds
					imgFormat = L"dds";
				}

				if (result == TakeScreenshotResult::Success) {
					SmallVector<uint8_t, 0> pixelData(curData.bufferSize, for_overwrite);
					std::memcpy(pixelData.data(), curData.readbackBufferData, curData.bufferSize);

					HWND hwndSrc = ScalingWindow::Get().SrcHandle();
					SizeU textureSize = curData.textureSize;
					EffectTextureFormat textureFormat = curData.textureFormat;
					uint32_t rowPitch = curData.rowPitch;
					ColorInfo colorInfo = curData.colorInfo;

					// 转到后台导出。从现在开始不要访问 curData
					co_await winrt::resume_background();

					result = ExportScreenshot(hwndSrc, imgFormat, textureSize,
						textureFormat, pixelData, rowPitch, colorInfo, screenshotFileName);
					if (result != TakeScreenshotResult::Success) {
						Logger::Get().Error("ExportScreenshot 失败");
					}

					co_await dispatcher;
				}
			} else {
				// readbackBufferData 为空表示截图失败
				result = TakeScreenshotResult::InternalError;
			}

			LocalizationService& ls = LocalizationService::Get();

			if (result == TakeScreenshotResult::Success) {
				winrt::hstring successMsg = ls.GetLocalizedString(L"Message_ScreenshotSaved");
				ScalingWindow::Get().ShowToast(
					fmt::format(fmt::runtime(std::wstring_view(successMsg)), screenshotFileName));
			} else {
				const wchar_t* errorMsgs[] = {
					L"Message_ScreenshotFailed_InvalidDirectory",
					L"Message_ScreenshotFailed_InvalidFilenameTemplate",
					L"Message_ScreenshotFailed_InternalError"
				};
				ScalingWindow::Get().ShowToast(
					ls.GetLocalizedString(L"Message_ScreenshotFailed_Title"),
					ls.GetLocalizedString(errorMsgs[(size_t)result - 1])
				);
			}
		}(_dispatcher);

		// 释放当前 _ScreenshotData
		if (curData.descriptorBaseOffset != UINT_MAX) {
			auto& descriptorHeap = _d3d12Context->GetDescriptorHeap();
			descriptorHeap.Free(curData.descriptorBaseOffset, curData.hasSRV ? 2 : 1);
		}

		_screenshotDatas.erase(_screenshotDatas.begin() + i);
	}
}

HRESULT ScreenshotDrawer::_InitializeStatisticsRootSignature() noexcept {
	winrt::com_ptr<ID3DBlob> signature;

	CD3DX12_DESCRIPTOR_RANGE1 srvRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0,
		D3D12_DESCRIPTOR_RANGE_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);

	D3D12_ROOT_PARAMETER1 rootParams[] = {
		{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
			.Constants = {
				.Num32BitValues = 2
			}
		},
		{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
			.DescriptorTable = {
				.NumDescriptorRanges = 1,
				.pDescriptorRanges = &srvRange
			}
		},
		{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV,
			.Descriptor = {
				.Flags = D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE
			}
		}
	};

	// 线性采样使得可以采样四个像素的平均值，即大幅提高性能又可消除杂点。另外边界外返回黑色
	// 以避免边界处的亮点被放大。
	D3D12_STATIC_SAMPLER_DESC samplerDesc = {
		.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR,
		.AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER,
		.AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER,
		.AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER,
		.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
		.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK
	};

	CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC rootSignatureDesc(
		(UINT)std::size(rootParams), rootParams, 1, &samplerDesc);

	HRESULT hr = D3DX12SerializeVersionedRootSignature(
		&rootSignatureDesc,
		_d3d12Context->GetRootSignatureVersion(),
		signature.put(),
		nullptr
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("D3DX12SerializeVersionedRootSignature 失败", hr);
		return hr;
	}

	hr = _d3d12Context->GetDevice()->CreateRootSignature(
		0,
		signature->GetBufferPointer(),
		signature->GetBufferSize(),
		IID_PPV_ARGS(&_statisticsRootSignature)
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("CreateRootSignature 失败", hr);
		return hr;
	}

	return S_OK;
}

HRESULT ScreenshotDrawer::_InitializeScreenshotRootSignature(bool needTonemapping) noexcept {
	winrt::com_ptr<ID3DBlob> signature;

	CD3DX12_DESCRIPTOR_RANGE1 srvRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0,
		D3D12_DESCRIPTOR_RANGE_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
	CD3DX12_DESCRIPTOR_RANGE1 uavRange(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, 0,
		D3D12_DESCRIPTOR_RANGE_FLAG_DATA_VOLATILE);

	SmallVector<D3D12_ROOT_PARAMETER1, 4> rootParams;

	rootParams.push_back(D3D12_ROOT_PARAMETER1{
		.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
		.Constants = {
			.Num32BitValues = needTonemapping ? 5u : 4u
		}
	});

	if (needTonemapping) {
		rootParams.push_back(D3D12_ROOT_PARAMETER1{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV,
			.Descriptor = {
				.ShaderRegister = 1,
				.Flags = D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC
			}
		});
	}

	rootParams.push_back(D3D12_ROOT_PARAMETER1{
		.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
		.DescriptorTable = {
			.NumDescriptorRanges = 1,
			.pDescriptorRanges = &srvRange
		}
	});

	rootParams.push_back(D3D12_ROOT_PARAMETER1{
		.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
		.DescriptorTable = {
			.NumDescriptorRanges = 1,
			.pDescriptorRanges = &uavRange
		}
	});

	D3D12_STATIC_SAMPLER_DESC samplerDesc = {
		.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT,
		.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
		.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
		.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
		.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
		.ShaderRegister = 0
	};

	CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC rootSignatureDesc(
		(UINT)rootParams.size(), rootParams.data(), 1, &samplerDesc);

	HRESULT hr = D3DX12SerializeVersionedRootSignature(
		&rootSignatureDesc,
		_d3d12Context->GetRootSignatureVersion(),
		signature.put(),
		nullptr
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("D3DX12SerializeVersionedRootSignature 失败", hr);
		return hr;
	}

	hr = _d3d12Context->GetDevice()->CreateRootSignature(
		0,
		signature->GetBufferPointer(),
		signature->GetBufferSize(),
		IID_PPV_ARGS(&_screenshotRootSignature)
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("CreateRootSignature 失败", hr);
		return hr;
	}

	return S_OK;
}

HRESULT ScreenshotDrawer::_DrawImpl(
	ComputeContext& computeContext,
	uint32_t textureSrvOffset,
	ID3D12Resource* texture,
	EffectTextureFormat textureFormat,
	SizeU textureSize,
	uint64_t frameFenceValue
) noexcept {
	// 把要导出的纹理转换为用于导出截图的格式。
	// SDR: 需做伽马校正
	// WCG: 需转换为 BT.2020 SDR
	// HDR: 需转换为 BT.2020/PQ

	ID3D12Device5* device = _d3d12Context->GetDevice();
	auto& gpuResourceManager = _d3d12Context->GetGpuResourceManager();
	auto& descriptorHeap = _d3d12Context->GetDescriptorHeap();

	const bool needTonemapping = !ScalingWindow::Get().Options().IsAdvancedColorScreenshot() &&
		_colorInfo.kind != winrt::AdvancedColorKind::StandardDynamicRange;

	_ScreenshotData& curData = _screenshotDatas.emplace_back();

	curData.fenceValue = frameFenceValue;
	curData.textureSize = textureSize;
	curData.hasSRV = textureSrvOffset == UINT_MAX;

	if (ScalingWindow::Get().Options().IsAdvancedColorScreenshot()) {
		curData.colorInfo = _colorInfo;
	}

#ifdef MP_DEBUG_INFO
	{
		// 3 个时间戳 + 统计信息
		HRESULT hr = gpuResourceManager.CreateBuffer(
			D3D12_HEAP_TYPE_READBACK,
			3 * sizeof(UINT64) + 4 * sizeof(float),
			D3D12_RESOURCE_FLAG_NONE,
			D3D12_RESOURCE_STATE_COPY_DEST,
			curData.debugReadbackBufferAllocation.put(),
			true
		);
		if (FAILED(hr)) {
			Logger::Get().ComError("GpuResourceManager::CreateBuffer 失败", hr);
			return hr;
		}
	}
#endif

	// 色调映射需要临时缓冲区
	if (needTonemapping) {
		HRESULT hr = gpuResourceManager.CreateBuffer(
			D3D12_HEAP_TYPE_DEFAULT,
			D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT,
			D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
			D3D12_RESOURCE_STATE_COMMON,
			curData.statisticsBufferAllocation.put(),
			// 置零
			true
		);
		if (FAILED(hr)) {
			Logger::Get().ComError("GpuResourceManager::CreateBuffer 失败", hr);
			return hr;
		}
	}
	
	// rgbBufferAllocation 结构为 R16G16B16_UNORM。相邻的两个像素打包到 uint3 中，
	// 确保宽度是 2 的倍数使得不同行的像素不会打包到一起。
	curData.rowPitch = DirectXHelper::Align(textureSize.width, 2) * 6;
	curData.bufferSize = (uint64_t)curData.rowPitch * textureSize.height;

	HRESULT hr = gpuResourceManager.CreateBuffer(
		D3D12_HEAP_TYPE_DEFAULT,
		curData.bufferSize,
		D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
		D3D12_RESOURCE_STATE_COMMON,
		curData.rgbBufferAllocation.put()
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("GpuResourceManager::CreateBuffer 失败", hr);
		return hr;
	}

	hr = gpuResourceManager.CreateBuffer(
		D3D12_HEAP_TYPE_READBACK,
		curData.bufferSize,
		D3D12_RESOURCE_FLAG_NONE,
		D3D12_RESOURCE_STATE_COPY_DEST,
		curData.readbackBufferAllocation.put()
	);
	if (FAILED(hr)) {
		Logger::Get().ComError("GpuResourceManager::CreateBuffer 失败", hr);
		return hr;
	}

	// CPU 需读取整个缓冲区
	hr = curData.readbackBufferAllocation->GetResource()->Map(0, nullptr, &curData.readbackBufferData);
	if (FAILED(hr)) {
		Logger::Get().ComError("ID3D12Resource::Map 失败", hr);
		return hr;
	}

	hr = descriptorHeap.Alloc(curData.hasSRV ? 2 : 1, curData.descriptorBaseOffset);
	if (FAILED(hr)) {
		Logger::Get().ComError("DescriptorHeap::Alloc 失败", hr);
		return hr;
	}

	{
		CD3DX12_CPU_DESCRIPTOR_HANDLE cpuHandle(descriptorHeap.GetCpuHandle(curData.descriptorBaseOffset));

		if (curData.hasSRV) {
			CD3DX12_SHADER_RESOURCE_VIEW_DESC srvDesc = CD3DX12_SHADER_RESOURCE_VIEW_DESC::Tex2D(
				EFFECT_TEXTURE_FORMAT_PROPS[(uint32_t)textureFormat].dxgiFormat, 1);

			device->CreateShaderResourceView(texture, &srvDesc, cpuHandle);
			cpuHandle.Offset(descriptorHeap.GetDescriptorSize());
		}

		CD3DX12_UNORDERED_ACCESS_VIEW_DESC uavDesc =
			CD3DX12_UNORDERED_ACCESS_VIEW_DESC::RawBuffer(UINT(curData.bufferSize / 4));
		device->CreateUnorderedAccessView(
			curData.rgbBufferAllocation->GetResource(), nullptr, &uavDesc, cpuHandle);
	}

#ifdef MP_DEBUG_INFO
	computeContext.GetCommandList()->EndQuery(_debugQueryHeap.get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
#endif

	if (needTonemapping) {
		if (!_statisticsRootSignature) {
			hr = _InitializeStatisticsRootSignature();
			if (FAILED(hr)) {
				Logger::Get().ComError("_InitializeStatisticsRootSignature 失败", hr);
				return hr;
			}
		}
		
		computeContext.SetRootSignature(_statisticsRootSignature.get());

		if (!_statisticsPSO) {
			bool isSM6Supported = _d3d12Context->GetShaderModel() >= D3D_SHADER_MODEL_6_0;

			D3D12_SHADER_BYTECODE psByteCode;
			if (_colorInfo.kind == winrt::AdvancedColorKind::WideColorGamut) {
				psByteCode = DirectXHelper::SelectShader(
					isSM6Supported, StatisticsCS_NoLuminance, StatisticsCS_NoLuminance_SM5);
			} else {
				assert(_colorInfo.kind == winrt::AdvancedColorKind::HighDynamicRange);
				psByteCode = DirectXHelper::SelectShader(
					isSM6Supported, StatisticsCS, StatisticsCS_SM5);
			}

			D3D12_COMPUTE_PIPELINE_STATE_DESC psoDesc = {
				.pRootSignature = _statisticsRootSignature.get(),
				.CS = psByteCode
			};
			hr = _d3d12Context->GetDevice()->CreateComputePipelineState(
				&psoDesc, IID_PPV_ARGS(&_statisticsPSO));
			if (FAILED(hr)) {
				Logger::Get().ComError("CreateComputePipelineState 失败", hr);
				return hr;
			}
		}

		computeContext.SetPipelineState(_statisticsPSO.get());

		{
			DirectXHelper::Constant32 constants[] = {
				{ .floatVal = 1.0f / textureSize.width },
				{ .floatVal = 1.0f / textureSize.height }
			};
			computeContext.SetRoot32BitConstants(0, std::size(constants), constants);
		}

		computeContext.SetRootDescriptorTable(
			1, curData.hasSRV ? curData.descriptorBaseOffset : textureSrvOffset);

		computeContext.SetRootUnorderedAccessView(
			2, curData.statisticsBufferAllocation->GetResource()->GetGPUVirtualAddress());

		constexpr uint32_t BLOCK_SIZE = 32;
		computeContext.Dispatch(
			(textureSize.width + BLOCK_SIZE - 1) / BLOCK_SIZE,
			(textureSize.height + BLOCK_SIZE - 1) / BLOCK_SIZE
		);

#ifdef MP_DEBUG_INFO
		// 由于 DATA_STATIC 的限制必须在转为 VERTEX_AND_CONSTANT_BUFFER 状态前复制
		computeContext.InsertTransitionBarrier(
			curData.statisticsBufferAllocation->GetResource(),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
			D3D12_RESOURCE_STATE_COPY_SOURCE
		);

		computeContext.CopyBufferRegion(
			curData.debugReadbackBufferAllocation->GetResource(),
			3 * sizeof(UINT64),
			curData.statisticsBufferAllocation->GetResource(),
			0,
			4 * sizeof(float)
		);

		computeContext.InsertTransitionBarrier(
			curData.statisticsBufferAllocation->GetResource(),
			D3D12_RESOURCE_STATE_COPY_SOURCE,
			D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER
		);
#else
		computeContext.InsertTransitionBarrier(
			curData.statisticsBufferAllocation->GetResource(),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
			D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER
		);
#endif

#ifdef MP_DEBUG_INFO
		computeContext.GetCommandList()->EndQuery(_debugQueryHeap.get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
#endif
	}

	if (!_screenshotRootSignature) {
		hr = _InitializeScreenshotRootSignature(needTonemapping);
		if (FAILED(hr)) {
			Logger::Get().ComError("_InitializeScreenshotRootSignature 失败", hr);
			return hr;
		}
	}
	computeContext.SetRootSignature(_screenshotRootSignature.get());

	if (!_screenshotPSO) {
		bool isSM6Supported = _d3d12Context->GetShaderModel() >= D3D_SHADER_MODEL_6_0;

		D3D12_SHADER_BYTECODE psByteCode;
		if (_colorInfo.kind == winrt::AdvancedColorKind::StandardDynamicRange) {
			psByteCode = DirectXHelper::SelectShader(
				isSM6Supported, ScreenshotCS, ScreenshotCS_SM5);
		} else if (_colorInfo.kind == winrt::AdvancedColorKind::WideColorGamut) {
			if (ScalingWindow::Get().Options().IsAdvancedColorScreenshot()) {
				psByteCode = DirectXHelper::SelectShader(
					isSM6Supported, ScreenshotCS_WCG, ScreenshotCS_WCG_SM5);
			} else {
				if (needTonemapping) {
					psByteCode = DirectXHelper::SelectShader(
						isSM6Supported, ScreenshotCS_Tonemapping_WCG, ScreenshotCS_Tonemapping_WCG_SM5);
				} else {
					psByteCode = DirectXHelper::SelectShader(
						isSM6Supported, ScreenshotCS, ScreenshotCS_SM5);
				}
			}
		} else {
			if (ScalingWindow::Get().Options().IsAdvancedColorScreenshot()) {
				psByteCode = DirectXHelper::SelectShader(
					isSM6Supported, ScreenshotCS_HDR, ScreenshotCS_HDR_SM5);
			} else {
				psByteCode = DirectXHelper::SelectShader(
					isSM6Supported, ScreenshotCS_Tonemapping_HDR, ScreenshotCS_Tonemapping_HDR_SM5);
			}
		}

		D3D12_COMPUTE_PIPELINE_STATE_DESC psoDesc = {
			.pRootSignature = _screenshotRootSignature.get(),
			.CS = psByteCode
		};
		hr = _d3d12Context->GetDevice()->CreateComputePipelineState(
			&psoDesc, IID_PPV_ARGS(&_screenshotPSO));
		if (FAILED(hr)) {
			Logger::Get().ComError("CreateComputePipelineState 失败", hr);
			return hr;
		}
	}

	computeContext.SetPipelineState(_screenshotPSO.get());

	{
		using Constant32 = DirectXHelper::Constant32;

		SmallVector<Constant32, 5> constants;
		constants.push_back(Constant32::UInt(textureSize.width));
		constants.push_back(Constant32::UInt(curData.rowPitch));
		constants.push_back(Constant32::Float(1.0f / textureSize.width));
		constants.push_back(Constant32::Float(1.0f / textureSize.height));

		if (needTonemapping) {
			constants.push_back(Constant32::Float(_colorInfo.sdrWhiteLevel));
		}
		
		computeContext.SetRoot32BitConstants(0, (uint32_t)constants.size(), constants.data());
	}

	uint32_t rootParameterIndex;
	if (needTonemapping) {
		computeContext.SetRootConstantBufferView(
			1, curData.statisticsBufferAllocation->GetResource()->GetGPUVirtualAddress());
		rootParameterIndex = 2;
	} else {
		rootParameterIndex = 1;
	}

	if (curData.hasSRV) {
		computeContext.SetRootDescriptorTable(rootParameterIndex++, curData.descriptorBaseOffset);
		computeContext.SetRootDescriptorTable(rootParameterIndex, curData.descriptorBaseOffset + 1);
	} else {
		computeContext.SetRootDescriptorTable(rootParameterIndex++, textureSrvOffset);
		computeContext.SetRootDescriptorTable(rootParameterIndex, curData.descriptorBaseOffset);
	}

	// 这个选择是为了提高缓存利用率
	constexpr SizeU BLOCK_SIZE = { 64, 4 };
	computeContext.Dispatch(
		(textureSize.width + BLOCK_SIZE.width - 1) / BLOCK_SIZE.width,
		(textureSize.height + BLOCK_SIZE.height - 1) / BLOCK_SIZE.height
	);

	computeContext.InsertTransitionBarrier(
		curData.rgbBufferAllocation->GetResource(),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
		D3D12_RESOURCE_STATE_COPY_SOURCE
	);

	computeContext.CopyResource(
		curData.readbackBufferAllocation->GetResource(),
		curData.rgbBufferAllocation->GetResource()
	);

#ifdef MP_DEBUG_INFO
	computeContext.GetCommandList()->EndQuery(
		_debugQueryHeap.get(), D3D12_QUERY_TYPE_TIMESTAMP, needTonemapping ? 2 : 1);

	computeContext.GetCommandList()->ResolveQueryData(
		_debugQueryHeap.get(),
		D3D12_QUERY_TYPE_TIMESTAMP,
		0,
		needTonemapping ? 3 : 2,
		curData.debugReadbackBufferAllocation->GetResource(),
		0
	);
#endif

	return S_OK;
}

}
