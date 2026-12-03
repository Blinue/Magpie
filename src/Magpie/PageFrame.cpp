#include "pch.h"
#include "PageFrame.h"
#if __has_include("PageFrame.g.cpp")
#include "PageFrame.g.cpp"
#endif
#include "App.h"
#include "XamlHelper.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Data;
using namespace Windows::UI::Xaml::Input;
using namespace Windows::UI::Text;

namespace winrt::Magpie::implementation {

PageFrame::PageFrame() {
	DefaultStyleKey(box_value(GetRuntimeClassName()));
}

void PageFrame::OnApplyTemplate() {
	base_type::OnApplyTemplate();

	_OnIconChanged();
	_OnHeaderActionChanged();
}

void PageFrame::Title(hstring value) noexcept {
	if (_title == value) {
		return;
	}

	_title = std::move(value);
	RaisePropertyChanged(L"Title");
}

void PageFrame::Icon(IconElement value) noexcept {
	if (_icon == value) {
		return;
	}

	_icon = std::move(value);
	RaisePropertyChanged(L"Icon");

	_OnIconChanged();
}

void PageFrame::HeaderAction(FrameworkElement value) noexcept {
	if (_headerAction == value) {
		return;
	}

	_headerAction = std::move(value);
	RaisePropertyChanged(L"HeaderAction");

	_OnHeaderActionChanged();
}

void PageFrame::Loaded(IInspectable const&, RoutedEventArgs const&) {
	// Win10 中更新 ToolTip 的主题
	XamlHelper::UpdateThemeOfTooltips(*this, App::Get().IsDarkTheme() ? ElementTheme::Dark : ElementTheme::Light);
}

void PageFrame::SizeChanged(IInspectable const&, SizeChangedEventArgs const& e) {
	// 宽度较小时减小边距。560~590 之间内容宽度不变，因此布局不会突然变化。
	double spacing = (std::clamp(e.NewSize().Width, 560.0f, 590.0f) - 510.0f) / 2.0f;
	Thickness thickness = { spacing,0,spacing,0 };

	if (auto headerGrid = GetTemplateChild(L"HeaderGrid").try_as<FrameworkElement>()) {
		headerGrid.Margin(thickness);
	}

	if (auto scrollViewer = GetTemplateChild(L"ContentScrollViewer").try_as<Control>()) {
		scrollViewer.Padding(thickness);
	}
}

void PageFrame::ContentScrollViewer_PointerPressed(IInspectable const&, PointerRoutedEventArgs const&) {
	XamlHelper::CloseComboBoxPopup(XamlRoot());
}

void PageFrame::ContentScrollViewer_ViewChanging(IInspectable const&, ScrollViewerViewChangingEventArgs const&) {
	XamlHelper::CloseComboBoxPopup(XamlRoot());
}

void PageFrame::ContentScrollViewer_KeyDown(IInspectable const& sender, KeyRoutedEventArgs const& args) {
	ScrollViewer scrollViewer = sender.try_as<ScrollViewer>();
	switch (args.Key()) {
	case VirtualKey::Up:
		scrollViewer.ChangeView(scrollViewer.HorizontalOffset(), scrollViewer.VerticalOffset() - 100, 1);
		break;
	case VirtualKey::Down:
		scrollViewer.ChangeView(scrollViewer.HorizontalOffset(), scrollViewer.VerticalOffset() + 100, 1);
		break;
	default:
		break;
	}
}

void PageFrame::_OnIconChanged() {
	if (FrameworkElement presenter = GetTemplateChild(L"IconPresenter").try_as<FrameworkElement>()) {
		presenter.Visibility(_icon ? Visibility::Visible : Visibility::Collapsed);
	}
}

void PageFrame::_OnHeaderActionChanged() {
	if (FrameworkElement presenter = GetTemplateChild(L"HeaderActionPresenter").try_as<FrameworkElement>()) {
		presenter.Visibility(_headerAction ? Visibility::Visible : Visibility::Collapsed);
	}
}

}
