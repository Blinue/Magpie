#pragma once
#include "SliderToolTipValueConverter.g.h"

namespace winrt::Magpie::implementation {

// Slider 的默认转换存在精度错误
struct SliderToolTipValueConverter : SliderToolTipValueConverterT<SliderToolTipValueConverter> {
	double StepFrequency() const noexcept;
	void StepFrequency(double value);

	IInspectable Convert(const IInspectable& value, const Interop::TypeName&, const IInspectable&, const hstring&);
	IInspectable ConvertBack(const IInspectable& value, const Interop::TypeName&, const IInspectable&, const hstring&);

private:
	double _stepFrequency = 0.0f;
	uint32_t _precision = 0;
};

}

BASIC_FACTORY(SliderToolTipValueConverter)
