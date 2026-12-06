#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ObjectExtensionRegistry.generated.h"

class UObjectExtension;
class UWorld;

/** Keeps extensions alive and finds them by owner. One rooted instance for the whole process. */
UCLASS()
class UObjectExtensionRegistry : public UObject
{
	GENERATED_BODY()

public:
	static UObjectExtensionRegistry* Get();

	void Add(UObject* Owner, UObjectExtension* Extension);
	void Remove(UObjectExtension* Extension);
	void GetFor(const UObject* Owner, TArray<UObjectExtension*>& Out) const;

private:
	void Prune();
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	/** Strong references: an extension lives until it ends. */
	UPROPERTY()
	TArray<UObjectExtension*> Strong;

	TMap<TWeakObjectPtr<UObject>, TArray<TWeakObjectPtr<UObjectExtension>>> ByOwner;
};
