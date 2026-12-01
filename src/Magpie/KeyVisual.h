#pragma once
#include "KeyVisual.g.h"

namespace winrt::Magpie::implementation {

struct KeyVisual : KeyVisualT<KeyVisual>, wil::notify_property_changed_base<KeyVisual> {
	void OnApplyTemplate();

	int Key() const noexcept { return _key; }
	void Key(int value);

	winrt::Magpie::VisualType VisualType() const noexcept { return _visualType; }
	void VisualType(winrt::Magpie::VisualType value);

	bool IsError() const noexcept { return _isError; }
	void IsError(bool value);

private:
	void _IsEnabledChanged(IInspectable const&, DependencyPropertyChangedEventArgs const&);

	void _Update();

	void _SetErrorState();
	void _SetEnabledState();
	void _SetVisualState(bool isIcon);

	int _key = 0;
	winrt::Magpie::VisualType _visualType = winrt::Magpie::VisualType::Small;
	
	IsEnabledChanged_revoker _isEnabledChangedRevoker;

	bool _isError = false;
};

}

BASIC_FACTORY(KeyVisual)
