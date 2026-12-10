#pragma once
#include "ScalingModesPage.g.h"
#include "ScalingModeItem.h"
#include "ScalingModesViewModel.h"

namespace winrt::Magpie::implementation {

struct ScalingModesPage : ScalingModesPageT<ScalingModesPage> {
	ScalingModesPage();

	winrt::Magpie::ScalingModesViewModel ViewModel() const noexcept {
		return *_viewModel;
	}

	void ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const;

	void ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const;

	void NumberBox_Loaded(const IInspectable& sender, const RoutedEventArgs&);

	void EffectSettingsCard_Loaded(const IInspectable& sender, const RoutedEventArgs&);

	void AddEffectButton_Click(const IInspectable& sender, const RoutedEventArgs&);

	void NewScalingModeFlyout_Opening(const IInspectable&, const IInspectable&);

	void NewScalingModeNameTextBox_KeyDown(const IInspectable&, const Input::KeyRoutedEventArgs& args);

	void NewScalingModeConfirmButton_Click(const IInspectable& sender, const RoutedEventArgs&);

	void ScalingModeMoreOptionsButton_Click(const IInspectable& sender, const RoutedEventArgs&);

	void RemoveScalingModeMenuItem_Click(const IInspectable& sender, const RoutedEventArgs&);
private:
	void _BuildEffectMenu() noexcept;

	void _AddEffectMenuFlyoutItem_Click(const IInspectable& sender, const RoutedEventArgs&);

	IInspectable _moreOptionsButton{ nullptr };

	MenuFlyout _addEffectMenuFlyout;
	com_ptr<ScalingModesViewModel> _viewModel = make_self<ScalingModesViewModel>();
	ScalingModeItem* _curScalingMode = nullptr;
};

}

BASIC_FACTORY(ScalingModesPage)
