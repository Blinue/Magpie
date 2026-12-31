#pragma once
#include "EffectTextureFormat.h"
#include "SmallVector.h"
#include "ColorInfo.h"
#include <D3D12MemAlloc.h>

namespace Magpie {

class ComputeContext;
class D3D12Context;
struct EffectDrawerExportData;

class ScreenshotDrawer {
public:
	ScreenshotDrawer() = default;
	ScreenshotDrawer(const ScreenshotDrawer&) = delete;
	ScreenshotDrawer(ScreenshotDrawer&&) = delete;

	~ScreenshotDrawer();

	bool Initialize(
		D3D12Context& d3d12Context,
		const winrt::DispatcherQueue& dispatcher,
		const ColorInfo& colorInfo
	) noexcept;

	HRESULT Draw(
		ComputeContext& computeContext,
		uint32_t textureSrvOffset,
		SizeU textureSize,
		uint64_t frameFenceValue
	) noexcept;

	// texture 应处于 NON_PIXEL_SHADER_RESOURCE 状态
	HRESULT Draw(
		ComputeContext& computeContext,
		ID3D12Resource* texture,
		EffectTextureFormat textureFormat,
		SizeU textureSize,
		uint64_t frameFenceValue
	) noexcept;

	void ExportInternalTexture(
		EffectDrawerExportData&& exportData,
		uint64_t frameFenceValue,
		uint32_t effectIdx
	) noexcept;

	void OnColorInfoChanged(const ColorInfo& colorInfo) noexcept;

	void OnProducerFrameCompleted(uint64_t fenceValue) noexcept;

private:
	HRESULT _InitializeMaxLuminanceRootSignature() noexcept;

	HRESULT _InitializeScreenshotRootSignature(bool needTonemapping) noexcept;

	HRESULT _DrawImpl(
		ComputeContext& computeContext,
		uint32_t textureSrvOffset,
		ID3D12Resource* texture,
		EffectTextureFormat textureFormat,
		SizeU textureSize,
		uint64_t frameFenceValue
	) noexcept;

	D3D12Context* _d3d12Context = nullptr;
	winrt::DispatcherQueue _dispatcher{ nullptr };
	ColorInfo _colorInfo;

	struct _ScreenshotData {
		uint64_t fenceValue = 0;
		winrt::com_ptr<D3D12MA::Allocation> readbackBufferAllocation;
		void* readbackBufferData = nullptr;
		SizeU textureSize{};
		EffectTextureFormat textureFormat = EffectTextureFormat::UNKNOWN;
		uint32_t rowPitch = 0;
		uint64_t bufferSize = 0;
		// 由于导出是异步的需要备份 colorInfo
		ColorInfo colorInfo;

		// 色调映射时用于存储最大亮度
		winrt::com_ptr<D3D12MA::Allocation> maxLuminanceBufferAllocation;
		// 用于把要导出的纹理转换为 R16G16B16_UNORM 格式
		winrt::com_ptr<D3D12MA::Allocation> rgbBufferAllocation;
		uint32_t descriptorBaseOffset = UINT_MAX;

		// 通常只需要 tempTexture 的 UAV，但导出最终输出画面时需要额外为环形缓冲创建 SRV
		bool hasSRV = false;

#ifdef MP_DEBUG_INFO
		winrt::com_ptr<D3D12MA::Allocation> debugReadbackBufferAllocation;
#endif
	};
	SmallVector<_ScreenshotData, 0> _screenshotDatas;

	winrt::com_ptr<ID3D12RootSignature> _maxLuminanceRootSignature;
	winrt::com_ptr<ID3D12PipelineState> _maxLuminancePSO;
	winrt::com_ptr<ID3D12RootSignature> _screenshotRootSignature;
	winrt::com_ptr<ID3D12PipelineState> _screenshotPSO;

	uint32_t _pendingScreenshotCount = 0;

#ifdef MP_DEBUG_INFO
	winrt::com_ptr<ID3D12QueryHeap> _debugQueryHeap;
	UINT64 _debugTimestampFrequency = 0;
#endif
};

}
