#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/SaveTypes.h"
#include "HNSaveGameSubsystem.generated.h"

class UJsonData;
class FJsonObject;

/**
 * Save files, slots and settings. Lives on whatever GameInstance the project uses
 * (no custom GameInstance required). Replaces USaveSystem + the save parts of the old GameInstance.
 *
 * Blueprint: "Get Game Instance Subsystem" (class HN Save Game Subsystem), or use UHNSaveLibrary.
 */
UCLASS(DisplayName = "HN Save Game Subsystem")
class HELLONEIGHBORUTILITIES_API UHNSaveGameSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---- Slot queries -------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetAllSaves(bool bIncludeAutoSave, bool bSort = true, bool bCheckExists = true) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	int32 GetSaveCount() const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	int32 GetMaxSaves() const;

	/** SaveName: "autosave1", "sf_4". */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FSaveSlotData GetInfoSaveFile(const FString& SaveName) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool DoesSaveExist(const FString& SaveName) const;

	/** The save slot that is applied to levels as they start (empty = none). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FSaveSlotData GetActiveSlot() const { return ActiveSlot; }

	/**
	 * The newest save (what Continue Latest Save would load). bFound is false when there are no saves;
	 * the returned slot is then empty.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetLatestSave(bool& bFound, bool bIncludeAutosaves = true) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool HasActiveSave() const { return ActiveSlot.IsValidSlot(); }

	/**
	 * Finds a save by name. Tolerant: "sf_4", "SF_4", "sf_4.sav" all work. If the name is unknown the slot list is
	 * refreshed from disk once. bFound is false (and the slot empty) when there is no such readable save.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetSaveByName(const FString& SaveName, bool& bFound);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool HasAnySaves() const;

	/**
	 * The whole contents of a save as Json Data (Version, StartMap, Tags, DateTime, Maps...). SaveName blank = the
	 * active, else newest save. bFound is false if it cannot be read.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	UJsonData* GetSaveData(const FString& SaveName, bool& bFound);

	/** Every user save (sf_N / custom names), newest first. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetUserSaves() const;

	/** Every autosave, newest first. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetAutosaves() const;

	/** Saves made in a level. LevelName can be the full path ("/Game/Maps/Demolevel") or just "Demolevel". Newest first. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetSavesByLevel(const FString& LevelName, bool bIncludeAutosaves = true) const;

	/** Saves that have at least one of the tags. Newest first. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetSavesWithAnyTag(const TArray<FName>& Tags, bool bIncludeAutosaves = true) const;

	/** Saves that have every one of the tags. Newest first. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetSavesWithAllTags(const TArray<FName>& Tags, bool bIncludeAutosaves = true) const;

	/** The newest save carrying Tag. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetLatestSaveWithTag(FName Tag, bool& bFound, bool bIncludeAutosaves = true) const;

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetLatestUserSave(bool& bFound) const;

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetLatestAutosave(bool& bFound) const;

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FSaveSlotData GetOldestSave(bool& bFound, bool bIncludeAutosaves = true) const;

	/**
	 * File name for a user save. Prefix blank = "sf_". Slot < 0 picks the next free number for that prefix.
	 * Example: ("HNRSave", -1) -> "HNRSave_3".
	 */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FString MakeUserSaveFileName(const FString& Prefix, int32 Slot = -1) const;

	/** All saves that carry the given tag. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FSaveSlotData> GetSavesWithTag(FName Tag, bool bIncludeAutosaves = true) const;

	/** True if any of the save's tags is listed in Project Settings > Protected Save Tags. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	static bool IsSaveProtected(const FSaveSlotData& Slot);

	// ---- Actions ------------------------------------------------------------------------------------------

	/** Makes this save active and opens its level. The level's saveables are restored when it starts. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool LoadSlotFile(const FString& FileName);

	/** Loads the active save again (the one last loaded or written this session). False if there is none. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool LoadActiveSave();

	/** Same as LoadSlotFile, using the newest save. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool ContinueLatestSave();

	/** Loads the newest save that carries Tag. False if there is none. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool ContinueLatestSaveWithTag(FName Tag, bool bIncludeAutosaves = true);

	/**
	 * Renames a user save file (the name is its file name, e.g. "sf_3" -> "Chapter1_Start").
	 * Fails for autosaves, reserved names (autosave*, gp, os) and names already in use.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool RenameSave(const FString& SaveName, const FString& NewName);

	/** Replaces the tags stored in an existing save (autosaves always keep their "Autosave" tag). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool SetSaveTags(const FString& SaveName, const TArray<FName>& Tags);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool AddSaveTag(const FString& SaveName, FName Tag);

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	bool RemoveSaveTag(const FString& SaveName, FName Tag);

	/** Forget the active save (call this for "New Game"). Files stay on disk. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void ClearActiveSave();

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void DeleteSave(const FString& SaveName);

	/**
	 * Deletes saves. bIncludeProtected = false keeps saves with a protected tag (what the toolbar's "Clear Saves" does),
	 * true deletes everything ("Clear All Saves"). Returns how many files were deleted.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	int32 ClearSaves(bool bIncludeProtected);

	/** Deletes the file of the current rotating autosave slot. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void ClearCurrentAutosaveSlot();

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	int32 GetCurrentAutosaveSlot() const { return CurrentAutosaveSlot; }

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void SetCurrentAutosaveSlot(int32 NewSlot);

	/** Moves to the next autosave slot (also done by the timer). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void AdvanceAutosaveSlot();

	// ---- Settings files (gp.sav / os.sav) -----------------------------------------------------------------

	/** Free-form project data that is not tied to a save slot (options, unlocks...). Saved as gp.sav. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	UJsonData* GetGameParams() const { return GameParams; }

	/** Plugin-internal bookkeeping (slot list, current slot). Saved as os.sav. Safe to add your own fields. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	UJsonData* GetOtherSettings() const { return OtherSettings; }

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void SaveSettingsGame();

	// ---- Debug --------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (DevelopmentOnly))
	bool DecryptSaveAsString(const FString& SaveName, FString& JsonString) const;

	// ---- Events -------------------------------------------------------------------------------------------

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FSaveGameEvent OnSaveGame;

	// ---- Native API used by UHNSaveWorldSubsystem (and available to C++ users) ----------------------------

	/** Encrypts and writes a save file. Updates slot bookkeeping and makes it the active slot. */
	bool WriteSave(ESaveType Type, const FString& FileName, const TSharedPtr<FJsonObject>& Json);

	/** Decrypts and parses a save file. */
	bool ReadSave(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson) const;

	/** Reads the active slot, or the newest save if none is active. */
	bool ReadActiveOrLatestSave(TSharedPtr<FJsonObject>& OutJson) const;

	static FString GetSavePath(const FString& SaveName);

	// Disk-level helpers. They need no GameInstance, so the editor toolbar can use them outside PIE.
	static TArray<FString> FindSaveFileNames();
	static bool DecryptSaveFile(const FString& SaveName, FString& OutJsonString);
	static bool ReadSaveFile(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson);
	static FSaveSlotData ReadSlotDataFromDisk(const FString& SaveName, bool& bOutReadable);
	/** Deletes save files on disk. gp.sav / os.sav are never touched. Unreadable files are only deleted when bIncludeProtected. */
	static int32 ClearSavesOnDisk(bool bIncludeProtected, int32* OutKept = nullptr, int32* OutUnreadable = nullptr);

private:
	const FSaveSlotData* FindSlot(const FString& NormalizedName) const;
	void LoadSlotIndex();
	bool ReadSettingsFile(const FString& FileName, UJsonData* Target) const;
	void WriteSettingsFile(const FString& FileName, UJsonData* Source) const;
	bool BuildSlotData(const FString& FileName, bool bAutosave, FSaveSlotData& OutData) const;
	static FSaveSlotData SlotDataFromJson(const FJsonObject& Json, const FString& FileName, bool bAutosave);
	static void FillAesKey(ANSICHAR (&OutKey)[33]);
	void SaveSettingsInternal();

	UPROPERTY()
	UJsonData* GameParams = nullptr;

	UPROPERTY()
	UJsonData* OtherSettings = nullptr;

	UPROPERTY()
	FSaveSlotData ActiveSlot;

	/** FileName -> data */
	UPROPERTY()
	TMap<FString, FSaveSlotData> AutosavesData;

	UPROPERTY()
	TMap<FString, FSaveSlotData> UsersavesData;

	int32 CurrentAutosaveSlot = 0;

	FTimerHandle AutosaveRotationTimer;
};
