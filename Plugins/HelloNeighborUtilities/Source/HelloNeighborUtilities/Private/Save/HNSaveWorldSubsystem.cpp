#include "Save/HNSaveWorldSubsystem.h"

#include "Core/HNLog.h"
#include "Core/HNUtilitiesSettings.h"
#include "Json/HNJson.h"
#include "Save/HNSaveGameSubsystem.h"
#include "Save/HNSaveable.h"
#include "Save/HNSaveableComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Containers/Ticker.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	/** Removes "UEDPIE_<n>_" so keys are identical between PIE and packaged games. */
	FString StripPIEPrefix(FString Path)
	{
		const FString Marker = TEXT("UEDPIE_");
		int32 Pos = Path.Find(Marker, ESearchCase::CaseSensitive);
		while (Pos != INDEX_NONE)
		{
			int32 End = Pos + Marker.Len();
			while (End < Path.Len() && FChar::IsDigit(Path[End]))
			{
				++End;
			}
			if (End < Path.Len() && Path[End] == TEXT('_'))
			{
				++End;
			}
			Path.RemoveAt(Pos, End - Pos, false);
			Pos = Path.Find(Marker, ESearchCase::CaseSensitive);
		}
		return Path;
	}

	bool MakeActorTarget(AActor* Actor, FHNSaveTarget& Out)
	{
		if (!IsValid(Actor))
		{
			return false;
		}

		const bool bInterface = Actor->GetClass()->ImplementsInterface(UHNSaveable::StaticClass());
		UHNSaveableComponent* Component = Actor->FindComponentByClass<UHNSaveableComponent>();
		if (!bInterface && !Component)
		{
			return false;
		}

		Out.Object = Actor;
		Out.Actor = Actor;
		Out.Component = Component;
		Out.Key = StripPIEPrefix(Actor->GetPathName());
		return true;
	}

	bool HasInterface(const FHNSaveTarget& T)
	{
		return T.Object && T.Object->GetClass()->ImplementsInterface(UHNSaveable::StaticClass());
	}

	bool IsSkipped(const FHNSaveTarget& T)
	{
		if (T.Component && !T.Component->bSaveEnabled)
		{
			return true;
		}
		return HasInterface(T) && IHNSaveable::Execute_HNSkipSave(T.Object);
	}

	EHNSaveLifecycle GetLifecycle(const FHNSaveTarget& T)
	{
		if (!T.Actor)
		{
			return EHNSaveLifecycle::Persistent; // registered objects can't be spawned or destroyed
		}
		if (T.Component && T.Component->Lifecycle == EHNSaveLifecycle::Persistent)
		{
			return EHNSaveLifecycle::Persistent;
		}
		if (HasInterface(T) && IHNSaveable::Execute_HNGetLifecycle(T.Object) == EHNSaveLifecycle::Persistent)
		{
			return EHNSaveLifecycle::Persistent;
		}
		return EHNSaveLifecycle::Dynamic;
	}

	bool WantsTransform(const FHNSaveTarget& T)
	{
		return T.Actor && (!T.Component || T.Component->bSaveTransform);
	}

	void DispatchPreSave(const FHNSaveTarget& T)
	{
		if (HasInterface(T))
		{
			IHNSaveable::Execute_HNOnPreSave(T.Object);
		}
		if (T.Component)
		{
			T.Component->OnPreSave.Broadcast();
		}
	}

	void DispatchSave(const FHNSaveTarget& T, UHNJson* Json)
	{
		if (HasInterface(T))
		{
			IHNSaveable::Execute_HNOnSave(T.Object, Json);
		}
		if (T.Component)
		{
			T.Component->OnSave.Broadcast(Json);
		}
	}

	void DispatchLoad(const FHNSaveTarget& T, UHNJson* Json)
	{
		if (HasInterface(T))
		{
			IHNSaveable::Execute_HNOnLoad(T.Object, Json);
		}
		if (T.Component)
		{
			T.Component->bWasLoaded = true;
			T.Component->OnLoad.Broadcast(Json);
		}
	}

	void DispatchPostLoad(const FHNSaveTarget& T)
	{
		if (HasInterface(T))
		{
			IHNSaveable::Execute_HNOnPostLoad(T.Object);
		}
		if (T.Component)
		{
			T.Component->OnPostLoad.Broadcast();
		}
	}
}

// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

UHNSaveGameSubsystem* UHNSaveWorldSubsystem::GetSaveGameSubsystem() const
{
	const UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UHNSaveGameSubsystem>() : nullptr;
}

FString UHNSaveWorldSubsystem::GetLevelKey() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return FString();
	}
	const ULevel* Level = World->GetCurrentLevel();
	return StripPIEPrefix(Level ? Level->GetOutermost()->GetName() : World->GetOutermost()->GetName());
}

void UHNSaveWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// UWorldSubsystem has no OnWorldBeginPlay in 4.27: wait on the next tick(s) until the world has begun play.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &UHNSaveWorldSubsystem::AutoLoadOnLevelStart);
	}
}

void UHNSaveWorldSubsystem::ApplyActiveSaveInPlace()
{
	if (bAutoLoadHandled)
	{
		LoadLevelObjects();
		return;
	}

	// The level is still starting (e.g. called from a GameMode BeginPlay): wait until it has begun play so
	// every actor's BeginPlay has run, then apply. Uses the core ticker so it does not depend on world timers.
	UE_LOG(LogHNUtilities, Log, TEXT("Level is still starting, the save will be applied as soon as it has begun play."));
	TWeakObjectPtr<UHNSaveWorldSubsystem> WeakThis(this);
	FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float) -> bool
	{
		UHNSaveWorldSubsystem* Self = WeakThis.Get();
		if (!Self || Self->bAutoLoadHandled)
		{
			return false;
		}
		const UWorld* World = Self->GetWorld();
		if (!World)
		{
			return false;
		}
		if (!World->HasBegunPlay())
		{
			return true; // check again next frame
		}
		Self->bAutoLoadHandled = true;
		Self->LoadLevelObjects();
		return false;
	}));
}

void UHNSaveWorldSubsystem::AutoLoadOnLevelStart()
{
	if (bAutoLoadHandled)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!World->HasBegunPlay())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &UHNSaveWorldSubsystem::AutoLoadOnLevelStart);
		return;
	}
	bAutoLoadHandled = true;

	const UHNSaveGameSubsystem* SaveSys = GetSaveGameSubsystem();
	if (!SaveSys)
	{
		return;
	}

	if (SaveSys->HasActiveSave() || UHNUtilitiesSettings::Get()->bAutoLoadLatestSaveOnLevelStart)
	{
		LoadLevelObjects();
	}
}

// -------------------------------------------------------------------------------------------------------------
// Registration / gathering
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::RegisterSaveableObject(UObject* Object, const FString& Key)
{
	if (!IsValid(Object) || Key.IsEmpty())
	{
		return false;
	}
	if (!Object->GetClass()->ImplementsInterface(UHNSaveable::StaticClass()))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RegisterSaveableObject: %s does not implement HN Saveable"), *GetNameSafe(Object));
		return false;
	}
	RegisteredObjects.Add(TEXT("Object:") + Key, Object);
	return true;
}

void UHNSaveWorldSubsystem::UnregisterSaveableObject(UObject* Object)
{
	for (auto It = RegisteredObjects.CreateIterator(); It; ++It)
	{
		if (It.Value().Get() == Object)
		{
			It.RemoveCurrent();
		}
	}
}

void UHNSaveWorldSubsystem::GatherTargets(TArray<FHNSaveTarget>& OutTargets) const
{
	OutTargets.Reset();

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			FHNSaveTarget Target;
			if (MakeActorTarget(*It, Target))
			{
				OutTargets.Add(Target);
			}
		}
	}

	for (const TPair<FString, TWeakObjectPtr<UObject>>& Pair : RegisteredObjects)
	{
		if (UObject* Object = Pair.Value.Get())
		{
			FHNSaveTarget Target;
			Target.Object = Object;
			Target.Key = Pair.Key;
			OutTargets.Add(Target);
		}
	}
}

