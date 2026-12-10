#pragma once
#include "PageFrame.g.h"

namespace winrt::Magpie::implementation {

struct PageFrame : PageFrameT<PageFrame>,
				   wil::notify_property_changed_base<PageFrame> {
	PageFrame();

	void OnApplyTemplate();

	hstring Title() const noexcept { return _title; }
	void Title(hstring value) noexcept;

	IconElement Icon() const noexcept { return _icon; }
	void Icon(IconElement value) noexcept;

	FrameworkElement HeaderAction() const noexcept { return _headerAction; }
	void HeaderAction(FrameworkElement value) noexcept;

	void Loaded(const IInspectable&, const RoutedEventArgs&);

	void SizeChanged(const IInspectable&, const SizeChangedEventArgs&);

	void OnContentChanged(const IInspectable& oldContent, const IInspectable& newContent);

	void ContentScrollViewer_PointerPressed(const IInspectable&, Input::PointerRoutedEventArgs const&);
	void ContentScrollViewer_ViewChanging(const IInspectable&, ScrollViewerViewChangingEventArgs const&);
	void ContentScrollViewer_KeyDown(const IInspectable& sender, const Input::KeyRoutedEventArgs& args);

private:
	void _OnIconChanged();
	void _OnHeaderActionChanged();

	hstring _title;
	IconElement _icon{ nullptr };
	FrameworkElement _headerAction{ nullptr };
};

}

BASIC_FACTORY(PageFrame)
