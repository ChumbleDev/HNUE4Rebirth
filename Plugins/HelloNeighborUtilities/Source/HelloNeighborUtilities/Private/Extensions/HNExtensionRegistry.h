#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HNExtensionRegistry.generated.h"

class UHNObjectExtension;
class UWorld;

/** Keeps extensions alive and finds them by owner. One rooted instance for the whole process. */
UCLASS()
class UHNExtensionRegistry : public UObject
{
	GENERATED_BODY()

public:
	static UHNExtensionRegistry* Get();

	void Add(UObject* Owner, UHNObjectExtension* Extension);
	void Remove(UHNObjectExtension* Extension);
	void GetFor(const UObject* Owner, TArray<UHNObjectExtension*>& Out) const;

private:
	void Prune();
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	/** Strong references: an extension lives until it ends. */
	UPROPERTY()
	TArray<UHNObjectExtension*> Strong;

	TMap<TWeakObjectPtr<UObject>, TArray<TWeakObjectPtr<UHNObjectExtension>>> ByOwner;
};
