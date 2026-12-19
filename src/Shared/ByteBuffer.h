#pragma once
#ifdef _DEBUG
#include "SmallVector.h"
#endif

namespace Magpie {

// 默认初始化申请的内存
template <typename T = uint8_t>
class ByteBuffer {
public:
	ByteBuffer() = default;
	ByteBuffer(const ByteBuffer&) = delete;
	ByteBuffer(ByteBuffer&&) = default;

	ByteBuffer& operator=(const ByteBuffer&) = delete;
	ByteBuffer& operator=(ByteBuffer&&) = default;

#ifdef _DEBUG
	// 第二个参数用于提醒调用者申请的内存没有置零
	ByteBuffer(uint64_t size, for_overwrite_t) : _data(size, for_overwrite) {
		assert(size > 0);
	}

	T& operator[](uint64_t index) noexcept {
		assert(index < _data.size());
		return _data[index];
	}

	const T& operator[](uint64_t index) const noexcept {
		assert(index < _data.size());
		return _data[index];
	}

	operator bool() const noexcept {
		return !_data.empty();
	}

	void Reset(uint64_t size, for_overwrite_t) noexcept {
		assert(size > 0);
		_data.resize_for_overwrite(size);
	}

	void Clear() noexcept {
		_data.clear();
	}

	T* Data() noexcept {
		return _data.data();
	}

	const T* Data() const noexcept {
		return _data.data();
	}
private:
	SmallVector<T, 0> _data;
#else
	// 第二个参数用于提醒调用者申请的内存没有置零
	ByteBuffer(uint64_t size, for_overwrite_t) : _data(std::make_unique_for_overwrite<T[]>(size)) {
		assert(size > 0);
	}

	T& operator[](uint64_t index) noexcept {
		return _data[index];
	}

	const T& operator[](uint64_t index) const noexcept {
		return _data[index];
	}

	operator bool() const noexcept {
		return (bool)_data;
	}

	void Reset(uint64_t size, for_overwrite_t) noexcept {
		assert(size > 0);
		_data = std::make_unique_for_overwrite<T[]>(size);
	}

	void Clear() noexcept {
		_data.reset();
	}

	T* Data() noexcept {
		return _data.get();
	}

	const T* Data() const noexcept {
		return _data.get();
	}
private:
	std::unique_ptr<T[]> _data;
#endif
};

}
