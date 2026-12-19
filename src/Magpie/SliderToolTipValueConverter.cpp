#include "pch.h"
#include "SliderToolTipValueConverter.h"
#if __has_include("SliderToolTipValueConverter.g.cpp")
#include "SliderToolTipValueConverter.g.cpp"
#endif

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Interop;

namespace winrt::Magpie::implementation {

// 根据 StepFrequency 的有效位数决定精度
static uint32_t ComputePrecision(double value) noexcept {
	assert(value >= 0);
	uint32_t precision = 0;

	// 最多 4 位精度，如果 StepFrequency 从 float 转换而来精度会比较低
	constexpr double EPSILON = 1e-4;

	while (true) {
		double fractional = value - floor(value);
		if (fractional < EPSILON || fractional > 1.0 - EPSILON) {
			return precision;
		}

		if (++precision == 4) {
			return precision;
		}

		value *= 10;
	}
}

double SliderToolTipValueConverter::StepFrequency() const noexcept {
	return _stepFrequency;
}

void SliderToolTipValueConverter::StepFrequency(double value) {
	_stepFrequency = value;
	_precision = ComputePrecision(value);
}

IInspectable SliderToolTipValueConverter::Convert(
	const IInspectable& value,
	const TypeName&,
	const IInspectable&,
	const hstring&
) {
	// NOLINTNEXTLINE(clang-analyzer-security.ArrayBound)
	return box_value(fmt::format(L"{:.{}f}", value.try_as<double>().value(), _precision));
}

IInspectable SliderToolTipValueConverter::ConvertBack(
	const IInspectable&,
	const TypeName&,
	const IInspectable&,
	const hstring&
) {
	assert(false);
	return nullptr;
}

}
