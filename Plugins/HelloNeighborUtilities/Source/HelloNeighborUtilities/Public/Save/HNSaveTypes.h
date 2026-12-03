#pragma once

#include "CoreMinimal.h"
#include "HNSaveTypes.generated.h"

/** Who requested the save. Decides the file name (autosaveN / sf_N). */
UENUM(BlueprintType)
enum class EHNSaveType : uint8
{
	Auto UMETA(DisplayName = "Autosave"),
	User UMETA(DisplayName = "User Save")
};

/** What happens to an object when a save is loaded and the object does not match the save. */
UENUM(BlueprintType)
enum class EHNSaveLifecycle : uint8
{
	/**
	 * Placed or spawned at runtime and fully owned by the save: it is re-spawned if it is
	 * in the save but missing, and destroyed if it exists but is not in the save.
	 */
	Dynamic,
	/** Never spawned or destroyed by the save system, only its state is restored (player, neighbor...). */
	Persistent
};

/** Summary of one save file (what a "Load Game" menu needs). */
USTRUCT(BlueprintType)
struct HELLONEIGHBORUTILITIES_API FHNSlotData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	int32 Version = 0;

	/** File name without extension, e.g. "autosave1" or "sf_4". */
	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	FString FileName;

	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	FString LevelName;

	/** dd.mm.yyyy */
	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	FString Date;

	/** HH:MM:SS */
	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	FString Time;

	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bAutosave = false;

	/** Tags this save was written with. Autosaves always carry the "Autosave" tag. */
	UPROPERTY(BlueprintReadWrite, Category = "Hello Neighbor|Save")
	TArray<FName> Tags;

	bool HasTag(FName Tag) const { return Tags.Contains(Tag); }

	bool IsValidSlot() const { return !FileName.IsEmpty(); }

	/** Parses Date + Time. Returns FDateTime(0) when the strings are missing or malformed. */
	FDateTime GetDateTime() const
	{
		TArray<FString> DateParts;
		TArray<FString> TimeParts;
		Date.ParseIntoArray(DateParts, TEXT("."), true);
		Time.ParseIntoArray(TimeParts, TEXT(":"), true);

		if (DateParts.Num() < 3 || TimeParts.Num() < 3)
		{
			return FDateTime(0);
		}

		const int32 Day = FCString::Atoi(*DateParts[0]);
		const int32 Month = FCString::Atoi(*DateParts[1]);
		const int32 Year = FCString::Atoi(*DateParts[2]);
		const int32 Hour = FCString::Atoi(*TimeParts[0]);
		const int32 Minute = FCString::Atoi(*TimeParts[1]);
		const int32 Second = FCString::Atoi(*TimeParts[2]);

		if (!FDateTime::Validate(Year, Month, Day, Hour, Minute, Second, 0))
		{
			return FDateTime(0);
		}
		return FDateTime(Year, Month, Day, Hour, Minute, Second);
	}
};

/** Options for a save request. */
USTRUCT(BlueprintType)
struct HELLONEIGHBORUTILITIES_API FHNSaveParams
{
	GENERATED_BODY()

	/** Write the state of all saveable actors/objects. If false only the file header is refreshed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	bool bSaveObjects = true;

	/** User saves only: slot number (sf_N). -1 picks the next free slot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	int32 SelectedSlot = -1;

	/**
	 * User saves only: custom file name prefix, e.g. "HNRSave" gives HNRSave_0, HNRSave_1...
	 * Leave blank for the default "sf_" prefix (sf_0, sf_1...).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	FString SaveName;

	/** Tags stored in the save. Projects decide in Project Settings which tags Clear Saves must keep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hello Neighbor|Save")
	TArray<FName> Tags;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHNOnSaveGame, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHNOnLevelLoaded, bool, bLevelWasInSave);
