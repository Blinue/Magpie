#include "pch.h"
#include "HomePage.h"
#if __has_include("HomePage.g.cpp")
#include "HomePage.g.cpp"
#endif
#include "ControlHelper.h"
#include "XamlHelper.h"

using namespace ::Magpie;

namespace winrt::Magpie::implementation {

void HomePage::Slider_Loaded(const IInspectable& sender, const RoutedEventArgs&) const {
	// 修正 Slider 中 Tooltip 的主题
	XamlHelper::UpdateThemeOfTooltips(sender.try_as<DependencyObject>(), ActualTheme());
}

void HomePage::ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownOpened(sender);
}

void HomePage::ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownClosed(sender);
}

void HomePage::InfoBar_SizeChanged(const IInspectable& sender, SizeChangedEventArgs const&) const {
	// 修复 InfoBar 中 Tooltip 的主题
	XamlHelper::UpdateThemeOfTooltips(sender.try_as<DependencyObject>(), ActualTheme());
}

}
