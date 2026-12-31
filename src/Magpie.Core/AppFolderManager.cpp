#include "pch.h"
#include "AppFolderManager.h"
#include "CommonSharedConstants.h"
#include "Win32Helper.h"
#include <ShlObj.h>

#define APP_DIR L"app"
#define DATA_DIR L"data"

namespace Magpie {

bool AppFolderManager::Initialize() noexcept {
	_exeDir = Win32Helper::GetExePath().parent_path();
	if (_exeDir.empty()) {
		return false;
	}

	// dll 搜索路径中添加 app 文件夹以及排除当前目录
	if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)) {
		return false;
	}

	if (!AddDllDirectory((_exeDir / APP_DIR).c_str())) {
		return false;
	}

	// 若程序所在目录存在配置文件则为便携模式
	_isPortableMode = Win32Helper::FileExists(StrHelper::Concat(
		_exeDir.native(), L"\\" DATA_DIR L"\\config\\", CommonSharedConstants::CONFIG_FILENAME).c_str());

	// 旧版本便携模式配置文件位置
	_isPortableMode = _isPortableMode || Win32Helper::FileExists(StrHelper::Concat(
		_exeDir.native(), L"\\config\\", CommonSharedConstants::CONFIG_FILENAME).c_str());

	if (_isPortableMode) {
		_workingDir = _exeDir / DATA_DIR;
	} else {
		wil::unique_cotaskmem_string localAppDataDir;
		HRESULT hr = SHGetKnownFolderPath(
			FOLDERID_LocalAppData, KF_FLAG_DEFAULT, NULL, localAppDataDir.put());
		if (FAILED(hr)) {
			return false;
		}

		_workingDir = StrHelper::Concat(localAppDataDir.get(), L"\\Magpie\\" DATA_DIR);
	}

	Win32Helper::CreateDir(_workingDir.c_str(), true);

	if (!SetCurrentDirectory(_workingDir.c_str())) {
		return false;
	}

	return true;
}

std::filesystem::path AppFolderManager::GetAppDir() const noexcept {
	return _exeDir / APP_DIR;
}

std::filesystem::path AppFolderManager::GetBuiltInShaderEffectsDir() const noexcept {
	return _exeDir / APP_DIR L"\\effects\\shaders";
}

std::filesystem::path AppFolderManager::GetD3D12Dir() const noexcept {
	return _exeDir / APP_DIR L"\\D3D12";
}

std::filesystem::path AppFolderManager::GeWARPDir() const noexcept {
	return _exeDir / APP_DIR L"\\WARP";
}

wil::zwstring_view AppFolderManager::GetLogsDir() const noexcept {
	return L"logs";
}

wil::zwstring_view AppFolderManager::GetSourcesDir() const noexcept {
	return L"sources";
}

wil::zwstring_view AppFolderManager::GetCacheDir() const noexcept {
	return L"cache";
}

wil::zwstring_view AppFolderManager::GetConfigDir() const noexcept {
	return L"config";
}

wil::zwstring_view AppFolderManager::GetExtDir() const noexcept {
	return L"ext";
}

wil::zwstring_view AppFolderManager::GetTempDir() const noexcept {
	return L"temp";
}

std::filesystem::path AppFolderManager::GetUniqueTempDir() noexcept {
	uint32_t uniqueId = _uniqueTempId.fetch_add(1, std::memory_order_relaxed);
	std::filesystem::path uniqueTempDir = fmt::format(L"{}\\{}", GetTempDir(), uniqueId);

	if (Win32Helper::DirExists(uniqueTempDir.c_str())) {
		HRESULT hr = wil::RemoveDirectoryRecursiveNoThrow(
			uniqueTempDir.c_str(), wil::RemoveDirectoryOptions::KeepRootDirectory);
		if (FAILED(hr)) {
			Logger::Get().ComError(StrHelper::Concat(
				"清空文件夹 ", StrHelper::UTF16ToUTF8(uniqueTempDir.native()), " 失败"), hr);
			uniqueTempDir.clear();
		}
	} else {
		if (!Win32Helper::CreateDir(uniqueTempDir.c_str(), true)) {
			Logger::Get().Error(StrHelper::Concat(
				"创建文件夹 ", StrHelper::UTF16ToUTF8(uniqueTempDir.native()), " 失败"));
			uniqueTempDir.clear();
		}
	}

	return uniqueTempDir;
}

}
