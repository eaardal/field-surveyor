#pragma once

#include "CoreMinimal.h"

#include <string>

// Between Unreal's strings and the core's UTF-8 std::string.
namespace FSText
{
	inline std::string ToStd(const FString& Text)
	{
		return std::string(TCHAR_TO_UTF8(*Text));
	}

	inline FString From(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}
}
