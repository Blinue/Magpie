#pragma once
#include "SettingsExpanderCornerRadiusConverter.g.h"

namespace winrt::Magpie::implementation {

struct SettingsExpanderCornerRadiusConverter : SettingsExpanderCornerRadiusConverterT<SettingsExpanderCornerRadiusConverter> {
    IInspectable Convert(const IInspectable& value, Interop::TypeName const&, const IInspectable&, hstring const&);
    IInspectable ConvertBack(const IInspectable& value, Interop::TypeName const&, const IInspectable&, hstring const&);
};

}

BASIC_FACTORY(SettingsExpanderCornerRadiusConverter)
