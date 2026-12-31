// Copyright (c) Xu
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.


#include "pch.h"
#include "App.h"
#include "AppFolderManager.h"
#include "CommonSharedConstants.h"
#include "DebugInfo.h"
#include "Logger.h"
#include "TouchHelper.h"
#include "Win32Helper.h"
#ifdef _DEBUG
#include <d3d12sdklayers.h>
#endif
#include <dxgi1_6.h>

// D3D12 相关 dll 不能放在 dll 搜索目录，否则如果 OS 的 D3D12 运行时更新将会错误加
// 载随程序部署的旧版本依赖 dll。
// 
// 经测试 WARP 和 Agility SDK 版本应匹配。如何随程序部署 WARP：
// 
// 1. 引入 Microsoft.Direct3D.WARP 包。
// 2. 出于和 D3D12Core.dll 相同的原因，d3d10warp.dll 也不能放在 dll 搜索目录。
// 3. 和 D3D12Core.dll 不同，需要额外的操作来加载正确的 d3d10warp.dll:
//   1) 确保 d3d10warp.dll 尚未加载。
//   2) 如果 D3D12Core.dll 尚未加载，先进行一次 ppDevice 为空的 D3D12CreateDevice
//      来加载它。
//   3) 检查加载的 D3D12Core.dll 的位置，如果加载了随程序部署的版本就应加载随程序
//      部署的 d3d10warp.dll，可以手动加载该 dll 或将该 dll 所在目录加入 dll 搜索目
//      录。
extern "C" {
	__declspec(dllexport) extern const UINT D3D12SDKVersion = D3D12_SDK_VERSION;
	__declspec(dllexport) extern const char* D3D12SDKPath = ".\\app\\D3D12\\";
}

using namespace Magpie;
using namespace winrt::Magpie::implementation;

static void InitializeLogger(bool touchHelper) noexcept {
	// 最多两个日志文件，每个最多 500KB
	Logger::Get().Initialize(
		spdlog::level::info,
		StrHelper::Concat(AppFolderManager::Get().GetLogsDir(), L"\\", touchHelper ?
			CommonSharedConstants::TOUCH_HELPER_LOG_NAME : CommonSharedConstants::LOG_NAME),
		CommonSharedConstants::MAX_LOG_SIZE,
		1
	);
}

static void SetupWarp() noexcept {
	assert(!GetModuleHandle(L"d3d10warp.dll"));

	HMODULE hD3D12Core = GetModuleHandle(L"D3D12Core.dll");
	if (!hD3D12Core) {
		// 如果 D3D12Core.dll 尚未加载则加载它
		D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, winrt::guid_of<ID3D12Device>(), nullptr);

		hD3D12Core = GetModuleHandle(L"D3D12Core.dll");
		if (!hD3D12Core) {
			// 可能 OS 不支持 Agility SDK
			return;
		}
	}

	// 检查是否加载了随程序部署的 D3D12Core.dll
	std::wstring d3d12CorePath;
	wil::GetModuleFileNameW(hD3D12Core, d3d12CorePath);
	if (!d3d12CorePath.starts_with(AppFolderManager::Get().GetD3D12Dir().native())) {
		return;
	}

	// 需要使用随程序部署的 d3d10warp.dll，将 WARP 加入 dll 搜索目录
	if (!AddDllDirectory(AppFolderManager::Get().GeWARPDir().c_str())) {
		Logger::Get().Error("AddDllDirectory 失败");
	}
}

static void InitializeDirectX() noexcept {
#ifdef _DEBUG
	{
		winrt::com_ptr<ID3D12Debug1> debugController;
		if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
			debugController->EnableDebugLayer();
			
#ifdef MP_DEBUG_INFO
			if (DebugInfo::Get().enableGPUBasedValidation) {
				// 会产生警告消息
				debugController->SetEnableGPUBasedValidation(TRUE);
			}
#endif

			// Win11 开始支持生成默认名字，包含资源的基本属性
			if (winrt::com_ptr<ID3D12Debug5> debugController5 = debugController.try_as<ID3D12Debug5>()) {
				debugController5->SetEnableAutoName(TRUE);
			}
		}
	}
#endif

	// 确保使用正确版本的 WARP
	SetupWarp();

	// 声明支持 TDR 恢复
	DXGIDeclareAdapterRemovalSupport();
}

int APIENTRY wWinMain(
	_In_ HINSTANCE /*hInstance*/,
	_In_opt_ HINSTANCE /*hPrevInstance*/,
	_In_ wchar_t* lpCmdLine,
	_In_ int /*nCmdShow*/
) {
#ifdef _DEBUG
	SetThreadDescription(GetCurrentThread(), L"Magpie-主线程");
#endif
	
	// 堆损坏时终止进程
	HeapSetInformation(NULL, HeapEnableTerminationOnCorruption, nullptr, 0);

	FAIL_FAST_IF(!AppFolderManager::Get().Initialize());
	
	enum {
		Normal,
		RegisterTouchHelper,
		UnRegisterTouchHelper
	} mode = [&]() {
		if (lpCmdLine == L"-r"sv) {
			return RegisterTouchHelper;
		} else if (lpCmdLine == L"-ur"sv) {
			return UnRegisterTouchHelper;
		} else {
			return Normal;
		}
	}();

	InitializeLogger(mode != Normal);

	Logger::Get().Info(fmt::format("程序启动\n\t版本: {}\n\tOS 版本: {}\n\t管理员: {}\n\t便携模式: {}",
#ifdef MP_VERSION_STRING
		STRINGIFY(MP_VERSION_STRING),
#elif defined(MP_COMMIT_ID)
		"dev (" STRINGIFY(MP_COMMIT_ID) ")",
#else
		"dev",
#endif
		Win32Helper::GetOSVersion().ToString<char>(),
		Win32Helper::IsProcessElevated() ? "是" : "否",
		AppFolderManager::Get().IsPortableMode() ? "是" : "否"
	));

	if (mode == RegisterTouchHelper) {
		// 使 TouchHelper 获得 UIAccess 权限
		return Magpie::TouchHelper::Register() ? 0 : 1;
	} else if (mode == UnRegisterTouchHelper) {
		return Magpie::TouchHelper::Unregister() ? 0 : 1;
	}

	winrt::init_apartment(winrt::apartment_type::single_threaded);

	InitializeDirectX();

	auto& app = App::Get();
	if (!app.Initialize(lpCmdLine)) {
		return 0;
	}

	return app.Run();
}