// -------------------------------------------------------------------------------------------------------------
// Save
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::SaveGame(int32 Slot)
{
	FHNSaveParams Params;
	Params.SelectedSlot = Slot;
	return SaveWithParams(EHNSaveType::User, Params);
}

bool UHNSaveWorldSubsystem::SaveLevel(const FHNSaveParams& SaveParams)
{
	return SaveWithParams(EHNSaveType::Auto, SaveParams);
}

bool UHNSaveWorldSubsystem::SaveWithParams(EHNSaveType Type, const FHNSaveParams& SaveParams)
{
	UHNSaveGameSubsystem* SaveSys = GetSaveGameSubsystem();
	if (!SaveSys)
	{
		return false;
	}

	const UHNUtilitiesSettings* Settings = UHNUtilitiesSettings::Get();
	const bool bSaveObjects = SaveParams.bSaveObjects && bSavingEnabled;

	const FString FileName = (Type == EHNSaveType::Auto)
		                         ? FString::Printf(TEXT("autosave%d"), SaveSys->GetCurrentAutosaveSlot())
		                         : SaveSys->MakeUserSaveFileName(SaveParams.SaveName, SaveParams.SelectedSlot);

	TArray<FName> Tags = SaveParams.Tags;
	if (Type == EHNSaveType::Auto)
	{
		Tags.AddUnique(FName(TEXT("Autosave")));
	}
	TArray<TSharedPtr<FJsonValue>> TagValues;
	for (const FName& Tag : Tags)
	{
		if (!Tag.IsNone())
		{
			TagValues.Add(MakeShared<FJsonValueString>(Tag.ToString()));
		}
	}

	// Start from the active/newest save so other levels' data is carried over.
	TSharedPtr<FJsonObject> Root;
	if (!SaveSys->ReadActiveOrLatestSave(Root) || !Root.IsValid())
	{
		Root = MakeShared<FJsonObject>();
	}

	const FString LevelKey = GetLevelKey();
	const FDateTime Now = FDateTime::Now();

	TSharedPtr<FJsonObject> DateTimeJson = MakeShared<FJsonObject>();
	DateTimeJson->SetStringField(TEXT("Date"), Now.ToString(TEXT("%d.%m.%Y")));
	DateTimeJson->SetStringField(TEXT("Time"), Now.ToString(TEXT("%H:%M:%S")));

	Root->SetNumberField(TEXT("Version"), Settings->SaveVersion);
	Root->SetObjectField(TEXT("DateTime"), DateTimeJson);
	Root->SetStringField(TEXT("StartMap"), LevelKey);
	Root->SetArrayField(TEXT("Tags"), TagValues);

	TSharedPtr<FJsonObject> MapsJson;
	{
		const TSharedPtr<FJsonObject>* Existing = nullptr;
		if (Root->TryGetObjectField(TEXT("Maps"), Existing) && Existing && Existing->IsValid())
		{
			MapsJson = *Existing;
		}
		else
		{
			MapsJson = MakeShared<FJsonObject>();
			Root->SetObjectField(TEXT("Maps"), MapsJson);
		}
	}

	TSharedPtr<FJsonObject> LevelJson;
	{
		const TSharedPtr<FJsonObject>* Existing = nullptr;
		if (!bSaveObjects && MapsJson->TryGetObjectField(LevelKey, Existing) && Existing && Existing->IsValid())
		{
			LevelJson = *Existing; // keep the previously saved state of this level
		}
		else
		{
			LevelJson = MakeShared<FJsonObject>();
			MapsJson->SetObjectField(LevelKey, LevelJson);
		}
	}

	if (bSaveObjects)
	{
		TSharedPtr<FJsonObject> ObjectsJson = MakeShared<FJsonObject>();
		LevelJson->SetObjectField(TEXT("Objects"), ObjectsJson);

		TArray<FHNSaveTarget> Targets;
		GatherTargets(Targets);

		for (const FHNSaveTarget& Target : Targets)
		{
			if (IsSkipped(Target))
			{
				continue;
			}

			DispatchPreSave(Target);

			UHNJson* Json = NewObject<UHNJson>(this);
			Json->JsonParsed = MakeShared<FJsonObject>();
			ObjectsJson->SetObjectField(Target.Key, Json->JsonParsed);

			Json->JsonParsed->SetNumberField(TEXT("Lifecycle"), static_cast<int32>(GetLifecycle(Target)));

			if (Target.Actor)
			{
				Json->JsonParsed->SetStringField(TEXT("Class"), FSoftClassPath(Target.Actor->GetClass()).ToString());
				Json->JsonParsed->SetStringField(TEXT("Name"), Target.Actor->GetName());
				if (WantsTransform(Target))
				{
					Json->SetValueAsTransform(TEXT("Transform"), Target.Actor->GetActorTransform());
				}
			}

			DispatchSave(Target, Json);
		}
	}

	return SaveSys->WriteSave(Type, FileName, Root);
}

