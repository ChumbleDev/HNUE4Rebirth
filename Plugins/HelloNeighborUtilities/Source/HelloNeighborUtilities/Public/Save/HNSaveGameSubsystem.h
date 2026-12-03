#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/HNSaveTypes.h"
#include "HNSaveGameSubsystem.generated.h"

class UHNJson;
class FJsonObject;

/**
 * Save files, slots and settings. Lives on whatever GameInstance the project uses
 * (no custom GameInstance required). Replaces USaveSystem + the save parts of the old GameInstance.
 *
 * Blueprint: "Get HN Save Game Subsystem" (or use UHNSaveLibrary).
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
	TArray<FHNSlotData> GetAllSaves(bool bIncludeAutoSave, bool bSort = true, bool bCheckExists = true) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	int32 GetSaveCount() const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	int32 GetMaxSaves() const;

	/** SaveName: "autosave1", "sf_4". */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FHNSlotData GetInfoSaveFile(const FString& SaveName) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool DoesSaveExist(const FString& SaveName) const;

	/** The save slot that is applied to levels as they start (empty = none). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FHNSlotData GetActiveSlot() const { return ActiveSlot; }

	/**
	 * The newest save (what Continue Latest Save would load). bFound is false when there are no saves;
	 * the returned slot is then empty.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	FHNSlotData GetLatestSave(bool& bFound, bool bIncludeAutosaves = true) const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	bool HasActiveSave() const { return ActiveSlot.IsValidSlot(); }

	/**
	 * File name for a user save. Prefix blank = "sf_". Slot < 0 picks the next free number for that prefix.
	 * Example: ("HNRSave", -1) -> "HNRSave_3".
	 */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	FString MakeUserSaveFileName(const FString& Prefix, int32 Slot = -1) const;

	/** All saves that carry the given tag. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	TArray<FHNSlotData> GetSavesWithTag(FName Tag, bool bIncludeAutosaves = true) const;

	/** True if any of the save's tags is listed in Project Settings > Protected Save Tags. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	static bool IsSaveProtected(const FHNSlotData& Slot);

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
	UHNJson* GetGameParams() const { return GameParams; }

	/** Plugin-internal bookkeeping (slot list, current slot). Saved as os.sav. Safe to add your own fields. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Save")
	UHNJson* GetOtherSettings() const { return OtherSettings; }

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save")
	void SaveSettingsGame();

	// ---- Debug --------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Save", meta = (DevelopmentOnly))
	bool DecryptSaveAsString(const FString& SaveName, FString& JsonString) const;

	// ---- Events -------------------------------------------------------------------------------------------

	UPROPERTY(BlueprintAssignable, Category = "Hello Neighbor|Save")
	FHNOnSaveGame OnSaveGame;

	// ---- Native API used by UHNSaveWorldSubsystem (and available to C++ users) ----------------------------

	/** Encrypts and writes a save file. Updates slot bookkeeping and makes it the active slot. */
	bool WriteSave(EHNSaveType Type, const FString& FileName, const TSharedPtr<FJsonObject>& Json);

	/** Decrypts and parses a save file. */
	bool ReadSave(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson) const;

	/** Reads the active slot, or the newest save if none is active. */
	bool ReadActiveOrLatestSave(TSharedPtr<FJsonObject>& OutJson) const;

	static FString GetSavePath(const FString& SaveName);

	// Disk-level helpers. They need no GameInstance, so the editor toolbar can use them outside PIE.
	static TArray<FString> FindSaveFileNames();
	static bool DecryptSaveFile(const FString& SaveName, FString& OutJsonString);
	static bool ReadSaveFile(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson);
	static FHNSlotData ReadSlotDataFromDisk(const FString& SaveName, bool& bOutReadable);
	/** Deletes save files on disk. gp.sav / os.sav are never touched. Unreadable files are only deleted when bIncludeProtected. */
	static int32 ClearSavesOnDisk(bool bIncludeProtected, int32* OutKept = nullptr, int32* OutUnreadable = nullptr);

private:
	void LoadSlotIndex();
	bool ReadSettingsFile(const FString& FileName, UHNJson* Target) const;
	void WriteSettingsFile(const FString& FileName, UHNJson* Source) const;
	bool BuildSlotData(const FString& FileName, bool bAutosave, FHNSlotData& OutData) const;
	static FHNSlotData SlotDataFromJson(const FJsonObject& Json, const FString& FileName, bool bAutosave);
	static void FillAesKey(ANSICHAR (&OutKey)[33]);
	void SaveSettingsInternal();

	UPROPERTY()
	UHNJson* GameParams = nullptr;

	UPROPERTY()
	UHNJson* OtherSettings = nullptr;

	UPROPERTY()
	FHNSlotData ActiveSlot;

	/** FileName -> data */
	UPROPERTY()
	TMap<FString, FHNSlotData> AutosavesData;

	UPROPERTY()
	TMap<FString, FHNSlotData> UsersavesData;

	int32 CurrentAutosaveSlot = 0;

	FTimerHandle AutosaveRotationTimer;
};
