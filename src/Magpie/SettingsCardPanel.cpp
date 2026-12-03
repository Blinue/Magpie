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
// SettingsCardVerticalHeaderContentSpacing
static constexpr uint32_t Vertical_Spacing = 8;

DependencyProperty SettingsCardPanel::_contentAlignmentProperty{ nullptr };
DependencyProperty SettingsCardPanel::_isWrapEnabledProperty{ nullptr };

SettingsCardPanel::SettingsCardPanel() {
	_RegisterDependencyProperties();
}

static bool IsEmptySize(Size size) noexcept {
	return size.Width == 0.0f || size.Height == 0.0f;
}

Size SettingsCardPanel::MeasureOverride(Size availableSize) {
	assert(!std::isinf(availableSize.Width));

	_isWrapped = false;

	const enum ContentAlignment contentAlignment = ContentAlignment();
	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());
	assert(children.size() == 2);

	const winrt::UIElement& header = children[0];
	const winrt::UIElement& content = children[1];

	content.Measure(availableSize);
	const Size contentSize = content.DesiredSize();

	// 左对齐时不显示 header
	if (contentAlignment == ContentAlignment::Left) {
		return { availableSize.Width, contentSize.Height };
	}

	// content 无内容则只显示 header
	if (IsEmptySize(contentSize)) {
		header.Measure(availableSize);
		Size headerSize = header.DesiredSize();
		return { availableSize.Width, headerSize.Height };
	}

	const float headerAvailWidth = 
		std::max(availableSize.Width - Horizontal_Spacing - contentSize.Width, 0.0f);
	const bool mustWrap = contentAlignment == ContentAlignment::Vertical;
	const bool mayWrap = mustWrap || (headerAvailWidth <= Wrap_Threshold && IsWrapEnabled());

	if (mayWrap) {
		// 测量时提供足够的空间，如果剩余的空间不够容纳 header 则换行
		header.Measure({ availableSize.Width,
			std::max(availableSize.Height - contentSize.Height, 0.0f) });
	} else {
		// 始终水平排列
		header.Measure({ headerAvailWidth,availableSize.Height });
	}

	Size headerSize = header.DesiredSize();
	// header 无内容则只显示 content
	if (IsEmptySize(headerSize)) {
		return { availableSize.Width, contentSize.Height };
	}

	if (mustWrap || (mayWrap && headerSize.Width > headerAvailWidth)) {
		// 竖直排列
		_isWrapped = true;
		return { availableSize.Width, headerSize.Height + Vertical_Spacing + contentSize.Height };
	} else {
		// 水平排列
		return { availableSize.Width, std::max(headerSize.Height, contentSize.Height) };
	}
}

Size SettingsCardPanel::ArrangeOverride(Size finalSize) {
	const enum ContentAlignment contentAlignment = ContentAlignment();
	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());
	assert(children.size() == 2);

	const winrt::UIElement& header = children[0];
	const winrt::UIElement& content = children[1];

	// 左对齐时不显示 header
	if (contentAlignment == ContentAlignment::Left) {
		Size contentSize = content.DesiredSize();
		content.Arrange({
			0,
			(finalSize.Height - contentSize.Height) / 2,
			contentSize.Width,
			contentSize.Height
		});
		return finalSize;
	}

	Size headerSize = header.DesiredSize();
	Size contentSize = content.DesiredSize();
	
	if (_isWrapped) {
		header.Arrange({ 0,0,headerSize.Width,headerSize.Height });

		// 竖直排列时遵循 content 的水平对齐属性
		enum HorizontalAlignment alignment = HorizontalAlignment::Left;
		if (FrameworkElement elem = content.try_as<FrameworkElement>()) {
			alignment = elem.HorizontalAlignment();
		}

		Rect contentRect = {
			0,
			IsEmptySize(headerSize) ? 0 : headerSize.Height + Vertical_Spacing,
			contentSize.Width,
			contentSize.Height
		};

		switch (alignment) {
		case HorizontalAlignment::Center:
			contentRect.X = (finalSize.Width - contentSize.Width) / 2;
			break;
		case HorizontalAlignment::Right:
			contentRect.X = finalSize.Width - contentSize.Width;
			break;
		case HorizontalAlignment::Stretch:
			contentRect.Width = finalSize.Width;
			break;
		default:
			break;
		}

		content.Arrange(contentRect);
	} else {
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
		PropertyMetadata(box_value(ContentAlignment::Right), &SettingsCardPanel::_OnLayoutPropertyChanged)
	);

	_isWrapEnabledProperty = DependencyProperty::Register(
		L"IsWrapEnabled",
		xaml_typename<bool>(),
		xaml_typename<class_type>(),
		PropertyMetadata(box_value(true), &SettingsCardPanel::_OnLayoutPropertyChanged)
	);
}

void SettingsCardPanel::_OnLayoutPropertyChanged(
	const DependencyObject& sender,
	const DependencyPropertyChangedEventArgs&
) {
	SettingsCardPanel* that = get_self<SettingsCardPanel>(sender.try_as<class_type>());
	that->InvalidateMeasure();
	that->InvalidateArrange();
}

}
