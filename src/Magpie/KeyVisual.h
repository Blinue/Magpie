#pragma once
#include "KeyVisualState.g.h"
#include "KeyVisual.g.h"

namespace winrt::Magpie::implementation {

struct KeyVisualState : KeyVisualStateT<KeyVisualState> {
	KeyVisualState(int key, bool isError) : _key(key), _isError(isError) {}

	int Key() const noexcept { return _key; }
	bool IsError() const noexcept { return _isError; }

private:
	int _key;
	bool _isError;
};

struct KeyVisual : KeyVisualT<KeyVisual>, wil::notify_property_changed_base<KeyVisual> {
	void OnApplyTemplate();

	winrt::Magpie::KeyVisualState State() const noexcept { return *_state; }
	void State(winrt::Magpie::KeyVisualState value);

	winrt::Magpie::VisualType VisualType() const noexcept { return _visualType; }
	void VisualType(winrt::Magpie::VisualType value);

private:
	void _IsEnabledChanged(const IInspectable&, DependencyPropertyChangedEventArgs const&);

	void _Update();

	void _SetErrorState();
	void _SetEnabledState();
	void _SetVisualState(bool isIcon);

	KeyVisualState* _state = nullptr;
	winrt::Magpie::VisualType _visualType = winrt::Magpie::VisualType::Small;
	
	IsEnabledChanged_revoker _isEnabledChangedRevoker;
};

}

BASIC_FACTORY(KeyVisual)
