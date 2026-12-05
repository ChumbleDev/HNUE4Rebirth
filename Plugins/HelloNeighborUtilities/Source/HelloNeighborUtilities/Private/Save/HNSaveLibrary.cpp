#include "Save/HNSaveLibrary.h"

#include "Core/HNLog.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Save/HNSaveGameSubsystem.h"
#include "Save/HNSaveWorldSubsystem.h"

namespace
{
	/** Finds the GameInstance from any context object (world-owned object, widget, the GameInstance itself...). */
	UGameInstance* ResolveGameInstance(const UObject* Context, FString& OutWhy)
	{
		if (!Context)
		{
			OutWhy = TEXT("the World Context Object is empty/None.");
			return nullptr;
		}
		if (const UGameInstance* Direct = Cast<UGameInstance>(Context))
		{
			return const_cast<UGameInstance*>(Direct);
		}
		if (UGameInstance* Outer = Context->GetTypedOuter<UGameInstance>())
		{
			return Outer;
		}
		const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
		if (World && World->GetGameInstance())
		{
			return World->GetGameInstance();
		}
		OutWhy = FString::Printf(TEXT("'%s' is not in a world and has no GameInstance (is it a CDO, or called before the world exists?)."), *GetNameSafe(Context));
		return nullptr;
	}
}

UHNSaveGameSubsystem* UHNSaveLibrary::GetHNSaveGameSubsystem(const UObject* WorldContextObject)
{
	FString Why;
	UGameInstance* GI = ResolveGameInstance(WorldContextObject, Why);
	if (!GI)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Save subsystem unavailable: %s"), *Why);
		return nullptr;
	}

	UHNSaveGameSubsystem* SaveSys = GI->GetSubsystem<UHNSaveGameSubsystem>();
	if (!SaveSys)
	{
		UE_LOG(LogHNUtilities, Warning,
		       TEXT("Save subsystem unavailable: GameInstance '%s' has no HN Save Game Subsystem yet. "
			       "If this runs from the GameInstance's Blueprint 'Event Init', that is too early (4.27 creates subsystems AFTER Event Init); "
			       "call it later, e.g. from GameMode/Level BeginPlay or a widget."), *GetNameSafe(GI));
	}
	return SaveSys;
}

UHNSaveWorldSubsystem* UHNSaveLibrary::GetHNSaveWorldSubsystem(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		if (const UGameInstance* GI = Cast<UGameInstance>(WorldContextObject))
		{
			World = GI->GetWorld();
		}
	}
	UHNSaveWorldSubsystem* WorldSys = World ? World->GetSubsystem<UHNSaveWorldSubsystem>() : nullptr;
	if (!WorldSys)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Save world subsystem unavailable for '%s' (no game world yet, or this is an editor/preview world)."), *GetNameSafe(WorldContextObject));
	}
	return WorldSys;
}

bool UHNSaveLibrary::HNSaveGame(const UObject* WorldContextObject, int32 Slot)
{
	UHNSaveWorldSubsystem* WorldSys = GetHNSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveGame(Slot);
}

bool UHNSaveLibrary::HNSaveGameWithParams(const UObject* WorldContextObject, const FHNSaveParams& SaveParams)
{
	UHNSaveWorldSubsystem* WorldSys = GetHNSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveWithParams(EHNSaveType::User, SaveParams);
}

int32 UHNSaveLibrary::HNClearSaves(const UObject* WorldContextObject, bool bIncludeProtected)
{
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->ClearSaves(bIncludeProtected) : 0;
}

bool UHNSaveLibrary::HNAutosave(const UObject* WorldContextObject, const FHNSaveParams& SaveParams)
{
	UHNSaveWorldSubsystem* WorldSys = GetHNSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveLevel(SaveParams);
}

bool UHNSaveLibrary::HNLoadSave(const UObject* WorldContextObject, const FString& SaveName)
{
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->LoadSlotFile(SaveName);
}

bool UHNSaveLibrary::HNLoadActiveSave(const UObject* WorldContextObject)
{
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->LoadActiveSave();
}

bool UHNSaveLibrary::HNContinueLatestSave(const UObject* WorldContextObject)
{
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->ContinueLatestSave();
}

FHNSlotData UHNSaveLibrary::HNGetLatestSave(const UObject* WorldContextObject, bool& bFound, bool bIncludeAutosaves)
{
	bFound = false;
	const UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetLatestSave(bFound, bIncludeAutosaves) : FHNSlotData();
}

FHNSlotData UHNSaveLibrary::HNGetSaveByName(const UObject* WorldContextObject, const FString& SaveName, bool& bFound)
{
	bFound = false;
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetSaveByName(SaveName, bFound) : FHNSlotData();
}

TArray<FHNSlotData> UHNSaveLibrary::HNGetAllSaves(const UObject* WorldContextObject, bool bIncludeAutosaves)
{
	const UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetAllSaves(bIncludeAutosaves, true, true) : TArray<FHNSlotData>();
}

TArray<FHNSlotData> UHNSaveLibrary::HNGetSavesWithTag(const UObject* WorldContextObject, FName Tag, bool bIncludeAutosaves)
{
	const UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetSavesWithTag(Tag, bIncludeAutosaves) : TArray<FHNSlotData>();
}

FHNSlotData UHNSaveLibrary::HNGetLatestSaveWithTag(const UObject* WorldContextObject, FName Tag, bool& bFound, bool bIncludeAutosaves)
{
	bFound = false;
	const UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetLatestSaveWithTag(Tag, bFound, bIncludeAutosaves) : FHNSlotData();
}

bool UHNSaveLibrary::HNHasAnySaves(const UObject* WorldContextObject)
{
	const UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->HasAnySaves();
}

void UHNSaveLibrary::HNDeleteSave(const UObject* WorldContextObject, const FString& SaveName)
{
	if (UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject))
	{
		SaveSys->DeleteSave(SaveName);
	}
}

bool UHNSaveLibrary::HNRenameSave(const UObject* WorldContextObject, const FString& SaveName, const FString& NewName)
{
	UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->RenameSave(SaveName, NewName);
}

void UHNSaveLibrary::HNStartNewGame(const UObject* WorldContextObject)
{
	if (UHNSaveGameSubsystem* SaveSys = GetHNSaveGameSubsystem(WorldContextObject))
	{
		SaveSys->ClearActiveSave();
	}
}
