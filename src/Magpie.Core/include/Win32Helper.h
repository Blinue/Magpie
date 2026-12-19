#pragma once
#include "Logger.h"
#include "StrHelper.h"
#include "Version.h"
#include <wil/stl.h>

namespace Magpie {

struct Win32Helper {
	static SIZE GetSizeOfRect(const RECT& rect) noexcept {
		return { rect.right - rect.left, rect.bottom - rect.top };
	}

	static bool IsRectOverlap(const RECT& r1, const RECT& r2) noexcept {
		return r1.right > r2.left && r1.bottom > r2.top && r1.left < r2.right && r1.top < r2.bottom;
	}

	// Win32 API 不能内联，所以我们自己实现
	static void OffsetRect(RECT& rect, LONG offsetX, LONG offsetY) noexcept {
		rect.left += offsetX;
		rect.top += offsetY;
		rect.right += offsetX;
		rect.bottom += offsetY;
	}

	static bool IntersectRect(RECT& result, const RECT& r1, const RECT& r2) noexcept {
		// 计算重叠部分
		result.left = std::max(r1.left, r2.left);
		result.top = std::max(r1.top, r2.top);
		result.right = std::min(r1.right, r2.right);
		result.bottom = std::min(r1.bottom, r2.bottom);

		// 判断重叠部分是否是正面积
		return result.left < result.right && result.top < result.bottom;
	}

	static bool PtInRect(const RECT& rect, POINT pt) noexcept {
		return pt.x >= rect.left && pt.x < rect.right && pt.y >= rect.top && pt.y < rect.bottom;
	}

	static std::wstring GetWindowClassName(HWND hWnd) noexcept;

	static std::wstring GetWindowTitle(HWND hWnd) noexcept;

	static wil::unique_process_handle GetWindowProcessHandle(HWND hWnd) noexcept;

	static std::wstring GetWindowExePath(HWND hWnd) noexcept;

	static std::wstring GetWindowExeName(HWND hWnd) noexcept;

	static UINT GetWindowShowCmd(HWND hWnd) noexcept;

	static bool GetClientScreenRect(HWND hWnd, RECT& rect) noexcept;

	static bool GetWindowFrameRect(HWND hWnd, RECT& rect) noexcept;

	static uint32_t GetNativeWindowBorderThickness(uint32_t dpi) noexcept;

	// 模拟 OS 命中测试的逻辑，检查所有层级的子窗口
	static int16_t AdvancedWindowHitTest(HWND hWnd, POINT ptScreen, UINT timeout, HWND* hwndInvolve = nullptr) noexcept;

	static bool IsWindowHung(HWND hWnd) noexcept;

	static bool ReadFile(const wchar_t* fileName, SmallVectorImpl<uint8_t>& result) noexcept;

	static bool WriteFile(const wchar_t* fileName, std::span<const uint8_t> data) noexcept;

	static bool WriteFile(HANDLE hFile, std::span<const uint8_t> data) noexcept;

	static bool ReadTextFile(const wchar_t* fileName, std::string& result) noexcept;

	static bool WriteTextFile(const wchar_t* fileName, std::string_view text) noexcept;

	static bool FileExists(const wchar_t* fileName) noexcept;

	static bool DirExists(const wchar_t* fileName) noexcept;

	// 相比 wil::CreateDirectoryDeepNoThrow 支持相对路径而且更快
	static bool CreateDir(wil::zwstring_view path, bool recursive = false) noexcept;

	// destDir 必须已经存在
	static bool MoveDir(wil::zwstring_view srcDir, wil::zwstring_view destDir, bool allowCopy = false) noexcept;

	struct OSVersion : Version {
		constexpr OSVersion() {}
		constexpr OSVersion(uint32_t major, uint32_t minor, uint32_t patch)
			: Version(major, minor, patch) {}

		bool IsWin10() const noexcept {
			return !IsWin11();
		}

		bool IsWin11() const noexcept {
			return Is21H2OrNewer();
		}

		bool Is20H1OrNewer() const noexcept {
			return *this >= Version(10, 0, 19041);
		}

		// 下面为 Win11
		// 不考虑代号相同的 Win10

		bool Is21H2OrNewer() const noexcept {
			return *this >= Version(10, 0, 22000);
		}

		bool Is22H2OrNewer() const noexcept {
			return *this >= Version(10, 0, 22621);
		}

		bool Is24H2OrNewer() const noexcept {
			return *this >= Version(10, 0, 26100);
		}

		bool Is25H2OrNewer() const noexcept {
			return *this >= Version(10, 0, 26200);
		}
	};

	static const OSVersion& GetOSVersion() noexcept;

	// 并行执行 times 次 func，并行失败时回退到单线程
	// 执行完毕后返回
	static void RunParallel(std::function<void(uint32_t)> func, uint32_t times) noexcept;

	// 获取 Virtual Key 的名字
	static const std::wstring& GetKeyName(uint8_t key) noexcept;

