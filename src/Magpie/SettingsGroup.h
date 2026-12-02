#pragma once
#include "SettingsGroup.g.h"

namespace winrt::Magpie::implementation {

struct SettingsGroup : SettingsGroupT<SettingsGroup>,
					   wil::notify_property_changed_base<SettingsGroup> {
	void OnApplyTemplate();

	hstring Header() const { return _header; }
	void Header(hstring value);

	IInspectable Description() const { return _description; }
	void Description(IInspectable value);

private:
	void _SetEnabledState();

	hstring _header;
	IInspectable _description;
	IsEnabledChanged_revoker _isEnabledChangedRevoker;
};

}

BASIC_FACTORY(SettingsGroup)
