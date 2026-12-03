// (c) XenFFly

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IgorSavesUtils.generated.h"

UCLASS()
class IGORSAVES_API UIgorSavesUtils : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable)
	static bool SaveStringToFile(const FString& SaveDirectory, const FString& FileName, const FString& SaveString);

};
