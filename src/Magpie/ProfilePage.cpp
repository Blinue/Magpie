#include "pch.h"
#include "ProfilePage.h"
#if __has_include("ProfilePage.g.cpp")
#include "ProfilePage.g.cpp"
#endif
#include "App.h"
#include "ControlHelper.h"
#include "Profile.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls::Primitives;
using namespace Windows::UI::Xaml::Input;

namespace winrt::Magpie::implementation {

void ProfilePage::OnNavigatedTo(Navigation::NavigationEventArgs const& args) {
	int profileIdx = args.Parameter().try_as<int>().value();
	_viewModel = make_self<ProfileViewModel>(profileIdx);
}

void ProfilePage::ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownOpened(sender);
}

void ProfilePage::ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownClosed(sender);
}

void ProfilePage::NumberBox_Loaded(const IInspectable& sender, const RoutedEventArgs&) const {
	ControlHelper::NumberBox_Loaded(sender);
}

void ProfilePage::Slider_Loaded(const IInspectable& sender, const RoutedEventArgs&) const {
	// 修正 Slider 中 Tooltip 的主题
	XamlHelper::UpdateThemeOfTooltips(sender.try_as<DependencyObject>(), ActualTheme());
}

void ProfilePage::InitialWindowedScaleFactorComboBox_SelectionChanged(const IInspectable&, SelectionChangedEventArgs const&) {
	if ((InitialWindowedScaleFactor)_viewModel->InitialWindowedScaleFactor() == InitialWindowedScaleFactor::Custom) {
		InitialWindowedScaleFactorComboBox().MinWidth(0);
		CustomInitialWindowedScaleFactorNumberBox().Visibility(Visibility::Visible);
		CustomInitialWindowedScaleFactorLabel().Visibility(Visibility::Visible);
	} else {
		const double minWidth = App::Get().Resources()
			.Lookup(box_value(L"SettingsCardContentMinWidth"))
			.try_as<double>().value();
		InitialWindowedScaleFactorComboBox().MinWidth(minWidth);
		CustomInitialWindowedScaleFactorNumberBox().Visibility(Visibility::Collapsed);
		CustomInitialWindowedScaleFactorLabel().Visibility(Visibility::Collapsed);
	}
}

void ProfilePage::CursorScalingComboBox_SelectionChanged(const IInspectable&, SelectionChangedEventArgs const&) {
	if ((CursorScaling)_viewModel->CursorScaling() == CursorScaling::Custom) {
		CursorScalingComboBox().MinWidth(0);
		CustomCursorScaleFactorNumberBox().Visibility(Visibility::Visible);
		CustomCursorScaleFactorLabel().Visibility(Visibility::Visible);
	} else {
		const double minWidth = App::Get().Resources()
			.Lookup(box_value(L"SettingsCardContentMinWidth"))
			.try_as<double>().value();
		CursorScalingComboBox().MinWidth(minWidth);
		CustomCursorScaleFactorNumberBox().Visibility(Visibility::Collapsed);
		CustomCursorScaleFactorLabel().Visibility(Visibility::Collapsed);
	}
}

void ProfilePage::RenameMenuItem_Click(const IInspectable&, const RoutedEventArgs&) {
	RenameFlyout().ShowAt(MoreOptionsButton());
}

void ProfilePage::RenameFlyout_Opening(const IInspectable&, const IInspectable&) {
	TextBox tb = RenameTextBox();
	hstring name = _viewModel->Name();
	tb.Text(name);
	tb.SelectionStart(name.size());
}

void ProfilePage::RenameConfirmButton_Click(const IInspectable&, const RoutedEventArgs&) {
	RenameFlyout().Hide();
	_viewModel->Rename();
}

void ProfilePage::RenameTextBox_KeyDown(const IInspectable&, const Input::KeyRoutedEventArgs& args) {
	if (args.Key() == VirtualKey::Enter && _viewModel->IsRenameConfirmButtonEnabled()) {
		RenameConfirmButton_Click(nullptr, nullptr);
	}
}

void ProfilePage::ReorderMenuItem_Click(const IInspectable&, const RoutedEventArgs&) {
	ReorderFlyout().ShowAt(MoreOptionsButton());
}

void ProfilePage::DeleteMenuItem_Click(const IInspectable&, const RoutedEventArgs&) {
	DeleteFlyout().ShowAt(MoreOptionsButton());
}

void ProfilePage::DeleteButton_Click(const IInspectable&, const RoutedEventArgs&) {
	DeleteFlyout().Hide();
	_viewModel->Delete();
}

void ProfilePage::LaunchParametersTextBox_KeyDown(const IInspectable&, const Input::KeyRoutedEventArgs& args) {
	if (args.Key() == VirtualKey::Enter) {
		Focus(FocusState::Pointer);
	}
}

}
