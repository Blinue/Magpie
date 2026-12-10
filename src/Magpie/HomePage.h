#pragma once
#include "HomePage.g.h"
#include "HomeViewModel.h"

namespace winrt::Magpie::implementation {

struct HomePage : HomePageT<HomePage> {
	void Slider_Loaded(const IInspectable& sender, const RoutedEventArgs&) const;

	winrt::Magpie::HomeViewModel ViewModel() const noexcept {
		return *_viewModel;
	}

	void ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const;

	void ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const;

	void InfoBar_SizeChanged(const IInspectable& sender, SizeChangedEventArgs const&) const;

private:
	com_ptr<HomeViewModel> _viewModel = make_self<HomeViewModel>();
};

}

BASIC_FACTORY(HomePage)
