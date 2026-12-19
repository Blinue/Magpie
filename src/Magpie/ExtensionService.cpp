#include "pch.h"
#include "ExtensionService.h"
#include "AppFolderManager.h"
#include "AppSettings.h"
#include "ExtensionHelper.h"
#include "ImageEncoderFactory.h"
#include "JsonHelper.h"
#include "LocalizationService.h"
#include "Logger.h"
#include "StrHelper.h"
#include "Win32Helper.h"
#include <bcp47mrm.h>

namespace Magpie {

using ExtEntryFn = void(MagpieHostApi*, MagpieExtContext);

static bool IsNullOrEmptyString(const char* str) noexcept {
	return !str || str[0] == '\0';
}

std::string ExtensionService::_languageTag;

void ExtensionService::Initialize() noexcept {
	_languageTag = StrHelper::UTF16ToUTF8(LocalizationService::Get().GetLanguage());

	SmallVectorImpl<ExtensionSetting>& extSettings = AppSettings::Get().ExtensionSettings();
	uint32_t extCount = (uint32_t)extSettings.size();

	for (uint32_t i = 0; i < extCount; ++i) {
		const auto& [extId, isEnabled] = extSettings[i];

		assert(ExtensionHelper::IsValidId(extId));
		assert(!_extDatas.contains(extId));

		std::wstring indexPath = StrHelper::Concat(
			AppFolderManager::Get().GetWorkingDir().native(),
			L"\\", AppFolderManager::Get().GetExtDir(),
			L"\\", StrHelper::UTF8ToUTF16(extId),
			L"\\magpie-ext.json"
		);
		std::string indexJson;
		if (!Win32Helper::ReadTextFile(indexPath.c_str(), indexJson) || indexJson.empty()) {
			Logger::Get().Error("读取 magpie-ext.json 失败");
			continue;
		}

		rapidjson::Document doc;
		doc.ParseInsitu(indexJson.data());

		if (doc.HasParseError()) {
			Logger::Get().Error(fmt::format("解析 json 失败\n\t错误码: {}", (int)doc.GetParseError()));
			continue;
		}

		if (!doc.IsObject()) {
			Logger::Get().Error("根元素不是对象");
			continue;
		}

		_LoadExtension(
			extId,
			const_cast<const rapidjson::Document&>(doc).GetObj(),
			i,
			isEnabled
		);
	}
}

void ExtensionService::Uninitialize() noexcept {
	if (_extDatas.empty()) {
		return;
	}

	SmallVector<std::pair<uint32_t, wil::unique_hmodule>> hDlls;
	hDlls.reserve(_extDatas.size());
	for (auto& pair : _extDatas) {
		hDlls.emplace_back(pair.second.loadNo, std::move(pair.second.hDll));
	}

	// 按 loadNo 从小到大排序，这样会倒序卸载
	std::sort(hDlls.begin(), hDlls.end(), [](const auto& l, const auto& r) {
		return l.first < r.first;
	});
}

bool ExtensionService::AddExtension(
	std::string_view extId,
	const rapidjson::GenericObject<true, rapidjson::Value>& indexRootObj
) noexcept {
	if (_extDatas.contains(extId)) {
		return false;
	}

	SmallVectorImpl<ExtensionSetting>& extSettings = AppSettings::Get().ExtensionSettings();

	uint32_t extIdx = (uint32_t)extSettings.size();
	_LoadExtension(extId, indexRootObj, extIdx, true);

	extSettings.push_back(ExtensionSetting{
		.extId = std::string(extId),
		.isEnabled = true
	});

	AppSettings::Get().SaveAsync();

	Logger::Get().Info(StrHelper::Concat("已添加插件 ", extId));

	ExtensionAdded.Invoke(extIdx);
	return true;
}

const Extension* ExtensionService::GetExtension(std::string_view extId) const noexcept {
	auto it = _extDatas.find(extId);
	if (it == _extDatas.end()) {
		return nullptr;
	}

	return &it->second;
}

bool ExtensionService::SetExtensionEnabled(std::string_view extId, bool enabled) noexcept {
	auto it = _extDatas.find(extId);
	if (it == _extDatas.end()) {
		return false;
	}

	bool& isEnabled = AppSettings::Get().ExtensionSettings()[it->second.idx].isEnabled;

	if (isEnabled != enabled) {
		_SetExtensionEnabledImpl(*it, enabled);

		isEnabled = enabled;
		AppSettings::Get().SaveAsync();
	}

	return true;
}

static void CleanProfileAfterExtensionRemoved(Profile& profile, std::string_view extId) noexcept {
	std::string extPrefix = StrHelper::Concat(extId, "/");

	if (profile.screenshotEncoderId.starts_with(extPrefix)) {
		profile.screenshotEncoderId = "*/png";
	}

	for (auto it = profile.screenshotEncoderParams.begin(); it != profile.screenshotEncoderParams.end();) {
		if (it->first.starts_with(extPrefix)) {
			it = profile.screenshotEncoderParams.erase(it);
		} else {
			++it;
		}
	}
}

bool ExtensionService::RemoveExtension(std::string_view extId) noexcept {
	auto it = _extDatas.find(extId);
	if (it == _extDatas.end()) {
		return false;
	}

	SmallVectorImpl<ExtensionSetting>& extSettings = AppSettings::Get().ExtensionSettings();
	if (extSettings[it->second.idx].isEnabled) {
		_SetExtensionEnabledImpl(*it, false);
	}

	// 更新索引
	uint32_t idxToRemove = it->second.idx;
	for (auto& pair : _extDatas) {
		if (pair.second.idx > idxToRemove) {
			--pair.second.idx;
		}
	}

	_extDatas.erase(it);

	extSettings.erase(extSettings.begin() + idxToRemove);
	AppSettings::Get().SaveAsync();

	// 删除插件文件
	std::wstring extDir = StrHelper::Concat(
		AppFolderManager::Get().GetWorkingDir().native(),
		L"\\", AppFolderManager::Get().GetExtDir(),
		L"\\", StrHelper::UTF8ToUTF16(extId)
	);
	HRESULT hr = wil::RemoveDirectoryRecursiveNoThrow(extDir.c_str());
	if (FAILED(hr)) {
		Logger::Get().ComError(StrHelper::Concat(
			"删除文件夹 ", StrHelper::UTF16ToUTF8(extDir), " 失败"), hr);
	}

	Logger::Get().Info(StrHelper::Concat("已删除插件 ", extId));

	// 清理配置文件
	CleanProfileAfterExtensionRemoved(AppSettings::Get().DefaultProfile(), extId);
	for (Profile& profile : AppSettings::Get().Profiles()) {
		CleanProfileAfterExtensionRemoved(profile, extId);
	}

	ExtensionRemoved.Invoke(idxToRemove);
	return true;
}

void ExtensionService::_SetExtensionEnabledImpl(_ExtContextData& contextData, bool enabled) noexcept {
	if (enabled) {
		if (contextData.second.hasDll) {
			_LoadExtensionDll(contextData);
		}
	} else {
		for (const std::string& id : contextData.second.imageEncoderFullIds) {
			if (!ImageEncoderFactory::Get().UnregisterImageEncoder(id)) {
				Logger::Get().Error(StrHelper::Concat("取消注册图像编码器 ", id, " 失败"));
			}
		}

		contextData.second.imageEncoderFullIds.clear();
		contextData.second.effectFullIds.clear();
		contextData.second.hDll.reset();
	}
}

static void GetLocalizedString(
	const rapidjson::GenericObject<true, rapidjson::Value>& obj,
	const char* name,
	std::string& value
) noexcept {
	auto it = obj.FindMember(name);
	if (it == obj.MemberEnd()) {
		return;
	}

	if (it->value.IsString()) {
		value.assign(it->value.GetString(), it->value.GetStringLength());
		return;
	} if (!it->value.IsObject()) {
		return;
	}

	// 双空结尾
	std::wstring languageList;
	{
		std::wstring_view curLanguage(LocalizationService::Get().GetLanguage());
		if (curLanguage == L"en-us") {
			// sv 后缀很重要，隐式构造的 string_view 是空字符串
			languageList = StrHelper::Concat(curLanguage, L"\0"sv);
		} else {
			languageList = StrHelper::Concat(curLanguage, L"\0en-us\0"sv);
		}
	}
	
	// 初始设为负值，因此如果没有匹配会使用第一个
	double bestScore = -1.0;
	std::string_view bestCandidate;
	for (const auto& member : it->value.GetObj()) {
		if (!member.value.IsString() || member.value.GetStringLength() == 0) {
			continue;
		}

		std::wstring langTag = StrHelper::UTF8ToUTF16(
			std::string_view(member.name.GetString(), member.name.GetStringLength()));

		double score = 0.0;
		HRESULT hr = GetDistanceOfClosestLanguageInList(langTag.c_str(), languageList.data(), 0, &score);
		if (FAILED(hr)) {
			if (hr != HRESULT_FROM_WIN32(ERROR_NO_MATCH)) {
				Logger::Get().ComError("GetDistanceOfClosestLanguageInList 失败", hr);
			}
		}

		if (score > bestScore) {
			bestScore = score;
			bestCandidate = { member.value.GetString(), member.value.GetStringLength() };

			if (IsApprox(score, 1.0)) {
				break;
			}
		}
	}

	if (!bestCandidate.empty()) {
		value = bestCandidate;
	}
}

void ExtensionService::_LoadExtension(
	std::string_view extId,
	const rapidjson::GenericObject<true, rapidjson::Value>& indexRootObj,
	uint32_t idx,
	bool enabled
) noexcept {
	assert(ExtensionHelper::IsValidId(extId));
	assert(!_extDatas.contains(extId));

	_ExtContextData& contextData = *_extDatas.emplace(extId, _ExtensionData{}).first;
	contextData.second.idx = idx;

	GetLocalizedString(indexRootObj, "name", contextData.second.name);
	// 未提供名字时显示 ID
	if (contextData.second.name.empty()) {
		contextData.second.name = StrHelper::Concat("{", extId, "}");
	}

	GetLocalizedString(indexRootObj, "description", contextData.second.description);

	wil::zstring_view versionStr;
	JsonHelper::ReadString(indexRootObj, "version", versionStr);
	if (!versionStr.empty()) {
		if (!contextData.second.version.Parse(versionStr)) {
			Logger::Get().Error(StrHelper::Concat("解析版本号字符串 \"", versionStr, "\" 失败"));
		}
	}

	GetLocalizedString(indexRootObj, "author", contextData.second.author);

	wil::zstring_view homePage;
	JsonHelper::ReadString(indexRootObj, "home_page", homePage);
	
	try {
		winrt::Uri uri(winrt::to_hstring(homePage));
		winrt::hstring scheme = uri.SchemeName();
		// 由于 HyperlinkButton 的限制，只支持 http 和 https 协议，这两个协议完全足够了
		if (scheme == L"http" || scheme == L"https") {
			contextData.second.homePage = std::move(uri);
		} else {
			Logger::Get().Error(StrHelper::Concat("不支持 ", StrHelper::UTF16ToUTF8(scheme), " 协议"));
		}
	} catch (const winrt::hresult_error& e) {
		Logger::Get().ComError(StrHelper::Concat("解析 URI \"", homePage, "\" 失败"), e.code());
	}

	JsonHelper::ReadBool(indexRootObj, "has_dll", contextData.second.hasDll);

	if (enabled) {
		_SetExtensionEnabledImpl(contextData, true);
	}
}

void ExtensionService::_LoadExtensionDll(_ExtContextData& contextData) noexcept {
	assert(contextData.second.hasDll);

	contextData.second.loadNo = _nextLoadNo++;

	std::wstring extIdUtf16 = StrHelper::UTF8ToUTF16(contextData.first);
	// 使用绝对路径以避免歧义
	std::wstring dllPath = StrHelper::Concat(
		AppFolderManager::Get().GetWorkingDir().native(),
		L"\\", AppFolderManager::Get().GetExtDir(),
		L"\\", extIdUtf16,
		L"\\", extIdUtf16, L".dll"
	);

	// LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 可以加载同一个文件夹中的依赖 dll
	contextData.second.hDll.reset(LoadLibraryEx(dllPath.c_str(), NULL,
		LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
	if (!contextData.second.hDll) {
		Logger::Get().Win32Error(StrHelper::Concat("加载 ", contextData.first, ".dll 失败"));
		contextData.second.hasError = true;
		return;
	}

	ExtEntryFn* extEntry = (ExtEntryFn*)GetProcAddress(
		contextData.second.hDll.get(), STRINGIFY(MAGPIE_EXT_ENTRY));
	if (!extEntry) {
		Logger::Get().Error(StrHelper::Concat("插件 ", contextData.first, " 中未找到入口函数"));
		contextData.second.hasError = true;
		return;
	}

	MagpieHostApi hostApi = {
		.apiVersion = MAGPIE_EXT_API_VERSION,
		.log = &ExtensionService::_HostApiLog,
		.getLanguage = &ExtensionService::_HotApiGetLanguage,
		.registerExtension = &ExtensionService::_HostApiRegisterExtension
	};
	extEntry(&hostApi, &contextData);

	if (contextData.second.hasError) {
		Logger::Get().Error(StrHelper::Concat("插件 ", contextData.first, " 注册失败"));
	}
}

HRESULT ExtensionService::_HostApiLog(
	MagpieExtContext context,
	MagpieLogSourceLocation sourceLocation,
	MagpieLogLevel level,
	const char* message
) {
	if (!context) {
		return E_INVALIDARG;
	}
	_ExtContextData* contextData = (_ExtContextData*)context;

	size_t msgLen = message ? StrHelper::StrLen(message) : 0;
	if (msgLen == 0 || level < MagpieLogLevelInfo || level > MagpieLogLevelError) {
		return E_INVALIDARG;
	}

	if (sourceLocation.fileName == nullptr || sourceLocation.fileName[0] == '\0') {
		sourceLocation.fileName = "未知";
	}

	if (sourceLocation.funcName == nullptr || sourceLocation.funcName[0] == '\0') {
		sourceLocation.funcName = "未知";
	}

	std::string logMsg = StrHelper::Concat(
		"[", contextData->first, "]", std::string_view(message, msgLen));
	SourceLocation sl(sourceLocation.line, sourceLocation.fileName, sourceLocation.funcName);

	if (level == MagpieLogLevelInfo) {
		Logger::Get().Info(logMsg, sl);
	} else if (level == MagpieLogLevelWarn) {
		Logger::Get().Warn(logMsg, sl);
	} else {
		Logger::Get().Error(logMsg, sl);
	}

	return S_OK;
}

HRESULT ExtensionService::_HotApiGetLanguage(MagpieExtContext context, const char** language) noexcept {
	if (!context || !language) {
		return E_INVALIDARG;
	}

	*language = _languageTag.c_str();
	return S_OK;
}

HRESULT ExtensionService::_HostApiRegisterExtension(
	MagpieExtContext context,
	const MagpieExtensionDesc* desc,
	uint32_t /*apiVersion*/
) {
	if (!context) {
		return E_INVALIDARG;
	}
	auto& [extId, extData] = *(_ExtContextData*)context;

	if (desc->imageEncoderDescs) {
		for (uint32_t i = 0; i < desc->imageEncoderCount; ++i) {
			const MagpieImageEncoderDesc& encoderDesc = desc->imageEncoderDescs[i];

			if (!ExtensionHelper::IsValidId(encoderDesc.id) ||
				IsNullOrEmptyString(encoderDesc.name) ||
				IsNullOrEmptyString(encoderDesc.fileExtension) ||
				!encoderDesc.encode
			) {
				extData.hasError = true;
				return E_INVALIDARG;
			}

			if (encoderDesc.optionDescs) {
				for (uint32_t j = 0; j < encoderDesc.optionCount; ++j) {
					const MagpieImageEncoderOptionDesc& optionDesc = encoderDesc.optionDescs[j];

					if (!ExtensionHelper::IsValidId(optionDesc.id) ||
						IsNullOrEmptyString(optionDesc.name) ||
						optionDesc.type < MagpieOptionTypeBool ||
						optionDesc.type > MagpieOptionTypeSelection
					) {
						extData.hasError = true;
						return E_INVALIDARG;
					}

					switch (optionDesc.type) {
					case MagpieOptionTypeInt:
					{
						const MagpieIntOptionDesc& intOption = optionDesc.intOption;
						if (intOption.defaultValue < intOption.minValue ||
							intOption.defaultValue > intOption.maxValue ||
							intOption.step == 0
						) {
							extData.hasError = true;
							return E_INVALIDARG;
						}
						break;
					}
					case MagpieOptionTypeFloat:
					{
						const MagpieFloatOptionDesc& floatOption = optionDesc.floatOption;
						if (floatOption.defaultValue < floatOption.minValue ||
							floatOption.defaultValue > floatOption.maxValue ||
							floatOption.step < FLOAT_EPSILON<float>
						) {
							extData.hasError = true;
							return E_INVALIDARG;
						}
						break;
					}
					case MagpieOptionTypeSelection:
					{
						const MagpieSelectionOptionDesc& selectionOption = optionDesc.selectionOption;
						if (selectionOption.defaultValue >= selectionOption.itemCount) {
							extData.hasError = true;
							return E_INVALIDARG;
						}
						break;
					}
					default:
						break;
					}
				}
			}
		}
	}

	if (desc->imageEncoderDescs) {
		for (uint32_t i = 0; i < desc->imageEncoderCount; ++i) {
			const MagpieImageEncoderDesc& apiEncoderDesc = desc->imageEncoderDescs[i];

			ImageEncoderMetadata metadata = {
				.name = apiEncoderDesc.name,
				.fileExtension = apiEncoderDesc.fileExtension,
				.description = apiEncoderDesc.description ? apiEncoderDesc.description : ""
			};

			if (apiEncoderDesc.optionDescs) {
				metadata.optionDescs.resize(apiEncoderDesc.optionCount);
				for (uint32_t j = 0; j < apiEncoderDesc.optionCount; ++j) {
					const MagpieImageEncoderOptionDesc& apiOptionDesc = apiEncoderDesc.optionDescs[j];
					ImageEncoderOptionDesc& optionDesc = metadata.optionDescs[j];

					optionDesc.id = apiOptionDesc.id;
					optionDesc.name = apiOptionDesc.name;
					optionDesc.description = apiOptionDesc.description ? apiOptionDesc.description : "";

					switch (apiOptionDesc.type) {
					case MagpieOptionTypeBool:
						optionDesc.valueDesc = BoolOptionDesc{
							.defaultValue = apiOptionDesc.boolOption.defaultValue != 0
						};
						break;
					case MagpieOptionTypeInt:
						optionDesc.valueDesc = IntOptionDesc{
							.defaultValue = apiOptionDesc.intOption.defaultValue,
							.minValue = apiOptionDesc.intOption.minValue,
							.maxValue = apiOptionDesc.intOption.maxValue,
							.step = apiOptionDesc.intOption.step,
						};
						break;
					case MagpieOptionTypeFloat:
						optionDesc.valueDesc = FloatOptionDesc{
							.defaultValue = apiOptionDesc.floatOption.defaultValue,
							.minValue = apiOptionDesc.floatOption.minValue,
							.maxValue = apiOptionDesc.floatOption.maxValue,
							.step = apiOptionDesc.floatOption.step,
						};
						break;
					case MagpieOptionTypeString:
						optionDesc.valueDesc = StringOptionDesc{
							.defaultValue = apiOptionDesc.stringOption.defaultValue
						};
						break;
					default:
					{
						assert(apiOptionDesc.type == MagpieOptionTypeSelection);
						const MagpieSelectionOptionDesc& selectionOption = apiOptionDesc.selectionOption;

						SelectionOptionDesc valueDesc = {
							.defaultValue = selectionOption.defaultValue
						};

						if (selectionOption.items) {
							valueDesc.items.resize(selectionOption.itemCount);
							for (uint32_t k = 0; k < selectionOption.itemCount; ++k) {
								valueDesc.items[k] = selectionOption.items[k];
							}
						}
						
						optionDesc.valueDesc = std::move(valueDesc);
						break;
					}
					}
				}
			}

			const std::string& imageEncoderId = extData.imageEncoderFullIds.emplace_back(
				StrHelper::Concat(extId, "/", apiEncoderDesc.id));
			
			ImageEncoderFactory::Get().RegisterImageEncoder(
				imageEncoderId,
				std::move(metadata),
				[encode(apiEncoderDesc.encode)](
					const phmap::flat_hash_map<std::string, OptionValue>& optionValues,
					wil::zstring_view fileName,
					SizeU imageSize,
					std::span<const uint8_t> pixelData,
					uint32_t rowPitch,
					winrt::AdvancedColorKind colorKind
				) {
					SmallVector<MagpieOptionValue> extOptionValues;
					extOptionValues.reserve(optionValues.size());

					for (const auto& pair : optionValues) {
						MagpieOptionValue optionValue = {
							.id = pair.first.c_str()
						};

						switch (pair.second.index()) {
						case 0:
							optionValue.boolValue = (uint8_t)std::get<0>(pair.second);
							break;
						case 1:
							optionValue.intValue = std::get<1>(pair.second);
							break;
						case 2:
							optionValue.floatValue = std::get<2>(pair.second);
							break;
						case 3:
							optionValue.stringValue = std::get<3>(pair.second).c_str();
							break;
						default:
							optionValue.selectionValue = std::get<4>(pair.second);
							break;
						}

						extOptionValues.push_back(std::move(optionValue));
					}

					MagpieColorKind apiColorKind;
					if (colorKind == winrt::AdvancedColorKind::StandardDynamicRange) {
						apiColorKind = MagpieColorKindSDR;
					} else if (colorKind == winrt::AdvancedColorKind::WideColorGamut) {
						apiColorKind = MagpieColorKindWCG;
					} else {
						apiColorKind = MagpieColorKindHDR;
					}

					return encode(
						extOptionValues.data(),
						(uint32_t)extOptionValues.size(),
						fileName.c_str(),
						imageSize.width,
						imageSize.height,
						pixelData.data(),
						pixelData.size(),
						rowPitch,
						apiColorKind
					);
				}
			);
		}
	}

	return S_OK;
}

}
