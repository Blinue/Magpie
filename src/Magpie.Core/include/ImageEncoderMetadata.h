#pragma once
#include "SmallVector.h"
#include "OptionDesc.h"
#include <variant>

namespace Magpie {

struct ImageEncoderOptionDesc {
	std::string id;
	std::string name;
	std::string description;

	std::variant<
		BoolOptionDesc,
		IntOptionDesc,
		FloatOptionDesc,
		StringOptionDesc,
		SelectionOptionDesc
	> valueDesc;
};

struct ImageEncoderMetadata {
	// 必需
	std::string name;
	// 必需
	std::string fileExtension;
	std::string description;
	
	SmallVector<ImageEncoderOptionDesc, 0> optionDescs;
};

}
