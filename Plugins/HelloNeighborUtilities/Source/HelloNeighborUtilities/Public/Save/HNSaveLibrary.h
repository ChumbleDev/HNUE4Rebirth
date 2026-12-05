#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Save/HNSaveTypes.h"
#include "HNSaveLibrary.generated.h"

class UHNSaveGameSubsystem;
class UHNSaveWorldSubsystem;

/**
 * Shortcuts so any Blueprint (GameMode, Actor, Widget, Object with a world context) can use the save system
 * with a single node, without caring about which GameInstance or GameMode the project uses.
 */
UCLASS()
class HELLONEIGHBORUTILITIES_API UHNSaveLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "Get HN Save Game Subsystem"))
	static UHNSaveGameSubsystem* GetHNSaveGameSubsystem(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "Get HN Save World Subsystem"))
	static UHNSaveWorldSubsystem* GetHNSaveWorldSubsystem(const UObject* WorldContextObject);

	/** User save (sf_N). Slot < 0 picks the next free slot. Use HNSaveGameWithParams for names and tags. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNSaveGame(const UObject* WorldContextObject, int32 Slot = -1);

	/** User save with a custom name prefix and tags (see FHNSaveParams). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNSaveGameWithParams(const UObject* WorldContextObject, const FHNSaveParams& SaveParams);

	/** Deletes saves. Include Protected = false keeps saves with a protected tag. Returns the number deleted. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static int32 HNClearSaves(const UObject* WorldContextObject, bool bIncludeProtected);

	/** Autosave into the current rotating slot. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNAutosave(const UObject* WorldContextObject, const FHNSaveParams& SaveParams);

	/** Load a save by name ("autosave1", "sf_4"): opens its level and restores its objects. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNLoadSave(const UObject* WorldContextObject, const FString& SaveName);

	/** Reload the active save (the one last loaded or written this session). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNLoadActiveSave(const UObject* WorldContextObject);

	/** Load the newest save. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HNContinueLatestSave(const UObject* WorldContextObject);

	/** The newest save (what Continue Latest Save would load). bFound is false when no save exists. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Get Latest Save"))
	static FHNSlotData HNGetLatestSave(const UObject* WorldContextObject, bool& bFound, bool bIncludeAutosaves = true);

	/** Finds a save by name ("sf_4", "HNRSave_0"...). bFound is false when it does not exist. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Get Save by Name"))
	static FHNSlotData HNGetSaveByName(const UObject* WorldContextObject, const FString& SaveName, bool& bFound);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Get All Saves"))
	static TArray<FHNSlotData> HNGetAllSaves(const UObject* WorldContextObject, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Get Saves with Tag"))
	static TArray<FHNSlotData> HNGetSavesWithTag(const UObject* WorldContextObject, FName Tag, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Get Latest Save with Tag"))
	static FHNSlotData HNGetLatestSaveWithTag(const UObject* WorldContextObject, FName Tag, bool& bFound, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Has Any Saves"))
	static bool HNHasAnySaves(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Delete Save"))
	static void HNDeleteSave(const UObject* WorldContextObject, const FString& SaveName);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject", DisplayName = "HN Rename Save"))
	static bool HNRenameSave(const UObject* WorldContextObject, const FString& SaveName, const FString& NewName);

	/** Call before starting a new game so old saves are not applied to the first level. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static void HNStartNewGame(const UObject* WorldContextObject);
};
