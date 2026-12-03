#pragma once
#include "StrMacros.h"

using namespace std::string_literals;
using namespace std::string_view_literals;
using namespace std::chrono_literals;

#ifdef WINRT_IMPL_COROUTINES
// 导入 winrt 命名空间的 co_await 重载
// https://devblogs.microsoft.com/oldnewthing/20191219-00/?p=103230
using winrt::operator co_await;
#endif

#define DEFINE_FLAG_ACCESSOR(Name, FlagBit, FlagsVar) \
	bool Name() const noexcept { return WI_IsFlagSet(FlagsVar, FlagBit); } \
	void Name(bool value) noexcept { WI_UpdateFlag(FlagsVar, FlagBit, value); }

#define SWP_NO_ACTIVATE_MOVE_SIZE (SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE)

namespace Magpie {

// 表示默认初始化的标志
struct for_overwrite_t {
	explicit for_overwrite_t() = default;
};
constexpr inline for_overwrite_t for_overwrite{};

struct Ignore {
	constexpr Ignore() noexcept = default;

	template <typename T>
	constexpr Ignore(const T&) noexcept {}

	template <typename T>
	constexpr const Ignore& operator=(const T&) const noexcept {
		return *this;
	}
};

template <typename T>
constexpr inline T FLOAT_EPSILON = std::numeric_limits<T>::epsilon() * 100;

// 不支持 nan 和无穷大
template <typename T>
bool IsApprox(T l, T r) noexcept {
	static_assert(std::is_floating_point_v<T>, "T 必须是浮点数类型");
	return std::abs(l - r) < FLOAT_EPSILON<T>;
}

template <typename C, typename T, std::enable_if_t<std::is_constructible_v<std::span<const T>, C>, int> = 0>
bool Contains(const C& container, const T& value) noexcept {
	return std::find(container.begin(), container.end(), value) != container.end();
}

// 单位为微秒
template <typename Fn>
uint32_t Measure(const Fn& func) noexcept {
	using namespace std::chrono;

	auto t = steady_clock::now();
	func();
	auto dura = duration_cast<microseconds>(steady_clock::now() - t);

	return (uint32_t)dura.count();
}

struct SizeU {
	uint32_t width;
	uint32_t height;

	bool operator==(const SizeU&) const noexcept = default;

	explicit operator SIZE() const noexcept {
		return { (LONG)width,(LONG)height };
	}
};

struct PointU {
	uint32_t x;
	uint32_t y;

	bool operator==(const PointU&) const noexcept = default;

	explicit operator POINT() const noexcept {
		return { (LONG)x,(LONG)y };
	}
};

struct RectU {
	uint32_t left;
	uint32_t top;
	uint32_t right;
	uint32_t bottom;

	bool operator==(const RectU& other) const = default;

	explicit operator RECT() const noexcept {
		return { (LONG)left,(LONG)top,(LONG)right,(LONG)bottom };
	}
};

}
