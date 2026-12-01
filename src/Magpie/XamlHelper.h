#pragma once
#include "SmallVector.h"

namespace Magpie {

struct XamlHelper {
	// 使 XAML Islands 背景透明
	static void SetWindowBackgroundTransparency(const winrt::Window& window, bool transparent) noexcept;

	static void CloseComboBoxPopup(const winrt::XamlRoot& root);

	static void ClosePopups(const winrt::XamlRoot& root);

	static void UpdateThemeOfXamlPopups(const winrt::XamlRoot& root, winrt::ElementTheme theme);

	static void RepositionXamlPopups(const winrt::XamlRoot& root, bool closeFlyoutPresenter);

	static void UpdateThemeOfTooltips(const winrt::DependencyObject& root, winrt::ElementTheme theme);

	static bool ContainsControl(const winrt::DependencyObject& parent, const winrt::DependencyObject& target);

	static bool IsNullOrEmptyString(const winrt::IInspectable& value) noexcept;

	template <typename T, std::enable_if_t<std::is_base_of_v<winrt::IInspectable, T>, int> = 0>
	static SmallVector<T> GetItems(const winrt::IVector<T>& container) noexcept {
		SmallVector<T> items;
		items.resize(container.Size(), nullptr);
		if (!items.empty()) {
			container.GetMany(0, std::span(items));
		}
		return items;
	}
};

}
