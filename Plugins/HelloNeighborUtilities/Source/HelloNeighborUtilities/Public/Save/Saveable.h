#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Save/SaveTypes.h"
#include "Saveable.generated.h"

class UJsonData;

/**
 * Add this interface to ANY Actor (Blueprint or C++, any parent class) to make it part of the save system.
 * Actors can alternatively use USaveableComponent. Non-actor objects can register through
 * UHNSaveWorldSubsystem::RegisterSaveableObject.
 *
 * Every function is optional: an unimplemented one does nothing / uses the default.
 */
UINTERFACE(BlueprintType, Blueprintable, meta = (DisplayName = "Saveable"))
class HELLONEIGHBORUTILITIES_API USaveable : public UInterface
{
	GENERATED_BODY()
};

class HELLONEIGHBORUTILITIES_API ISaveable
{
	GENERATED_BODY()

public:
	/** Return true to be left out of saves right now (e.g. a cutscene prop). Default: saved. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	bool ShouldSkipSave();

	/** Spawn/destroy rules on load. Default: Dynamic. Return Persistent for player, neighbor, managers. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	ESaveLifecycle GetSaveLifecycle();

	/** Called right before the actor is written to a save. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void OnPreSave();

	/**
	 * Components only: return true to also save and restore the component's relative transform
	 * (only used when this interface is on a Scene Component). Default: false.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	bool ShouldSaveTransform();

	/** Write your variables into JsonObject. Transform is stored automatically. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void OnSave(UJsonData* JsonObject);

	/** Read your variables back from JsonObject. Transform is restored automatically. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void OnLoad(UJsonData* JsonObject);

	/** Like BeginPlay, but after a save has been applied to the level. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void OnPostLoad();
};
