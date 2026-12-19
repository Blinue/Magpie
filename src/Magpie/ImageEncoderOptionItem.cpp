#include "pch.h"
#include "ImageEncoderOptionItem.h"
#if __has_include("ImageEncoderOptionItem.g.cpp")
#include "ImageEncoderOptionItem.g.cpp"
#endif
#include "ImageEncoderMetadata.h"
#include "AppSettings.h"
#include "StrHelper.h"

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

	if (value == std::get<BoolOptionDesc>(_optionDesc.valueDesc).defaultValue) {
		_EraseValue();
	} else {
		_SetValue(value);
	}

	AppSettings::Get().SaveAsync();
	RaisePropertyChanged(L"BoolValue");
}

double ImageEncoderOptionItem::DecimalMin() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).minValue :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).minValue;
}

double ImageEncoderOptionItem::DecimalMax() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).maxValue :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).maxValue;
}

double ImageEncoderOptionItem::DecimalStep() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}

	return _optionDesc.valueDesc.index() == 1 ?
		std::get<IntOptionDesc>(_optionDesc.valueDesc).step :
		std::get<FloatOptionDesc>(_optionDesc.valueDesc).step;
}

double ImageEncoderOptionItem::DecimalValue() const noexcept {
	if (!IsDecimalOption()) {
		return 0.0f;
	}
	
	const size_t idx = _optionDesc.valueDesc.index();

	if (_curEncoderOptions) {
		auto it = _curEncoderOptions->find(_optionDesc.id);
		if (it != _curEncoderOptions->end()) {
			if (idx == 1) {
				return std::get<1>(it->second);
			} else {
				return std::get<2>(it->second);
			}
		}
	}

	if (idx == 1) {
		return std::get<IntOptionDesc>(_optionDesc.valueDesc).defaultValue;
	} else {
		return std::get<FloatOptionDesc>(_optionDesc.valueDesc).defaultValue;
	}
}

void ImageEncoderOptionItem::DecimalValue(double value) noexcept {
	if (!IsDecimalOption()) {
		return;
	}

	const size_t idx = _optionDesc.valueDesc.index();

	double defaultValue = idx == 1 ?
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

hstring ImageEncoderOptionItem::StringValue() const noexcept {
	if (!IsStringOption()) {
		return {};
	}

	if (_curEncoderOptions) {
		auto it = _curEncoderOptions->find(_optionDesc.id);
		if (it != _curEncoderOptions->end()) {
			return to_hstring(std::get<std::string>(it->second));
		}
	}

	return to_hstring(std::get<StringOptionDesc>(_optionDesc.valueDesc).defaultValue);
}

void ImageEncoderOptionItem::StringValue(hstring value) noexcept {
	if (!IsStringOption()) {
		return;
	}

	std::string valueUtf8 = StrHelper::UTF16ToUTF8(value);
	if (valueUtf8 == std::get<StringOptionDesc>(_optionDesc.valueDesc).defaultValue) {
		_EraseValue();
	} else {
		_SetValue(valueUtf8);
	}

	AppSettings::Get().SaveAsync();
	RaisePropertyChanged(L"StringValue");
}

IVector<IInspectable> ImageEncoderOptionItem::SelectionItems() const noexcept {
	if (!IsSelectionOption()) {
		return nullptr;
	}

	std::vector<IInspectable> items;

	for (const std::string& item : std::get<SelectionOptionDesc>(_optionDesc.valueDesc).items) {
		items.push_back(box_value(to_hstring(item)));
	}

	return single_threaded_vector(std::move(items));
}

int ImageEncoderOptionItem::SelectionValue() const noexcept {
	if (!IsSelectionOption()) {
		return -1;
	}

	if (_curEncoderOptions) {
		auto it = _curEncoderOptions->find(_optionDesc.id);
		if (it != _curEncoderOptions->end()) {
			return (int)std::get<uint32_t>(it->second);
		}
	}

	return (int)std::get<SelectionOptionDesc>(_optionDesc.valueDesc).defaultValue;
}

void ImageEncoderOptionItem::SelectionValue(int value) noexcept {
	if (!IsSelectionOption() || value < 0) {
		return;
	}

	uint32_t valueU = (uint32_t)value;

	if (valueU == std::get<SelectionOptionDesc>(_optionDesc.valueDesc).defaultValue) {
		_EraseValue();
	} else {
		_SetValue(valueU);
	}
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
