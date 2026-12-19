#include "pch.h"
#include "ScalingModesPage.h"
#if __has_include("ScalingModesPage.g.cpp")
#include "ScalingModesPage.g.cpp"
#endif
#include "ControlHelper.h"
#include "EffectsService.h"
#include "StrHelper.h"
#include <parallel_hashmap/phmap.h>

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls::Primitives;
using namespace Windows::UI::Xaml::Input;

namespace winrt::Magpie::implementation {

ScalingModesPage::ScalingModesPage() {
	_BuildEffectMenu();
}

void ScalingModesPage::ComboBox_DropDownOpened(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownOpened(sender);
}

void ScalingModesPage::ComboBox_DropDownClosed(const IInspectable& sender, const IInspectable&) const {
	ControlHelper::ComboBox_DropDownClosed(sender);
}

void ScalingModesPage::NumberBox_Loaded(const IInspectable& sender, const RoutedEventArgs&) {
	ControlHelper::NumberBox_Loaded(sender);
}

void ScalingModesPage::EffectSettingsCard_Loaded(const IInspectable& sender, const RoutedEventArgs&) {
	XamlHelper::UpdateThemeOfTooltips(sender.try_as<DependencyObject>(), ActualTheme());
}

void ScalingModesPage::AddEffectButton_Click(const IInspectable& sender, const RoutedEventArgs&) {
	Button btn = sender.try_as<Button>();
	_curScalingMode = get_self<ScalingModeItem>(btn.Tag().try_as<winrt::Magpie::ScalingModeItem>());
	_addEffectMenuFlyout.ShowAt(btn);
}

void ScalingModesPage::NewScalingModeFlyout_Opening(const IInspectable&, const IInspectable&) {
	_viewModel->PrepareForAdd();
}

void ScalingModesPage::NewScalingModeNameTextBox_KeyDown(const IInspectable&, KeyRoutedEventArgs const& args) {
	if (args.Key() == VirtualKey::Enter) {
		if (_viewModel->IsAddButtonEnabled()) {
			NewScalingModeConfirmButton_Click(nullptr, nullptr);
		}
	}
}

void ScalingModesPage::NewScalingModeConfirmButton_Click(const IInspectable&, const RoutedEventArgs&) {
	NewScalingModeFlyout().Hide();
	_viewModel->AddScalingMode();
}

void ScalingModesPage::ScalingModeMoreOptionsButton_Click(const IInspectable& sender, const RoutedEventArgs&) {
	_moreOptionsButton = sender;
}

void ScalingModesPage::RemoveScalingModeMenuItem_Click(const IInspectable& sender, const RoutedEventArgs&) {
	MenuFlyoutItem menuItem = sender.try_as<MenuFlyoutItem>();
	ScalingModeItem* scalingModeItem = get_self<ScalingModeItem>(menuItem.Tag().try_as<winrt::Magpie::ScalingModeItem>());
	if (scalingModeItem->IsInUse()) {
		// 如果有缩放配置正在使用此缩放模式则弹出确认弹窗
		FlyoutBase::GetAttachedFlyout(menuItem)
			.ShowAt(_moreOptionsButton.try_as<FrameworkElement>());
	} else {
		scalingModeItem->Remove();
	}

	_moreOptionsButton = nullptr;
}

void ScalingModesPage::_BuildEffectMenu() noexcept {
	SmallVector<MenuFlyoutItemBase> rootItems;

	phmap::flat_hash_map<std::wstring, MenuFlyoutSubItem> folders;
	folders.reserve(8);
	for (const EffectInfo& effectInfo : EffectsService::Get().GetEffects()) {
		std::wstring effectName(StrHelper::UTF8ToUTF16(effectInfo.name));

		MenuFlyoutItem item;
		item.Tag(box_value(effectName));
		item.Click({ this, &ScalingModesPage::_AddEffectMenuFlyoutItem_Click });

		size_t delimPos = effectName.find_last_of(L'\\');
		if (delimPos == std::wstring::npos) {
			item.Text(effectName);
			rootItems.emplace_back(std::move(item));
			continue;
		}

		item.Text(std::wstring_view(effectName.begin() + delimPos + 1, effectName.end()));

		std::wstring dir = effectName.substr(0, delimPos);
		auto it = folders.find(dir);
		if (it != folders.end()) {
			it->second.Items().Append(item);
		} else {
			MenuFlyoutSubItem folder;
			folder.Text(dir);
			folder.Items().Append(item);

			rootItems.push_back(folder);
			folders.emplace(std::move(dir), folder);
		}
	}

	std::sort(rootItems.begin(), rootItems.end(), [](MenuFlyoutItemBase const& l, MenuFlyoutItemBase const& r) {
		bool isSubMenu1 = get_class_name(l) == name_of<MenuFlyoutSubItem>();
		bool isSubMenu2 = get_class_name(r) == name_of<MenuFlyoutSubItem>();

		if (isSubMenu1 != isSubMenu2) {
			return isSubMenu1;
		}

		if (isSubMenu1) {
			return l.try_as<MenuFlyoutSubItem>().Text() < r.try_as<MenuFlyoutSubItem>().Text();
		} else {
			return l.try_as<MenuFlyoutItem>().Text() < r.try_as<MenuFlyoutItem>().Text();
		}
	});

	// 排序文件夹中的项目
	for (MenuFlyoutItemBase& item : rootItems) {
		MenuFlyoutSubItem folder = item.try_as<MenuFlyoutSubItem>();
		if (!folder) {
			break;
		}

		IVector<MenuFlyoutItemBase> items = folder.Items();
		// 读取到 vector 中以提高排序性能
		SmallVector<MenuFlyoutItemBase> itemsVec(items.Size(), nullptr);
		items.GetMany(0, std::span(itemsVec));
		std::sort(itemsVec.begin(), itemsVec.end(), [](const MenuFlyoutItemBase& l, const MenuFlyoutItemBase& r) {
			hstring name1 = unbox_value<hstring>(l.try_as<MenuFlyoutItem>().Tag());
			hstring name2 = unbox_value<hstring>(r.try_as<MenuFlyoutItem>().Tag());

			const EffectInfo* effectInfo1 =
				EffectsService::Get().GetEffect(StrHelper::UTF16ToUTF8(name1));
			const EffectInfo* effectInfo2 =
				EffectsService::Get().GetEffect(StrHelper::UTF16ToUTF8(name2));

			const std::string& sortName1 =
				effectInfo1->sortName.empty() ? effectInfo1->name : effectInfo1->sortName;
			const std::string& sortName2 =
				effectInfo2->sortName.empty() ? effectInfo2->name : effectInfo2->sortName;

			return sortName1 < sortName2;
		});
		items.ReplaceAll(std::span(itemsVec));
	}

	for (MenuFlyoutItemBase& item : rootItems) {
		_addEffectMenuFlyout.Items().Append(std::move(item));
	}
}

void ScalingModesPage::_AddEffectMenuFlyoutItem_Click(const IInspectable& sender, const RoutedEventArgs&) {
	hstring effectName = unbox_value<hstring>(sender.try_as<MenuFlyoutItem>().Tag());
	_curScalingMode->AddEffect(effectName);
}

}
