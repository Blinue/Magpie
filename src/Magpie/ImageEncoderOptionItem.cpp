#include "pch.h"
#include "ImageEncoderOptionItem.h"
#if __has_include("ImageEncoderOptionItem.g.cpp")
#include "ImageEncoderOptionItem.g.cpp"
#endif
#include "ImageEncoderMetadata.h"
#include "AppSettings.h"

using namespace ::Magpie;

namespace winrt::Magpie::implementation {

ImageEncoderOptionItem::ImageEncoderOptionItem(
	std::string_view encoderFullId,
	const ::Magpie::ImageEncoderOptionDesc& optionDesc,
	phmap::flat_hash_map<std::string, phmap::flat_hash_map<std::string, ::Magpie::OptionValue>>& params
) : _encoderFullId(encoderFullId), _optionDesc(optionDesc), _params(params) {
	auto it = params.find(encoderFullId);
	if (it != params.end()) {
		_curEncoderOptions = &it->second;
	}
}

hstring ImageEncoderOptionItem::Name() const noexcept {
	return to_hstring(_optionDesc.name);
}

hstring ImageEncoderOptionItem::Description() const noexcept {
	return to_hstring(_optionDesc.description);
}

bool ImageEncoderOptionItem::IsBoolOption() const noexcept {
	return _optionDesc.valueDesc.index() == 0;
}

bool ImageEncoderOptionItem::IsDecimalOption() const noexcept {
	size_t idx = _optionDesc.valueDesc.index();
	return idx == 1 || idx == 2;
}

bool ImageEncoderOptionItem::IsStringOption() const noexcept {
	return _optionDesc.valueDesc.index() == 3;
}

bool ImageEncoderOptionItem::IsSelectionOption() const noexcept {
	return _optionDesc.valueDesc.index() == 4;
}

bool ImageEncoderOptionItem::BoolValue() const noexcept {
	if (!IsBoolOption()) {
		return false;
	}

	if (_curEncoderOptions) {
		auto it = _curEncoderOptions->find(_optionDesc.id);
		if (it != _curEncoderOptions->end()) {
			return std::get<bool>(it->second);
		}
	}

	return std::get<BoolOptionDesc>(_optionDesc.valueDesc).defaultValue;
}

void ImageEncoderOptionItem::BoolValue(bool value) noexcept {
	if (!IsBoolOption()) {
		return;
	}

	if (BoolValue() == value) {
		return;
	}

	if (value == std::get<BoolOptionDesc>(_optionDesc.valueDesc).defaultValue) {
		_EraseValue();
	} else {
		_SetValue(value);
	}

	AppSettings::Get().SaveAsync();
	RaisePropertyChanged(L"BoolValue");
}

float ImageEncoderOptionItem::DecimalMin() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).minValue :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).minValue;
}

float ImageEncoderOptionItem::DecimalMax() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).maxValue :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).maxValue;
}

float ImageEncoderOptionItem::DecimalStep() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).step :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).step;
}

float ImageEncoderOptionItem::DecimalValue() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}
	
	const size_t idx = _optionDesc.valueDesc.index();

	if (_curEncoderOptions) {
		auto it = _curEncoderOptions->find(_optionDesc.id);
		if (it != _curEncoderOptions->end()) {
			if (idx == 1) {
				return (float)std::get<1>(it->second);
			} else {
				return std::get<2>(it->second);
			}
		}
	}

	if (idx == 1) {
		return (float)std::get<IntOptionDesc>(_optionDesc.valueDesc).defaultValue;
	} else {
		return std::get<FloatOptionDesc>(_optionDesc.valueDesc).defaultValue;
	}
}

void ImageEncoderOptionItem::DecimalValue(float value) noexcept {
	if (!IsDecimalOption()) {
		return;
	}

	if (IsApprox(DecimalValue(), value)) {
		return;
	}

	const size_t idx = _optionDesc.valueDesc.index();

	float defaultValue = idx == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).defaultValue :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).defaultValue;

	if (IsApprox(value, defaultValue)) {
		_EraseValue();
	} else {
		if (idx == 1) {
			_SetValue((int)std::lround(value));
		} else {
			_SetValue((float)value);
		}
	}

	AppSettings::Get().SaveAsync();
	RaisePropertyChanged(L"DecimalValue");
}

void ImageEncoderOptionItem::_EraseValue() noexcept {
	if (!_curEncoderOptions) {
		return;
	}

	_curEncoderOptions->erase(_optionDesc.id);

	if (_curEncoderOptions->empty()) {
		_curEncoderOptions = nullptr;
		_params.erase(_encoderFullId);
	}
}

}
