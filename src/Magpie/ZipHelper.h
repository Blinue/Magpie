#pragma once

namespace Magpie {

struct ZipHelper {
	static bool Extract(wil::zwstring_view zipPath, std::wstring_view targetDir) noexcept;
};

}
