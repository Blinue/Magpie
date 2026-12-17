#pragma once
#include "AboutPage.g.h"
#include "AboutViewModel.h"

namespace winrt::Magpie::implementation {

struct AboutPage : AboutPageT<AboutPage> {
	winrt::Magpie::AboutViewModel ViewModel() const noexcept {
		return *_viewModel;
	}

	void VersionTextBlock_DoubleTapped(const IInspectable&, Input::DoubleTappedRoutedEventArgs const&);

	void BugReport_Click(const IInspectable&, const RoutedEventArgs&);
	void FeatureRequest_Click(const IInspectable&, const RoutedEventArgs&);
	void Discussions_Click(const IInspectable&, const RoutedEventArgs&);

	void InfoBar_SizeChanged(const IInspectable& sender, SizeChangedEventArgs const&) const;

private:
	winrt::com_ptr<AboutViewModel> _viewModel = make_self<AboutViewModel>();
};

}

BASIC_FACTORY(AboutPage)
