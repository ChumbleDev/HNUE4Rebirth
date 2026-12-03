#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Save/HNSaveTypes.h"
#include "HNSaveable.generated.h"

class UHNJson;

/**
 * Add this interface to ANY Actor (Blueprint or C++, any parent class) to make it part of the save system.
 * Actors can alternatively use UHNSaveableComponent. Non-actor objects can register through
 * UHNSaveWorldSubsystem::RegisterSaveableObject.
 *
 * Every function is optional: an unimplemented one does nothing / uses the default.
 */
UINTERFACE(BlueprintType, Blueprintable, meta = (DisplayName = "HN Saveable"))
class HELLONEIGHBORUTILITIES_API UHNSaveable : public UInterface
{
	GENERATED_BODY()
};

class HELLONEIGHBORUTILITIES_API IHNSaveable
{
	GENERATED_BODY()

public:
	/** Return true to be left out of saves right now (e.g. a cutscene prop). Default: saved. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	bool HNSkipSave();

	/** Spawn/destroy rules on load. Default: Dynamic. Return Persistent for player, neighbor, managers. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	EHNSaveLifecycle HNGetLifecycle();

	/** Called right before the actor is written to a save. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void HNOnPreSave();

	/** Write your variables into JsonObject. Transform is stored automatically. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void HNOnSave(UHNJson* JsonObject);

	/** Read your variables back from JsonObject. Transform is restored automatically. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void HNOnLoad(UHNJson* JsonObject);

	/** Like BeginPlay, but after a save has been applied to the level. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hello Neighbor|Save")
	void HNOnPostLoad();
};
