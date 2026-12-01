#include "pch.h"
#include "ShortcutControl.h"
#if __has_include("ShortcutControl.g.cpp")
#include "ShortcutControl.g.cpp"
#endif
#include "App.h"
#include "AppSettings.h"
#include "ContentDialogHelper.h"
#include "KeyVisualState.h"
#include "LocalizationService.h"
#include "Logger.h"
#include "MainWindow.h"
#include "ShortcutHelper.h"
#include "ShortcutService.h"

using namespace ::Magpie;
using namespace winrt;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Input;

namespace winrt::Magpie::implementation {

static IVector<IInspectable> ToKeys(const Shortcut& shortcut, bool isError) {
	std::vector<IInspectable> result;

	if (shortcut.win) {
		result.push_back(make<KeyVisualState>(VK_LWIN, isError));
	}
	if (shortcut.ctrl) {
		result.push_back(make<KeyVisualState>(VK_LCONTROL, isError));
	}
	if (shortcut.alt) {
		result.push_back(make<KeyVisualState>(VK_LMENU, isError));
	}
	if (shortcut.shift) {
		result.push_back(make<KeyVisualState>(VK_LSHIFT, isError));
	}
	if (shortcut.code) {
		result.push_back(make<KeyVisualState>((int)shortcut.code, isError));
	}

	return single_threaded_vector(std::move(result));
}

ShortcutControl* ShortcutControl::_that = nullptr;

void ShortcutControl::OnApplyTemplate() {
	base_type::OnApplyTemplate();

	_isEnabledChangedRevoker.revoke();
	_shortcutChangedRevoker.Revoke();

	_UpdateShortcut();
	_SetEnabledState();

	_isEnabledChangedRevoker = IsEnabledChanged(auto_revoke, { this, &ShortcutControl::_IsEnabledChanged });

	_shortcutChangedRevoker = AppSettings::Get().ShortcutChanged(
		auto_revoke, std::bind_front(&ShortcutControl::_AppSettings_OnShortcutChanged, this));
}

fire_and_forget ShortcutControl::EditButton_Click(IInspectable const&, RoutedEventArgs const&) {
	if (ContentDialogHelper::IsAnyDialogOpen()) {
		co_return;
	}

	if (!_shortcutDialog) {
		// 惰性初始化
		_shortcutDialog = ContentDialog();
		_shortcutDialogContent = make_self<ShortcutDialogContent>();

		// 设置 Language 属性帮助 XAML 选择合适的字体
		_shortcutDialog.Language(Language());
		_shortcutDialog.Title(box_value(_title));
		_shortcutDialog.Content(*_shortcutDialogContent);
		LocalizationService& ls = LocalizationService::Get();
		_shortcutDialog.PrimaryButtonText(ls.GetLocalizedString(L"ShortcutDialog_Save"));
		_shortcutDialog.CloseButtonText(ls.GetLocalizedString(L"ShortcutDialog_Cancel"));
		_shortcutDialog.DefaultButton(ContentDialogButton::Primary);
		// 在 Closing 事件中设置热键而不是等待 ShowAsync 返回
		// 这两个时间点有一定间隔，用户在这段时间内的按键不应处理
		_shortcutDialog.Closing({ this, &ShortcutControl::_ShortcutDialog_Closing });
	}

	_shortcutDialog.XamlRoot(XamlRoot());
	_shortcutDialog.RequestedTheme(ActualTheme());

	_that = this;
	// 防止钩子冲突
	ShortcutService::Get().StopKeyboardHook();
	_keyboardHook.reset(SetWindowsHookEx(WH_KEYBOARD_LL, _LowLevelKeyboardProc, NULL, 0));
	if (!_keyboardHook) {
		Logger::Get().Win32Error("SetWindowsHookEx 失败");
		ShortcutService::Get().StartKeyboardHook();
		co_return;
	}
	_previewShortcut = _shortcut;
	
	ShortcutError error = _isError ? ShortcutHelper::CheckShortcut(_previewShortcut) : ShortcutError::NoError;
	_shortcutDialogContent->Keys(ToKeys(_previewShortcut, error != ShortcutError::NoError));
	_shortcutDialogContent->Error(error);
	_shortcutDialog.IsPrimaryButtonEnabled(error == ShortcutError::NoError);
	
	_pressedKeys.Clear();

	co_await ContentDialogHelper::ShowAsync(_shortcutDialog);
}

void ShortcutControl::Action(ShortcutAction value) {
	if (_action == value) {
		return;
	}

	_action = value;
	RaisePropertyChanged(L"Action");

	_UpdateShortcut();
}

void ShortcutControl::Title(hstring value) {
	if (_title == value) {
		return;
	}

	_title = std::move(value);
	RaisePropertyChanged(L"Title");

	if (_shortcutDialog) {
		_shortcutDialog.Title(box_value(_title));
	}
}

void ShortcutControl::_IsEnabledChanged(IInspectable const&, DependencyPropertyChangedEventArgs const&) {
	_SetEnabledState();
}

void ShortcutControl::_SetEnabledState() {
	VisualStateManager::GoToState(*this, IsEnabled() ? L"Normal" : L"Disabled", true);
}

void ShortcutControl::_ShortcutDialog_Closing(ContentDialog const&, ContentDialogClosingEventArgs const& args) {
	_keyboardHook.reset();
	ShortcutService::Get().StartKeyboardHook();

	if (args.Result() == ContentDialogResult::Primary) {
		AppSettings::Get().SetShortcut(Action(), _previewShortcut);
	}
}

LRESULT ShortcutControl::_LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
	if (nCode != HC_ACTION || !_that) {
		return CallNextHookEx(NULL, nCode, wParam, lParam);
	}

