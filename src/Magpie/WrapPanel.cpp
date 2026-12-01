// 移植自 https://github.com/CommunityToolkit/WindowsCommunityToolkit/tree/77b009ddf591b78dfc5bad0088c99ce35406170b/Microsoft.Toolkit.Uwp.UI.Controls.Primitives/WrapPanel
// 这个类已经很成熟了，遇到 bug 我们自己修复，无需跟进新的上游，如 CommunityToolkit/Windows 或 WinUI 3。

#include "pch.h"
#include "WrapPanel.h"
#if __has_include("WrapPanel.g.cpp")
#include "WrapPanel.g.cpp"
#endif
#include "XamlHelper.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls;

namespace winrt::Magpie::implementation {

void WrapPanel::HorizontalSpacing(double value) {
	if (_horizontalSpacing == value) {
		return;
	}

	_horizontalSpacing = value;
	RaisePropertyChanged(L"HorizontalSpacing");

	_UpdateLayout();
}

void WrapPanel::VerticalSpacing(double value) {
	if (_verticalSpacing == value) {
		return;
	}

	_verticalSpacing = value;
	RaisePropertyChanged(L"VerticalSpacing");

	_UpdateLayout();
}

void WrapPanel::Orientation(enum Orientation value) {
	if (_orientation == value) {
		return;
	}

	_orientation = value;
	RaisePropertyChanged(L"Orientation");

	_UpdateLayout();
}

void WrapPanel::Padding(const Thickness& value) {
	if (_padding == value) {
		return;
	}

	_padding = value;
	RaisePropertyChanged(L"Padding");

	_UpdateLayout();
}

void WrapPanel::StretchChild(Magpie::StretchChild value) {
	if (_stretchChild == value) {
		return;
	}

	_stretchChild = value;
	RaisePropertyChanged(L"StretchChild");

	_UpdateLayout();
}

Size WrapPanel::MeasureOverride(Size availableSize) {
	const Thickness padding = Padding();
	const Size childAvailableSize = {
		std::max(availableSize.Width - (float)padding.Left - (float)padding.Right, 0.0f),
		std::max(availableSize.Height - (float)padding.Top - (float)padding.Bottom, 0.0f)
	};

	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());

	for (const UIElement& item : children) {
		item.Measure(childAvailableSize);
	}

	return _UpdateRows(availableSize, children);
}

Size WrapPanel::ArrangeOverride(Size finalSize) {
	if (_rows.empty()) {
		return finalSize;
	}

	SmallVector<winrt::UIElement> children = XamlHelper::GetItems(Children());

	// 更新布局
	uint32_t childIndex = 0;
	for (const Row& row : _rows) {
		for (const UvRect& rect : row.childrenRects) {
			UIElement* child = &children[childIndex++];
			while (child->Visibility() == Visibility::Collapsed) {
				// _rows 不包含不可见的子项
				++childIndex;
				++child;
			}

			UvRect arrangeRect{
				rect.position,
				UvMeasure(rect.size.u, row.size.v),
			};
			child->Arrange(arrangeRect.ToRect(_orientation));
		}
	}

	return finalSize;
}

void WrapPanel::_UpdateLayout() const {
	InvalidateMeasure();
	InvalidateArrange();
}

Size WrapPanel::_UpdateRows(Size availableSize, std::span<winrt::UIElement> children) {
	_rows.clear();

	const uint32_t count = (uint32_t)children.size();
	const UvMeasure paddingStart(_orientation, (float)_padding.Left, (float)_padding.Top);
	const UvMeasure paddingEnd(_orientation, (float)_padding.Right, (float)_padding.Bottom);
	
	if (count > 0) {
		const UvMeasure parentMeasure(_orientation, availableSize.Width, availableSize.Height);
		const UvMeasure spacingMeasure(_orientation, (float)HorizontalSpacing(), (float)VerticalSpacing());
		UvMeasure position(_orientation, (float)_padding.Left, (float)_padding.Top);

		Row currentRow;
		UvMeasure finalMeasure(_orientation, 0.0f, 0.0f);

		
		for (uint32_t i = 0; i < count; ++i) {
			const UIElement& item = children[i];

			if (item.Visibility() == Visibility::Collapsed) {
				// 不可见的子项不添加间距
				continue;
			}

			UvMeasure desiredMeasure(_orientation, item.DesiredSize());
			if (desiredMeasure.u + position.u + paddingEnd.u > parentMeasure.u) {
				finalMeasure.u = std::max(finalMeasure.u, position.u - spacingMeasure.u);

				// 下一行
				position.u = paddingStart.u;
				position.v += currentRow.size.v + spacingMeasure.v;

				_rows.push_back(std::move(currentRow));
				currentRow = {};
			}

			if (i == count - 1 && _stretchChild == StretchChild::Last && !std::isinf(parentMeasure.u)) {
				// 让最后一个子项填满剩余空间，剩余空间必须有限才有意义
				desiredMeasure.u = parentMeasure.u - position.u;
			}

			currentRow.Add(position, desiredMeasure);

			// 下一个子项的位置
			position.u += desiredMeasure.u + spacingMeasure.u;
		}

		// 添加最后一行
		if (!currentRow.childrenRects.empty()) {
			finalMeasure.u = std::max(finalMeasure.u, position.u - spacingMeasure.u);
			_rows.push_back(std::move(currentRow));
		}

		if (!_rows.empty()) {
			// 计算 finalMeasure 的 v 分量
			UvRect lastRowRect = _rows.back().Rect();
			finalMeasure.v = lastRowRect.position.v + lastRowRect.size.v;

			finalMeasure.Add(paddingEnd);
			return finalMeasure.ToSize(_orientation);
		}
	}
	
	return UvMeasure(paddingStart.u + paddingEnd.u, paddingStart.v + paddingEnd.v).ToSize(_orientation);
}

}