	static bool IsProcessElevated() noexcept;

	static bool GetProcessIntegrityLevel(HANDLE hQueryToken, DWORD& integrityLevel) noexcept;

	static DWORD GetCurrentProcessIntegrityLevel() noexcept;

	static bool GetWindowIntegrityLevel(HWND hWnd, DWORD& integrityLevel) noexcept;

	// 始终使用 OS 的当前代码页
	static std::wstring GetProcessDescriptionFromWindow(HWND hWnd) noexcept;

	// VARIANT 封装，自动管理生命周期，比 WIL 提供更多功能
	struct Variant : public VARIANT {
		Variant() noexcept {
			VariantInit(this);
		}

		Variant(const Variant& other) noexcept : Variant(static_cast<const VARIANT&>(other)) {}

		Variant(Variant&& other) noexcept : Variant(static_cast<VARIANT&&>(other)) {}

		Variant(const VARIANT& varSrc) noexcept {
			VariantInit(this);
			std::ignore = VariantCopy(this, const_cast<VARIANT*>(&varSrc));
		}

		Variant(VARIANT&& varSrc) noexcept {
			std::memcpy((VARIANT*)this, &varSrc, sizeof(varSrc));
			varSrc.vt = VT_EMPTY;
		}

		Variant(int value) noexcept {
			VariantInit(this);
			vt = VT_I4;
			intVal = value;
		}

		Variant(std::wstring_view str) noexcept {
			vt = VT_BSTR;
			bstrVal = SysAllocStringLen(str.data(), (UINT)str.size());
		}

		~Variant() noexcept {
			VariantClear(this);
		}

		Variant& operator=(const Variant& other) noexcept {
			return operator=(static_cast<const VARIANT&>(other));
		}

		Variant& operator=(Variant&& other) noexcept {
			return operator=(static_cast<VARIANT&&>(other));
		}

		Variant& operator=(const VARIANT& other) noexcept {
			std::ignore = VariantCopy(this, const_cast<VARIANT*>(&other));
			return *this;
		}

		Variant& operator=(VARIANT&& other) noexcept {
			std::memcpy((VARIANT*)this, &other, sizeof(other));
			other.vt = VT_EMPTY;
			return *this;
		}
	};

	// path 必须是绝对路径以避免歧义
	static bool LaunchExe(
		const std::filesystem::path& path,
		wil::zwstring_view parameters = {},
		bool inheritAuthority = false,
		bool noAsync = false
	) noexcept;

	static bool OpenUrl(wil::zwstring_view url, bool noAsync = false) noexcept;

	// path 必须是绝对路径以避免歧义
	static bool OpenFolder(const std::filesystem::path& path, bool noAsync = false) noexcept;

	// 不应在主线程调用，此外 fileName 必须是绝对路径
	static bool OpenFolderAndSelectFile(const std::filesystem::path& fileName) noexcept;

	static const std::filesystem::path& GetExePath() noexcept;

	template<typename T, std::enable_if_t<std::is_function_v<T>, int> = 0>
	static T* LoadFunction(wil::zwstring_view dllName, const char* funcName) noexcept {
		assert(!dllName.empty() && funcName);

		HMODULE hMod = GetModuleHandle(dllName.c_str());
		if (!hMod) {
			hMod = LoadLibraryEx(dllName.c_str(), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
			if (!hMod) {
				Logger::Get().Win32Error(fmt::format("加载 {} 失败",
					StrHelper::UTF16ToUTF8(dllName)));
				return nullptr;
			}
		}

		const FARPROC address = GetProcAddress(hMod, funcName);
		if (!address) {
			const uintptr_t ordinal = reinterpret_cast<uintptr_t>(funcName);
			// 小于 0xFFFF 则为序号
			if (ordinal <= 0xFFFFu) {
				Logger::Get().Win32Error(fmt::format("加载 {}!{} 失败",
					StrHelper::UTF16ToUTF8(dllName), ordinal));
			} else {
				Logger::Get().Win32Error(fmt::format("加载 {}!{} 失败",
					StrHelper::UTF16ToUTF8(dllName), funcName));
			}
			
			return nullptr;
		}

		// 先转成 void* 以避免警告
		return reinterpret_cast<T*>(reinterpret_cast<void*>(address));
	}

	// 和 DwmFlush 效果相同但更准确
	static void WaitForDwmComposition() noexcept;
};

}

constexpr bool operator==(const SIZE& l, const SIZE& r) noexcept {
	return l.cx == r.cx && l.cy == r.cy;
}

constexpr bool operator==(const POINT& l, const POINT& r) noexcept {
	return l.x == r.x && l.y == r.y;
}

// 避免和 d3d11.h 中的定义冲突，应在该头文件后包含
#ifndef __d3d11_h__
constexpr bool operator==(const RECT& l, const RECT& r) noexcept {
	return l.left == r.left && l.top == r.top && l.right == r.right && l.bottom == r.bottom;
}
#endif
