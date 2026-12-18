#include "pch.h"
#include "ZipHelper.h"
#include "ByteBuffer.h"
#include "Win32Helper.h"
#include "Logger.h"
#include <miniz.h>
#include <miniz_zip.h>
#include <parallel_hashmap/phmap.h>

namespace Magpie {

bool ZipHelper::Extract(wil::zwstring_view zipPath, std::wstring_view targetDir) noexcept {
	std::filesystem::path basePath(targetDir);

	if (!Win32Helper::CreateDir(basePath, true)) {
		Logger::Get().Error(fmt::format("Win32Helper::CreateDir 失败\n\t路径: {}",
			StrHelper::UTF16ToUTF8(basePath.native())));
		return false;
	}

	mz_zip_archive archive{};

	wil::unique_file fileStream;
	errno_t err = _wfopen_s(&fileStream, zipPath.c_str(), L"rb");
	if (err != 0) {
		Logger::Get().Error(fmt::format("_wfopen_s 失败\n\t文件名: {}\n\terrno: {}",
			StrHelper::UTF16ToUTF8(zipPath), err));
		return false;
	}

	if (!mz_zip_reader_init_cfile(&archive, fileStream.get(), 0, 0)) {
		Logger::Get().Error(fmt::format("mz_zip_reader_init_cfile 失败\n\terror: {}",
			(int)mz_zip_get_last_error(&archive)));
		return false;
	}

	auto se = wil::scope_exit([&]() {
		mz_zip_reader_end(&archive);
	});

	const mz_uint fileCount = mz_zip_reader_get_num_files(&archive);

	// 快速检查文件夹是否存在
	phmap::flat_hash_set<std::filesystem::path> existingDirs;
	existingDirs.insert(basePath);

	const auto ensureDir = [&](std::filesystem::path&& path) {
		if (existingDirs.contains(path)) {
			return true;
		}

		if (!Win32Helper::CreateDir(path, true)) {
			Logger::Get().Error(fmt::format("Win32Helper::CreateDir 失败\n\t路径: {}",
				StrHelper::UTF16ToUTF8(path.native())));
			return false;
		}

		existingDirs.insert(std::move(path));
		return true;
	};
	
	for (mz_uint i = 0; i < fileCount; ++i) {
		mz_uint bufferSize = mz_zip_reader_get_filename(&archive, i, nullptr, 0);
		if (bufferSize == 0) {
			Logger::Get().Error("获取文件名失败");
			return false;
		}
		ByteBuffer<char> filenameBuffer(bufferSize, for_overwrite);
		mz_zip_reader_get_filename(&archive, i, filenameBuffer.Data(), bufferSize);

		std::filesystem::path filename(StrHelper::UTF8ToUTF16(filenameBuffer.Data()));
		filename = filename.lexically_normal();

		// 防止路径穿越
		// 1. 必须是相对路径
		// 2. 不得使用上级目录
		if (filename.empty() || filename.has_root_path() || *filename.begin() == L"..") {
			Logger::Get().Error("文件名非法");
			return false;
		}

		std::filesystem::path destPath = basePath / filename;

		if (mz_zip_reader_is_file_a_directory(&archive, i)) {
			if (!ensureDir(std::move(destPath))) {
				return false;
			}
		} else {
			if (!destPath.has_filename()) {
				Logger::Get().Error("文件名非法");
				return false;
			}

			if (!ensureDir(destPath.parent_path())) {
				return false;
			}
			
			wil::unique_file destFileStream;
			err = _wfopen_s(&destFileStream, destPath.c_str(), L"wb");
			if (err != 0) {
				Logger::Get().Error(fmt::format("_wfopen_s 失败\n\t文件名: {}\n\terrno: {}",
					StrHelper::UTF16ToUTF8(destPath.native()), err));
				return false;
			}

			if (!mz_zip_reader_extract_to_cfile(&archive, i, destFileStream.get(), 0)) {
				Logger::Get().Error(fmt::format("mz_zip_reader_extract_to_cfile 失败\n\t文件名: {}\n\terror: {}",
					StrHelper::UTF16ToUTF8(destPath.native()), (int)mz_zip_get_last_error(&archive)));
				return false;
			}
		}
	}

	return true;
}

}
