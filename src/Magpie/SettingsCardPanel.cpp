#include "pch.h"
#include "SettingsCardPanel.h"
#if __has_include("SettingsCardPanel.g.cpp")
#include "SettingsCardPanel.g.cpp"
#endif
#include "XamlHelper.h"

using namespace ::Magpie;

namespace winrt::Magpie::implementation {

static constexpr uint32_t Wrap_Threshold = 180;
static constexpr uint32_t Horizontal_Spacing = 12;
static constexpr uint32_t Vertical_Spacing = 8;

DependencyProperty SettingsCardPanel::_contentAlignmentProperty{ nullptr };
DependencyProperty SettingsCardPanel::_isWrapEnabledProperty{ nullptr };

SettingsCardPanel::SettingsCardPanel() {
	_RegisterDependencyProperties();
}

Size SettingsCardPanel::MeasureOverride(Size availableSize) {
	assert(!std::isinf(availableSize.Width));

	const enum ContentAlignment contentAlignment = ContentAlignment();
	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());
	assert(children.size() == 2);

	const winrt::UIElement& header = children[0];
	const winrt::UIElement& content = children[1];

	content.Measure(availableSize);
	const Size contentSize = content.DesiredSize();

	if (contentAlignment == ContentAlignment::Left) {
		return { availableSize.Width, contentSize.Height };
	}

	if (contentSize.Width == 0.0f || contentSize.Height == 0.0f) {
		header.Measure(availableSize);
		Size headerSize = header.DesiredSize();
		return { availableSize.Width, headerSize.Height };
	}

	const float headerAvailWidth = contentAlignment == ContentAlignment::Right ?
		availableSize.Width - Horizontal_Spacing - contentSize.Width : -1.0f;
	const bool mayWrap = contentAlignment == ContentAlignment::Right &&
		headerAvailWidth <= Wrap_Threshold && IsWrapEnabled();

	if (mayWrap) {
		header.Measure({ availableSize.Width,availableSize.Height - contentSize.Height });
	} else {
		header.Measure({ headerAvailWidth,availableSize.Height });
	}

	Size headerSize = header.DesiredSize();
	if (headerSize.Width == 0.0f || headerSize.Height == 0.0f) {
		return { availableSize.Width, contentSize.Height };
	}

	if (mayWrap && headerSize.Width > headerAvailWidth) {
		return { availableSize.Width, headerSize.Height + Vertical_Spacing + contentSize.Height };
	} else {
		return { availableSize.Width, std::max(headerSize.Height, contentSize.Height) };
	}
}

Size SettingsCardPanel::ArrangeOverride(Size finalSize) {
	const enum ContentAlignment contentAlignment = ContentAlignment();
	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());
	assert(children.size() == 2);

	const winrt::UIElement& header = children[0];
	const winrt::UIElement& content = children[1];

	if (contentAlignment == ContentAlignment::Left) {
		Size contentSize = content.DesiredSize();
		content.Arrange({
			0,
			(finalSize.Height - contentSize.Height) / 2,
			contentSize.Width,
			contentSize.Height
		});
	} else if (contentAlignment == ContentAlignment::Vertical) {
		Size headerSize = header.DesiredSize();
		Size contentSize = content.DesiredSize();

		header.Arrange({
			0,
			(finalSize.Height - headerSize.Height) / 2,
			headerSize.Width,
			headerSize.Height
		});

		if (headerSize.Width == 0.0f || headerSize.Height == 0.0f) {
			content.Arrange({
				finalSize.Width - contentSize.Width,
				(finalSize.Height - contentSize.Height) / 2,
				contentSize.Width,
				contentSize.Height
			});
		} else {
			content.Arrange({
				0,
				headerSize.Height + Vertical_Spacing,
				contentSize.Width,
				contentSize.Height
			});
		}
	} else {
		Size headerSize = header.DesiredSize();
		Size contentSize = content.DesiredSize();

		if (headerSize.Width + Horizontal_Spacing + contentSize.Width <= finalSize.Width) {
			header.Arrange({
				0,
				(finalSize.Height - headerSize.Height) / 2,
				headerSize.Width,
				headerSize.Height
			});
			content.Arrange({
				finalSize.Width - contentSize.Width,
				(finalSize.Height - contentSize.Height) / 2,
				contentSize.Width,
				contentSize.Height
			});
		} else {
			header.Arrange({ 0,0,headerSize.Width,headerSize.Height });

			if (headerSize.Width == 0.0f || headerSize.Height == 0.0f) {
				content.Arrange({
					finalSize.Width - contentSize.Width,
					(finalSize.Height - contentSize.Height) / 2,
					contentSize.Width,
					contentSize.Height
				});
			} else {
				content.Arrange({
					0,
					headerSize.Height + Vertical_Spacing,
					contentSize.Width,
					contentSize.Height
				});
			}
		}
	}

	return finalSize;
}

void SettingsCardPanel::_RegisterDependencyProperties() {
	if (_contentAlignmentProperty) {
		return;
	}

	_contentAlignmentProperty = DependencyProperty::Register(
		L"ContentAlignment",
		xaml_typename<Magpie::ContentAlignment>(),
		xaml_typename<class_type>(),
		PropertyMetadata(box_value(ContentAlignment::Right))
	);

	_isWrapEnabledProperty = DependencyProperty::Register(
		L"IsWrapEnabled",
		xaml_typename<bool>(),
		xaml_typename<class_type>(),
		PropertyMetadata(box_value(true), &SettingsCardPanel::_OnIsWrapEnabledChanged)
	);
}

void SettingsCardPanel::_OnIsWrapEnabledChanged(
	DependencyObject const& sender,
	DependencyPropertyChangedEventArgs const&
) {
	SettingsCardPanel* that = get_self<SettingsCardPanel>(sender.try_as<class_type>());
	that->InvalidateMeasure();
	that->InvalidateArrange();
}

}
