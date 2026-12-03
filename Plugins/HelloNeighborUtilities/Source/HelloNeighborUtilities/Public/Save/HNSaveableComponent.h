#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Save/HNSaveTypes.h"
#include "HNSaveableComponent.generated.h"

class UHNJson;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHNSaveableSimpleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHNSaveableJsonEvent, UHNJson*, JsonObject);

/**
 * Drop this on any Actor to make it saveable without changing its parent class.
 * Bind the events in the Blueprint event graph to write/read your variables.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "HN Saveable Component"))
class HELLONEIGHBORUTILITIES_API UHNSaveableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHNSaveableComponent();

	/** Untick to temporarily exclude the owner from saves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bSaveEnabled = true;

	/** Store and restore the owner's world transform. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bSaveTransform = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	EHNSaveLifecycle Lifecycle = EHNSaveLifecycle::Dynamic;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FHNSaveableSimpleEvent OnPreSave;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FHNSaveableJsonEvent OnSave;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FHNSaveableJsonEvent OnLoad;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FHNSaveableSimpleEvent OnPostLoad;

	/** True once a save was applied to the owner this session. */
	UPROPERTY(BlueprintReadOnly, Category = "Hello Neighbor|Save")
	bool bWasLoaded = false;
};
