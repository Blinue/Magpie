#include "pch.h"
#include "KeyVisual.h"
#if __has_include("KeyVisual.g.cpp")
#include "KeyVisual.g.cpp"
#endif
#include "Win32Helper.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Markup;

namespace winrt::Magpie::implementation {

KeyVisual::KeyVisual() {
	DefaultStyleKey(box_value(GetRuntimeClassName()));
}

void KeyVisual::Key(int value) {
	if (value == _key) {
		return;
	}

	_key = value;
	RaisePropertyChanged(L"Key");

	_Update();
}

void KeyVisual::VisualType(winrt::Magpie::VisualType value) {
	if (value == _visualType) {
		return;
	}

	_visualType = value;
	RaisePropertyChanged(L"VisualType");

	_Update();
}

void KeyVisual::IsError(bool value) {
	if (value == _isError) {
		return;
	}

	_isError = value;
	RaisePropertyChanged(L"IsError");

	_SetErrorState();
}

void KeyVisual::OnApplyTemplate() {
	base_type::OnApplyTemplate();

	_isEnabledChangedRevoker.revoke();

	_keyPresenter = GetTemplateChild(L"KeyPresenter").try_as<ContentPresenter>();

	_Update();
	_SetEnabledState();
	_SetErrorState();

	_isEnabledChangedRevoker = IsEnabledChanged(auto_revoke, { this, &KeyVisual::_IsEnabledChanged });
}

void KeyVisual::_IsEnabledChanged(IInspectable const&, DependencyPropertyChangedEventArgs const&) {
	_SetEnabledState();
}

void KeyVisual::_Update() {
	if (!_keyPresenter) {
		return;
	}

	uint8_t key = (uint8_t)Key();
	switch (key) {
	case VK_UP:
		_SetVisualState(true);
		_keyPresenter.Content(box_value(L"\uE96D"));
		break;
	case VK_DOWN:
		_SetVisualState(true);
		_keyPresenter.Content(box_value(L"\uE96E"));
		break;
	case VK_LEFT:
		_SetVisualState(true);
		_keyPresenter.Content(box_value(L"\uE96F"));
		break;
	case VK_RIGHT:
		_SetVisualState(true);
		_keyPresenter.Content(box_value(L"\uE970"));
		break;
	case VK_LWIN:
	{
		_SetVisualState(true);

		PathIcon winIcon = XamlReader::Load(LR"(<PathIcon xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Data="M9,17V9h8v8ZM0,17V9H8v8ZM9,8V0h8V8ZM0,8V0H8V8Z" />)").try_as<PathIcon>();
		Viewbox winIconContainer;
		winIconContainer.Child(winIcon);
		winIconContainer.HorizontalAlignment(HorizontalAlignment::Center);
		winIconContainer.VerticalAlignment(VerticalAlignment::Center);

		double iconDimensions = FontSize();
		winIconContainer.Height(iconDimensions);
		winIconContainer.Width(iconDimensions);
		_keyPresenter.Content(winIconContainer);
		break;
	}
	case VK_LCONTROL:
		_SetVisualState(false);
		_keyPresenter.Content(box_value(L"Ctrl"));
		break;
	case VK_LMENU:
		_SetVisualState(false);
		_keyPresenter.Content(box_value(L"Alt"));
		break;
	case VK_LSHIFT:
		_SetVisualState(true);
		_keyPresenter.Content(box_value(L"\uE752"));
		break;
	default:
		_SetVisualState(false);
		_keyPresenter.Content(box_value(Win32Helper::GetKeyName(key)));
		break;
	}
}

void KeyVisual::_SetErrorState() {
	VisualStateManager::GoToState(*this, IsError() ? L"Error" : L"Default", true);
}

void KeyVisual::_SetEnabledState() {
	VisualStateManager::GoToState(*this, IsEnabled() ? L"Normal" : L"Disabled", true);
}

void KeyVisual::_SetVisualState(bool isIcon) {
	const wchar_t* stateName;
	if (_visualType == VisualType::Small) {
		stateName = isIcon ? L"SmallIcon" : L"SmallText";
	} else {
		stateName = isIcon ? L"LargeIcon" : L"LargeText";
	}

	VisualStateManager::GoToState(*this, stateName, false);
}

}
