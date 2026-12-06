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

static UHNSaveGameSubsystem* FindSaveGameSubsystem(const UObject* WorldContextObject)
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
		       TEXT("Save subsystem unavailable: GameInstance '%s' has no Save Game Subsystem yet. "
			       "If this runs from the GameInstance's Blueprint 'Event Init', that is too early (4.27 creates subsystems AFTER Event Init); "
			       "call it later, e.g. from GameMode/Level BeginPlay or a widget."), *GetNameSafe(GI));
	}
	return SaveSys;
}

static UHNSaveWorldSubsystem* FindSaveWorldSubsystem(const UObject* WorldContextObject)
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

bool UHNSaveLibrary::SaveGame(const UObject* WorldContextObject, int32 Slot)
{
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveGame(Slot);
}

bool UHNSaveLibrary::SaveGameWithParams(const UObject* WorldContextObject, const FSaveGameParams& SaveParams)
{
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveWithParams(ESaveType::User, SaveParams);
}

int32 UHNSaveLibrary::ClearSaves(const UObject* WorldContextObject, bool bIncludeProtected)
{
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->ClearSaves(bIncludeProtected) : 0;
}

bool UHNSaveLibrary::Autosave(const UObject* WorldContextObject, const FSaveGameParams& SaveParams)
{
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys && WorldSys->SaveLevel(SaveParams);
}

bool UHNSaveLibrary::LoadSave(const UObject* WorldContextObject, const FString& SaveName)
{
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->LoadSlotFile(SaveName);
}

bool UHNSaveLibrary::LoadActiveSave(const UObject* WorldContextObject)
{
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->LoadActiveSave();
}

bool UHNSaveLibrary::ContinueLatestSave(const UObject* WorldContextObject)
{
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->ContinueLatestSave();
}

FSaveSlotData UHNSaveLibrary::GetLatestSave(const UObject* WorldContextObject, bool& bFound, bool bIncludeAutosaves)
{
	bFound = false;
	const UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetLatestSave(bFound, bIncludeAutosaves) : FSaveSlotData();
}

FSaveSlotData UHNSaveLibrary::GetSaveByName(const UObject* WorldContextObject, const FString& SaveName, bool& bFound)
{
	bFound = false;
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetSaveByName(SaveName, bFound) : FSaveSlotData();
}

TArray<FSaveSlotData> UHNSaveLibrary::GetAllSaves(const UObject* WorldContextObject, bool bIncludeAutosaves)
{
	const UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetAllSaves(bIncludeAutosaves, true, true) : TArray<FSaveSlotData>();
}

TArray<FSaveSlotData> UHNSaveLibrary::GetSavesWithTag(const UObject* WorldContextObject, FName Tag, bool bIncludeAutosaves)
{
	const UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetSavesWithTag(Tag, bIncludeAutosaves) : TArray<FSaveSlotData>();
}

FSaveSlotData UHNSaveLibrary::GetLatestSaveWithTag(const UObject* WorldContextObject, FName Tag, bool& bFound, bool bIncludeAutosaves)
{
	bFound = false;
	const UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetLatestSaveWithTag(Tag, bFound, bIncludeAutosaves) : FSaveSlotData();
}

bool UHNSaveLibrary::HasAnySaves(const UObject* WorldContextObject)
{
	const UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->HasAnySaves();
}

void UHNSaveLibrary::DeleteSave(const UObject* WorldContextObject, const FString& SaveName)
{
	if (UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject))
	{
		SaveSys->DeleteSave(SaveName);
	}
}

bool UHNSaveLibrary::RenameSave(const UObject* WorldContextObject, const FString& SaveName, const FString& NewName)
{
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys && SaveSys->RenameSave(SaveName, NewName);
}

UJsonData* UHNSaveLibrary::GetSavedObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound, const FString& SaveName)
{
	bFound = false;
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys ? WorldSys->GetSavedObjectData(Object, SaveName, bFound) : nullptr;
}

UJsonData* UHNSaveLibrary::GetLoadedObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound)
{
	bFound = false;
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys ? WorldSys->GetLoadedObjectData(Object, bFound) : nullptr;
}

UJsonData* UHNSaveLibrary::CaptureObjectData(const UObject* WorldContextObject, UObject* Object, bool& bFound)
{
	bFound = false;
	UHNSaveWorldSubsystem* WorldSys = FindSaveWorldSubsystem(WorldContextObject);
	return WorldSys ? WorldSys->CaptureObjectData(Object, bFound) : nullptr;
}

UJsonData* UHNSaveLibrary::GetSaveData(const UObject* WorldContextObject, bool& bFound, const FString& SaveName)
{
	bFound = false;
	UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject);
	return SaveSys ? SaveSys->GetSaveData(SaveName, bFound) : nullptr;
}

void UHNSaveLibrary::StartNewGame(const UObject* WorldContextObject)
{
	if (UHNSaveGameSubsystem* SaveSys = FindSaveGameSubsystem(WorldContextObject))
	{
		SaveSys->ClearActiveSave();
	}
}
