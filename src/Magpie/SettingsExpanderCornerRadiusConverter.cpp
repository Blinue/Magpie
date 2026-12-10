#include "pch.h"
#include "SettingsExpanderCornerRadiusConverter.h"
#if __has_include("SettingsExpanderCornerRadiusConverter.g.cpp")
#include "SettingsExpanderCornerRadiusConverter.g.cpp"
#endif

using namespace winrt;
using namespace Windows::UI::Xaml::Interop;

namespace winrt::Magpie::implementation {

IInspectable SettingsExpanderCornerRadiusConverter::Convert(const IInspectable& value, TypeName const&, const IInspectable&, hstring const&) {
	auto cornerRadius = value.try_as<CornerRadius>();
	if (!cornerRadius) {
		return value;
	}

	cornerRadius->TopLeft = 0;
	cornerRadius->TopRight = 0;
	return box_value(*cornerRadius);
}

IInspectable SettingsExpanderCornerRadiusConverter::ConvertBack(const IInspectable& value, TypeName const&, const IInspectable&, hstring const&) {
	return value;
}

}