	const DWORD code = ((KBDLLHOOKSTRUCT*)lParam)->vkCode;
	if (code <= 0 || code >= 255) {
		return CallNextHookEx(NULL, nCode, wParam, lParam);
	}

	// 只有位于前台时才监听按键
	if (GetForegroundWindow() != App::Get().MainWindow().Handle()) {
		return CallNextHookEx(NULL, nCode, wParam, lParam);
	}

	bool isKeyDown = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;

	switch (code) {
	case VK_LWIN:
	case VK_RWIN:
		_that->_pressedKeys.win = isKeyDown;
		break;
	case VK_CONTROL:
	case VK_LCONTROL:
	case VK_RCONTROL:
		_that->_pressedKeys.ctrl = isKeyDown;
		break;
	case VK_SHIFT:
	case VK_LSHIFT:
	case VK_RSHIFT:
		_that->_pressedKeys.shift = isKeyDown;
		break;
	case VK_MENU:
	case VK_LMENU:
	case VK_RMENU:
		_that->_pressedKeys.alt = isKeyDown;
		break;
	default:
	{
		if (code == VK_TAB) {
			// 如果没有按下修饰键或者只按下 Shift，那么此 Tab 用于移动焦点，应把它交给系统
			// 处理，否则将它计入快捷键。一旦计入快捷键，对应的释放消息也不能交给系统，因此
			// 应检查 _pressedKeys.code。
			if (!_that->_pressedKeys.win && !_that->_pressedKeys.ctrl &&
				!_that->_pressedKeys.alt && _that->_pressedKeys.code != VK_TAB) {
				return CallNextHookEx(NULL, nCode, wParam, lParam);
			}
		} else if (code == VK_RETURN) {
			// 焦点在对话框按钮上时按下 Enter 键应触发该按钮，因此交给系统处理
			if (get_class_name(FocusManager::GetFocusedElement(_that->XamlRoot())) == name_of<Button>()) {
				return CallNextHookEx(NULL, nCode, wParam, lParam);
			}
		}

		if (ShortcutHelper::IsValidKeyCode((uint8_t)code)) {
			if (isKeyDown) {
				if (_that->_pressedKeys.code == (uint8_t)code) {
					// 忽略按住某个键触发的自动重复击键
					return -1;
				} else {
					_that->_pressedKeys.code = (uint8_t)code;
				}
			} else {
				_that->_pressedKeys.code = 0;
			}
		} else {
			// 不支持的键位还给系统
			return CallNextHookEx(NULL, nCode, wParam, lParam);
		}
		
		break;
	}
	}

	if (isKeyDown) {
		Shortcut& previewShortcut = _that->_previewShortcut;

		previewShortcut = _that->_pressedKeys;

		ShortcutError error = ShortcutError::NoError;
		bool isPrimaryButtonEnabled = false;
		if (previewShortcut == _that->_shortcut && !_that->_isError) {
			isPrimaryButtonEnabled = true;
		} else {
			UINT modCount = 0;
			if (previewShortcut.code == 0) {
				if (previewShortcut.win) {
					++modCount;
				}
				if (previewShortcut.alt) {
					++modCount;
				}
				if (modCount <= 1 && previewShortcut.ctrl) {
					++modCount;
				}
				if (modCount <= 1 && previewShortcut.shift) {
					++modCount;
				}
			}

			if (modCount == 1) {
				// 只按下一个修饰键时不显示错误
				isPrimaryButtonEnabled = false;
			} else {
				error = ShortcutHelper::CheckShortcut(previewShortcut);
				isPrimaryButtonEnabled = error == ShortcutError::NoError;
			}
		}

		_that->_shortcutDialogContent->Keys(ToKeys(previewShortcut, error != ShortcutError::NoError));
		_that->_shortcutDialogContent->Error(error);
		_that->_shortcutDialog.IsPrimaryButtonEnabled(isPrimaryButtonEnabled);
	}

	return -1;
}

void ShortcutControl::_AppSettings_OnShortcutChanged(ShortcutAction action) {
	if (action == Action()) {
		_UpdateShortcut();
	}
}

void ShortcutControl::_UpdateShortcut() {
	const Shortcut& shortcut = AppSettings::Get().GetShortcut(_action);

	_shortcut = shortcut;
	// 此时 ShortcutService 中的回调已执行
	_isError = ShortcutService::Get().IsError(_action);

	if (DependencyObject itemsControl = GetTemplateChild(L"KeysControl")) {
		itemsControl.try_as<ItemsControl>()
			.ItemsSource(ToKeys(_shortcut, _isError));
	}
}

}
