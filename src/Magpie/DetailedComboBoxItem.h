#pragma once
#include "DetailedComboBoxItemData.g.h"
#include "DetailedComboBoxItem.g.h"

namespace winrt::Magpie::implementation {

struct DetailedComboBoxItemData : DetailedComboBoxItemDataT<DetailedComboBoxItemData> {
	DetailedComboBoxItemData() = default;

	DetailedComboBoxItemData(hstring header, hstring description) :
		_header(std::move(header)), _description(std::move(description)) {}

	hstring Header() const noexcept { return _header; }
	void Header(hstring value) noexcept { _header = std::move(value); }

	hstring Description() const noexcept { return _description; }
	void Description(hstring value) noexcept { _description = std::move(value); }

private:
	hstring _header;
	hstring _description;
};

struct DetailedComboBoxItem : DetailedComboBoxItemT<DetailedComboBoxItem>,
							  wil::notify_property_changed_base<DetailedComboBoxItem> {
	winrt::Magpie::DetailedComboBoxItemData Data() const noexcept {
		return *_data;
	}

	void Data(winrt::Magpie::DetailedComboBoxItemData value) noexcept {
		_data = get_self<DetailedComboBoxItemData>(value);
		RaisePropertyChanged(L"Data");
		RaisePropertyChanged(L"IsDescriptionNotEmtpy");
	}

	bool IsDescriptionNotEmtpy() const noexcept {
		return !_data->Description().empty();
	}

private:
	DetailedComboBoxItemData* _data{nullptr};
};

}

BASIC_FACTORY(DetailedComboBoxItemData)
BASIC_FACTORY(DetailedComboBoxItem)
