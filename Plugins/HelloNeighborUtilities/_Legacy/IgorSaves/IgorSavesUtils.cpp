// (c) XenFFly

#include "IgorSavesUtils.h"

bool UIgorSavesUtils::SaveStringToFile(const FString& SaveDirectory, const FString& FileName, const FString& SaveString)
{
	return FFileHelper::SaveStringToFile(SaveString, *(SaveDirectory / FileName));
}