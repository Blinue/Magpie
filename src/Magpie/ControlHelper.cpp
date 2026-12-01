#include "pch.h"
#include "ControlHelper.h"
#include "App.h"
#include "RootPage.h"

using namespace winrt::Magpie::implementation;
namespace winrt {
using namespace Windows::UI::Xaml::Controls;
}

namespace Magpie {

void ControlHelper::ComboBox_DropDownOpened(const IInspectable& sender) {
	// 修复下拉框不适配主题的问题
	// https://github.com/microsoft/microsoft-ui-xaml/issues/6622
	const auto& rootPage = App::Get().RootPage();
	XamlHelper::UpdateThemeOfXamlPopups(rootPage.XamlRoot(), rootPage.ActualTheme());

	// 修复下拉框显示后 ComboBox 尺寸变化的问题
	// https://github.com/microsoft/microsoft-ui-xaml/issues/4551
	winrt::ComboBox comboBox = sender.try_as<winrt::ComboBox>();
	// 旧尺寸备份在 Tag 里
	assert(!comboBox.Tag());
	comboBox.Tag(winrt::box_value(winrt::Size((float)comboBox.Width(), (float)comboBox.Height())));
	comboBox.Width(comboBox.ActualWidth());
	comboBox.Height(comboBox.ActualHeight());
}

void ControlHelper::ComboBox_DropDownClosed(const winrt::IInspectable& sender) {
	winrt::ComboBox comboBox = sender.try_as<winrt::ComboBox>();
	// 还原旧尺寸
	if (std::optional<winrt::Size> oldSize = comboBox.Tag().try_as<winrt::Size>()) {
		comboBox.Tag(nullptr);
		comboBox.Width(oldSize->Width);
		comboBox.Height(oldSize->Height);
	} else {
		assert(false);
	}
}

void ControlHelper::NumberBox_Loaded(const IInspectable& sender) {
	// 确保模板已应用
	sender.try_as<winrt::MUXC::NumberBox>().ApplyTemplate();

	// 设置内部 TextBox 的右键菜单
	sender.try_as<winrt::IControlProtected>()
		.GetTemplateChild(L"InputBox")
		.try_as<winrt::TextBox>()
		.ContextFlyout(winrt::Magpie::TextMenuFlyout());
}

}
