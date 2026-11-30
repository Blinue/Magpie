#pragma once
#include "SettingsCardPanel.g.h"

namespace winrt::Magpie::implementation {

struct SettingsCardPanel : SettingsCardPanelT<SettingsCardPanel>,
						   wil::notify_property_changed_base<SettingsCardPanel> {
	DEFINE_DEPENDENCY_PROPERTY(winrt::Magpie::ContentAlignment, ContentAlignment, _contentAlignmentProperty)
	DEFINE_DEPENDENCY_PROPERTY(bool, IsWrapEnabled, _isWrapEnabledProperty)

public:
	SettingsCardPanel();

	Size MeasureOverride(Size availableSize);

	Size ArrangeOverride(Size finalSize);

private:
	static void _RegisterDependencyProperties();

	static void _OnLayoutPropertyChanged(
		const DependencyObject& sender,
		const DependencyPropertyChangedEventArgs& args
	);

	bool _isWrapped = false;
};

}

BASIC_FACTORY(SettingsCardPanel)
