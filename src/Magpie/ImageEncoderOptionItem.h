#pragma once
#include "ImageEncoderOptionItem.g.h"
#include "ImageEncoderMetadata.h"
#include "OptionDesc.h"
#include <parallel_hashmap/phmap.h>

namespace winrt::Magpie::implementation {

struct ImageEncoderOptionItem : ImageEncoderOptionItemT<ImageEncoderOptionItem>,
								wil::notify_property_changed_base<ImageEncoderOptionItem> {
	ImageEncoderOptionItem(
		std::string_view encoderFullId,
		const ::Magpie::ImageEncoderOptionDesc& optionDesc,
		phmap::flat_hash_map<std::string, phmap::flat_hash_map<std::string, ::Magpie::OptionValue>>& params
	);

	hstring Name() const noexcept;

	hstring Description() const noexcept;

	bool IsBoolOption() const noexcept;
	bool IsDecimalOption() const noexcept;
	bool IsStringOption() const noexcept;
	bool IsSelectionOption() const noexcept;

	bool BoolValue() const noexcept;
	void BoolValue(bool value) noexcept;

	float DecimalMin() const noexcept;
	float DecimalMax() const noexcept;
	float DecimalStep() const noexcept;

	float DecimalValue() const noexcept;
	void DecimalValue(float value) noexcept;

private:
	template <typename T>
	void _SetValue(T&& value) noexcept {
		if (!_curEncoderOptions) {
			_curEncoderOptions = &_params[_encoderFullId];
		}

		(*_curEncoderOptions)[_optionDesc.id] = std::move(value);
	}

	void _EraseValue() noexcept;

	std::string _encoderFullId;
	const ::Magpie::ImageEncoderOptionDesc& _optionDesc;
	phmap::flat_hash_map<std::string, phmap::flat_hash_map<std::string, ::Magpie::OptionValue>>& _params;
	phmap::flat_hash_map<std::string, ::Magpie::OptionValue>* _curEncoderOptions = nullptr;
};

}
