#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Save/SaveTypes.h"
#include "HNSaveWorldSubsystem.generated.h"

class UHNSaveGameSubsystem;
class USaveableComponent;
class UJsonData;
class FJsonObject;

/** One thing that takes part in a save (actor with the interface/component, or a registered object). */
struct FSaveTarget
{
	UObject* Object = nullptr;
	AActor* Actor = nullptr;
	USaveableComponent* Component = nullptr;
	/** True when Object is a component (implementing Saveable) of some actor, not an actor itself. */
	bool bIsComponent = false;
	FString Key;
};

/**
 * Per-level save/load. Replaces the old GameMode + RecoveryData pair: it finds every saveable
 * (actors with ISaveable or USaveableComponent, plus registered objects) and writes/restores them.
 * Works with any GameMode, because nothing here depends on one.
 */
UCLASS(DisplayName = "HN Save World Subsystem")
class HELLONEIGHBORUTILITIES_API UHNSaveWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Writes a user save (sf_N). Slot < 0 picks the next free slot. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool SaveGame(int32 Slot = -1);

	/** Writes the current rotating autosave slot (autosaveN). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool SaveLevel(const FSaveGameParams& SaveParams);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool SaveWithParams(ESaveType Type, const FSaveGameParams& SaveParams);

	/**
	 * Applies the active save (or newest save) to this level. Runs automatically one tick after the level starts
	 * when a save is active (see LoadSlotFile / ContinueLatestSave). Call it yourself if you need other timing.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool LoadLevelObjects();

	/** If false, saves still happen but level objects are not written (e.g. during a tutorial or cutscene). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void SetSavingEnabled(bool bEnabled) { bSavingEnabled = bEnabled; }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool IsSavingEnabled() const { return bSavingEnabled; }

	/** True once a save has been applied to this level. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool IsLevelLoaded() const { return bLevelLoaded; }

	/** Key of the current level inside a save file. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FString GetLevelKey() const;

	/**
	 * Lets a non-actor object (game instance, manager, widget model...) take part in saves.
	 * The object must implement Saveable. Key must be unique and stable between sessions.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool RegisterSaveableObject(UObject* Object, const FString& Key);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void UnregisterSaveableObject(UObject* Object);

	// ---- Reading save data ------------------------------------------------------------------------------

	/**
	 * The Json Data an object was saved with, read from a save file (SaveName blank = the active, else newest save).
	 * Works any time, not only inside On Load. bFound is false if the object is not in that save.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	UJsonData* GetSavedObjectData(UObject* Object, const FString& SaveName, bool& bFound);

	/**
	 * Same, by key (the key is the object's path, or the key given to Register Saveable Object), for objects that
	 * do not exist right now. LevelName blank = this level.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	UJsonData* GetSavedObjectDataByKey(const FString& Key, const FString& LevelName, const FString& SaveName, bool& bFound);

	/** The Json Data that was handed to this object by the last load (what On Load received). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	UJsonData* GetLoadedObjectData(UObject* Object, bool& bFound);

	/**
	 * Builds the Json Data the object would be saved with right now (runs On Pre Save and On Save, writes no file).
	 * Useful to inspect or copy an object's state.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	UJsonData* CaptureObjectData(UObject* Object, bool& bFound);

	/** Fired after a save was applied (or found to have no data for this level). */
	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FLevelLoadedEvent OnLevelLoaded;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	UHNSaveGameSubsystem* GetSaveGameSubsystem() const;

	/**
	 * Applies the active save to this level without reopening it. If the level is still starting up, the normal
	 * start-of-level load picks it up, so it is never applied twice.
	 */
	void ApplyActiveSaveInPlace();

private:
	void AutoLoadOnLevelStart();
	bool MakeTargetFor(UObject* Object, FSaveTarget& OutTarget) const;
	void GatherTargets(TArray<FSaveTarget>& OutTargets) const;
	bool TrySpawnMissing(const FString& Key, const TSharedPtr<FJsonObject>& ObjectJson, FSaveTarget& OutTarget);

	bool bSavingEnabled = true;
	bool bLevelLoaded = false;
	bool bAutoLoadHandled = false;

	TMap<FString, TWeakObjectPtr<UObject>> RegisteredObjects;

	/** Key -> data handed out by the last load. */
	UPROPERTY()
	TMap<FString, UJsonData*> LoadedData;
};
