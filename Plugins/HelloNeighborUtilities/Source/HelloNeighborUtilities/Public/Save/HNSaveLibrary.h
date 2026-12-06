#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Save/SaveTypes.h"
#include "HNSaveLibrary.generated.h"

class UHNSaveGameSubsystem;
class UHNSaveWorldSubsystem;
class UJsonData;

/**
 * Shortcuts so any Blueprint (GameMode, Actor, Widget, Object with a world context) can use the save system
 * with a single node, without caring about which GameInstance or GameMode the project uses.
 */
UCLASS()
class HELLONEIGHBORUTILITIES_API UHNSaveLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** User save (sf_N). Slot < 0 picks the next free slot. Use SaveGameWithParams for names and tags. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool SaveGame(const UObject* WorldContextObject, int32 Slot = -1);

	/** User save with a custom name prefix and tags (see FSaveGameParams). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool SaveGameWithParams(const UObject* WorldContextObject, const FSaveGameParams& SaveParams);

	/** Deletes saves. Include Protected = false keeps saves with a protected tag. Returns the number deleted. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static int32 ClearSaves(const UObject* WorldContextObject, bool bIncludeProtected);

	/** Autosave into the current rotating slot. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool Autosave(const UObject* WorldContextObject, const FSaveGameParams& SaveParams);

	/** Load a save by name ("autosave1", "sf_4"): opens its level and restores its objects. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool LoadSave(const UObject* WorldContextObject, const FString& SaveName);

	/** Reload the active save (the one last loaded or written this session). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool LoadActiveSave(const UObject* WorldContextObject);

	/** Load the newest save. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool ContinueLatestSave(const UObject* WorldContextObject);

	/** The newest save (what Continue Latest Save would load). bFound is false when no save exists. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static FSaveSlotData GetLatestSave(const UObject* WorldContextObject, bool& bFound, bool bIncludeAutosaves = true);

	/** Finds a save by name ("sf_4", "HNRSave_0"...). bFound is false when it does not exist. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static FSaveSlotData GetSaveByName(const UObject* WorldContextObject, const FString& SaveName, bool& bFound);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static TArray<FSaveSlotData> GetAllSaves(const UObject* WorldContextObject, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static TArray<FSaveSlotData> GetSavesWithTag(const UObject* WorldContextObject, FName Tag, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static FSaveSlotData GetLatestSaveWithTag(const UObject* WorldContextObject, FName Tag, bool& bFound, bool bIncludeAutosaves = true);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool HasAnySaves(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static void DeleteSave(const UObject* WorldContextObject, const FString& SaveName);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static bool RenameSave(const UObject* WorldContextObject, const FString& SaveName, const FString& NewName);

	/** The Json Data an object was saved with (SaveName blank = active/newest save). Works any time, not only in On Load. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static UJsonData* GetSavedObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound, const FString& SaveName = "");

	/** The Json Data the object received in its last On Load. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static UJsonData* GetLoadedObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound);

	/** The Json Data the object would be saved with right now (no file is written). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static UJsonData* CaptureObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound);

	/** The whole contents of a save as Json Data (SaveName blank = active/newest save). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static UJsonData* GetSaveData(const UObject* WorldContextObject, bool& bFound, const FString& SaveName = "");

	/** Call before starting a new game so old saves are not applied to the first level. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (WorldContext = "WorldContextObject"))
	static void StartNewGame(const UObject* WorldContextObject);
};
