#include "pch.h"
#include "SettingsGroup.h"
#if __has_include("SettingsGroup.g.cpp")
#include "SettingsGroup.g.cpp"
#endif
#include "XamlHelper.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Data;

namespace winrt::Magpie::implementation {

void SettingsGroup::OnApplyTemplate() {
	base_type::OnApplyTemplate();

	_isEnabledChangedRevoker = IsEnabledChanged(auto_revoke, [this](const auto&, const auto&) {
		_SetEnabledState();
	});
	_SetEnabledState();
}

void SettingsGroup::Header(hstring value) {
	if (_header == value) {
		return;
	}

	_header = std::move(value);
	RaisePropertyChanged(L"Header");
}

void SettingsGroup::Description(IInspectable value) {
	if (_description == value) {
		return;
	}

	_description = std::move(value);

	if (FrameworkElement descriptionPresenter =
		GetTemplateChild(L"DescriptionPresenter").try_as<FrameworkElement>())
	{
		descriptionPresenter.Visibility(
			XamlHelper::IsNullOrEmptyString(_description) ? Visibility::Collapsed : Visibility::Visible);
	}

	RaisePropertyChanged(L"Description");
}

void SettingsGroup::_SetEnabledState() {
	VisualStateManager::GoToState(*this, IsEnabled() ? L"Normal" : L"Disabled", true);
}

}
