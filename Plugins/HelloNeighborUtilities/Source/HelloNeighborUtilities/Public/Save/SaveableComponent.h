#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Save/SaveTypes.h"
#include "SaveableComponent.generated.h"

class UJsonData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSaveableSimpleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSaveableJsonEvent, UJsonData*, JsonObject);

/**
 * Drop this on any Actor to make it saveable without changing its parent class.
 * Bind the events in the Blueprint event graph to write/read your variables.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Saveable Component"))
class HELLONEIGHBORUTILITIES_API USaveableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USaveableComponent();

	/** Untick to temporarily exclude the owner from saves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bSaveEnabled = true;

	/** Store and restore the owner's world transform. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bSaveTransform = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	ESaveLifecycle Lifecycle = ESaveLifecycle::Dynamic;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FSaveableSimpleEvent OnPreSave;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FSaveableJsonEvent OnSave;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FSaveableJsonEvent OnLoad;

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FSaveableSimpleEvent OnPostLoad;

	/** True once a save was applied to the owner this session. */
	UPROPERTY(BlueprintReadOnly, Category = "Hello Neighbor|Save")
	bool bWasLoaded = false;
};
