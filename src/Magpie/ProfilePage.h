#pragma once
#include "ProfilePage.g.h"
#include "ProfileViewModel.h"

namespace winrt::Magpie::implementation {

struct ProfilePage : ProfilePageT<ProfilePage> {
	void OnNavigatedTo(Navigation::NavigationEventArgs const& args);

	winrt::Magpie::ProfileViewModel ViewModel() const noexcept {
		return *_viewModel;
	}

	void ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const;

	void ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const;

	void NumberBox_Loaded(const IInspectable& sender, const RoutedEventArgs&) const;

	void Slider_Loaded(const IInspectable& sender, const RoutedEventArgs&) const;

	void InitialWindowedScaleFactorComboBox_SelectionChanged(const IInspectable&, SelectionChangedEventArgs const&);

	void CursorScalingComboBox_SelectionChanged(const IInspectable&, SelectionChangedEventArgs const&);

	void RenameMenuItem_Click(const IInspectable&, const RoutedEventArgs&);

	void RenameFlyout_Opening(const IInspectable&, const IInspectable&);

	void RenameConfirmButton_Click(const IInspectable&, const RoutedEventArgs&);

	void RenameTextBox_KeyDown(const IInspectable&, const Input::KeyRoutedEventArgs& args);

	void ReorderMenuItem_Click(const IInspectable&, const RoutedEventArgs&);

	void DeleteMenuItem_Click(const IInspectable&, const RoutedEventArgs&);

	void DeleteButton_Click(const IInspectable&, const RoutedEventArgs&);

	void LaunchParametersTextBox_KeyDown(const IInspectable&, const Input::KeyRoutedEventArgs& args);

private:
	com_ptr<ProfileViewModel> _viewModel;
};

}

BASIC_FACTORY(ProfilePage)