// -------------------------------------------------------------------------------------------------------------
// Load
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::TrySpawnMissing(const FString& Key, const TSharedPtr<FJsonObject>& ObjectJson, FHNSaveTarget& OutTarget)
{
	UWorld* World = GetWorld();
	if (!World || Key.StartsWith(TEXT("Object:")))
	{
		return false;
	}

	int32 Lifecycle = 0;
	ObjectJson->TryGetNumberField(TEXT("Lifecycle"), Lifecycle);
	if (static_cast<EHNSaveLifecycle>(Lifecycle) == EHNSaveLifecycle::Persistent)
	{
		return false;
	}

	FString ClassPath;
	if (!ObjectJson->TryGetStringField(TEXT("Class"), ClassPath) || ClassPath.IsEmpty())
	{
		return false;
	}

	UClass* ActorClass = FSoftClassPath(ClassPath).TryLoadClass<AActor>();
	if (!ActorClass)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Could not load class '%s' to respawn '%s'"), *ClassPath, *Key);
		return false;
	}

	FTransform Transform = FTransform::Identity;
	{
		UHNJson* Wrapper = NewObject<UHNJson>(this);
		Wrapper->JsonParsed = ObjectJson;
		Wrapper->GetValueAsTransform(TEXT("Transform"), Transform);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Keep the original name so keys stay stable, unless something already uses it.
	FString Name;
	if (ObjectJson->TryGetStringField(TEXT("Name"), Name) && !Name.IsEmpty()
		&& !StaticFindObject(UObject::StaticClass(), World->PersistentLevel, *Name))
	{
		Params.Name = FName(*Name);
	}

	AActor* Spawned = World->SpawnActor<AActor>(ActorClass, Transform, Params);
	if (!Spawned)
	{
		return false;
	}

	if (!MakeActorTarget(Spawned, OutTarget))
	{
		Spawned->Destroy();
		UE_LOG(LogHNUtilities, Warning, TEXT("Respawned '%s' is not saveable, destroyed"), *ClassPath);
		return false;
	}

	OutTarget.Key = Key;
	return true;
}

