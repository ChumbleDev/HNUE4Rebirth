#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HNUtilitiesSettings.generated.h"

/**
 * Project Settings > Plugins > Hello Neighbor Utilities.
 * Everything the save system used to read from a custom GameInstance lives here instead,
 * so any GameInstance / GameMode can use the plugin without subclassing anything.
 */
UCLASS(Config = Game, DefaultConfig, DisplayName = "Hello Neighbor Utilities")
class HELLONEIGHBORUTILITIES_API UHNUtilitiesSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UHNUtilitiesSettings();

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UHNUtilitiesSettings* Get() { return GetDefault<UHNUtilitiesSettings>(); }

	/** Key used to encrypt save slots (AES-256, uses the first 32 bytes). CHANGE THIS for your project. */
	UPROPERTY(Config, EditAnywhere, Category = "Save System")
	FString EncryptionKey;

	/** Written to the "Version" field of every save. Use it to detect saves from older builds. */
	UPROPERTY(Config, EditAnywhere, Category = "Save System")
	int32 SaveVersion;

	/** Every n seconds the autosave slot moves to the next one (autosave0, autosave1, ...). */
	UPROPERTY(Config, EditAnywhere, Category = "Save System", meta = (ClampMin = "1.0"))
	float AutosaveSlotRotationSeconds;

	/** How many rotating autosave slots exist. */
	UPROPERTY(Config, EditAnywhere, Category = "Save System", meta = (ClampMin = "1", ClampMax = "16"))
	int32 AutosaveSlotCount;

	/** Upper bound reported by GetMaxSaves(). */
	UPROPERTY(Config, EditAnywhere, Category = "Save System", meta = (ClampMin = "1"))
	int32 MaxUserSaves;

	/**
	 * If true, every level start loads the newest save (original Hello Neighbor behaviour).
	 * If false (default), a save is only applied after LoadSlotFile / ContinueLatestSave was requested,
	 * so "New Game" is not overwritten by an old save.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Save System")
	bool bAutoLoadLatestSaveOnLevelStart;

	/**
	 * Saves carrying ANY of these tags are kept by the editor's "Clear Saves" button (and ClearSaves(false)).
	 * "Clear All Saves" ignores this list. Autosaves automatically have the tag "Autosave".
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Save System|Tags")
	TArray<FName> ProtectedSaveTags;

	/** Log verbose save/load information. */
	UPROPERTY(Config, EditAnywhere, Category = "Save System")
	bool bVerboseLogging;
};
