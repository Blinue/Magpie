#include "pch.h"
#include "SettingsPage.h"
#if __has_include("SettingsPage.g.cpp")
#include "SettingsPage.g.cpp"
#endif
#include "ControlHelper.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Input;

namespace winrt::Magpie::implementation {

void SettingsPage::InitializeComponent() {
	SettingsPageT::InitializeComponent();

	ResourceLoader resourceLoader =
		ResourceLoader::GetForCurrentView(L"Microsoft.UI.Xaml/Resources");
	hstring versionStr = resourceLoader.GetString(L"SettingsButtonName");
	PageFrame().Title(versionStr);
}

void SettingsPage::ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownOpened(sender);
}

void SettingsPage::ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownClosed(sender);
}

}