bool UHNSaveWorldSubsystem::LoadLevelObjects()
{
	UWorld* World = GetWorld();
	UHNSaveGameSubsystem* SaveSys = GetSaveGameSubsystem();
	if (!World || !SaveSys)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("LoadLevelObjects: no world or save subsystem."));
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	if (!SaveSys->ReadActiveOrLatestSave(Root) || !Root.IsValid())
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("LoadLevelObjects: could not read the active/latest save (active: '%s'). Wrong Encryption Key, or the file is gone?"),
		       *SaveSys->GetActiveSlot().FileName);
		OnLevelLoaded.Broadcast(false);
		return false;
	}

	const TSharedPtr<FJsonObject>* MapsJson = nullptr;
	const TSharedPtr<FJsonObject>* LevelJson = nullptr;
	const TSharedPtr<FJsonObject>* ObjectsJson = nullptr;

	const bool bLevelInSave = Root->TryGetObjectField(TEXT("Maps"), MapsJson) && MapsJson
		&& (*MapsJson)->TryGetObjectField(GetLevelKey(), LevelJson) && LevelJson;
	const bool bHasObjects = bLevelInSave && (*LevelJson)->TryGetObjectField(TEXT("Objects"), ObjectsJson) && ObjectsJson;

	TArray<FHNSaveTarget> Targets;
	GatherTargets(Targets);

	int32 NumInSave = 0;
	int32 NumRestored = 0;
	int32 NumSpawned = 0;
	TArray<FString> MissedKeys;

	if (!bLevelInSave)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("LoadLevelObjects: save '%s' has no data for level '%s'. Nothing to restore."),
		       *SaveSys->GetActiveSlot().FileName, *GetLevelKey());
	}
	else if (!bHasObjects)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("LoadLevelObjects: save '%s' has level '%s' but no objects. Was it saved with Save Objects off?"),
		       *SaveSys->GetActiveSlot().FileName, *GetLevelKey());
	}

	if (bHasObjects)
	{
		TMap<FString, int32> IndexByKey;
		for (int32 i = 0; i < Targets.Num(); ++i)
		{
			IndexByKey.Add(Targets[i].Key, i);
		}

		TSet<FString> RestoredKeys;

		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ObjectsJson)->Values)
		{
			const TSharedPtr<FJsonObject> ObjectJson = Pair.Value.IsValid() ? Pair.Value->AsObject() : nullptr;
			if (!ObjectJson.IsValid())
			{
				continue;
			}
			++NumInSave;

			int32 Index = INDEX_NONE;
			if (const int32* Found = IndexByKey.Find(Pair.Key))
			{
				Index = *Found;
			}
			else
			{
				FHNSaveTarget Spawned;
				if (TrySpawnMissing(Pair.Key, ObjectJson, Spawned))
				{
					Index = Targets.Add(Spawned);
					IndexByKey.Add(Pair.Key, Index);
					++NumSpawned;
				}
			}

			if (Index == INDEX_NONE)
			{
				MissedKeys.Add(Pair.Key);
				continue;
			}
			++NumRestored;

			const FHNSaveTarget& Target = Targets[Index];
			RestoredKeys.Add(Pair.Key);

			UHNJson* Json = NewObject<UHNJson>(this);
			Json->JsonParsed = ObjectJson;

			if (WantsTransform(Target) && ObjectJson->HasField(TEXT("Transform")))
			{
				FTransform Transform;
				if (Json->GetValueAsTransform(TEXT("Transform"), Transform))
				{
					Target.Actor->SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
				}
			}

			DispatchLoad(Target, Json);
		}

		// Dynamic actors that exist now but were not part of the save were removed before it was made.
		for (const FHNSaveTarget& Target : Targets)
		{
			if (Target.Actor && !RestoredKeys.Contains(Target.Key)
				&& !IsSkipped(Target) && GetLifecycle(Target) == EHNSaveLifecycle::Dynamic)
			{
				Target.Actor->Destroy();
			}
		}
	}

	for (const FHNSaveTarget& Target : Targets)
	{
		if (IsValid(Target.Object) && !(Target.Actor && Target.Actor->IsPendingKill()))
		{
			DispatchPostLoad(Target);
		}
	}

	UE_LOG(LogHNUtilities, Log, TEXT("LoadLevelObjects: save '%s', level '%s': %d object(s) in save, %d restored (%d respawned), %d saveable object(s) found in the level."),
	       *SaveSys->GetActiveSlot().FileName, *GetLevelKey(), NumInSave, NumRestored, NumSpawned, Targets.Num() - NumSpawned);
	for (const FString& Key : MissedKeys)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("  Not restored (no matching saveable object in the level): %s"), *Key);
	}
	if (Targets.Num() - NumSpawned == 0)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("  No actor in this level implements HN Saveable or has an HN Saveable Component, so nothing receives HN On Load."));
	}

	bLevelLoaded = bHasObjects;
	OnLevelLoaded.Broadcast(bHasObjects);
	return bHasObjects;
}
