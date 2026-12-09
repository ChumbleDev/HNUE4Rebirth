#include "Save/HNSaveWorldSubsystem.h"

#include "Core/HNLog.h"
#include "Core/HNUtilitiesSettings.h"
#include "Json/JsonData.h"
#include "Save/HNSaveGameSubsystem.h"
#include "Save/Saveable.h"
#include "Save/SaveableComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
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

	bool MakeActorTarget(AActor* Actor, FSaveTarget& Out)
	{
		if (!IsValid(Actor))
		{
			return false;
		}

		const bool bInterface = Actor->GetClass()->ImplementsInterface(USaveable::StaticClass());
		USaveableComponent* Component = Actor->FindComponentByClass<USaveableComponent>();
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

	bool HasInterface(const FSaveTarget& T)
	{
		return T.Object && T.Object->GetClass()->ImplementsInterface(USaveable::StaticClass());
	}

	bool IsSkipped(const FSaveTarget& T)
	{
		if (T.Component && !T.Component->bSaveEnabled)
		{
			return true;
		}
		return HasInterface(T) && ISaveable::Execute_ShouldSkipSave(T.Object);
	}

	ESaveLifecycle GetLifecycle(const FSaveTarget& T)
	{
		if (!T.Actor)
		{
			return ESaveLifecycle::Persistent; // registered objects can't be spawned or destroyed
		}
		if (T.Component && T.Component->Lifecycle == ESaveLifecycle::Persistent)
		{
			return ESaveLifecycle::Persistent;
		}
		if (HasInterface(T) && ISaveable::Execute_GetSaveLifecycle(T.Object) == ESaveLifecycle::Persistent)
		{
			return ESaveLifecycle::Persistent;
		}
		return ESaveLifecycle::Dynamic;
	}

	bool WantsTransform(const FSaveTarget& T)
	{
		if (T.bIsComponent)
		{
			return Cast<USceneComponent>(T.Object) && HasInterface(T) && ISaveable::Execute_ShouldSaveTransform(T.Object);
		}
		return T.Actor && (!T.Component || T.Component->bSaveTransform);
	}

	/** Adds a target for every component of Actor that implements Saveable. Keys are "<ActorKey>/<ComponentName>". */
	void AppendComponentTargets(AActor* Actor, const FString& ActorKey, TArray<FSaveTarget>& Out)
	{
		if (!IsValid(Actor))
		{
			return;
		}
		static TSet<FString> Warned;
		TInlineComponentArray<UActorComponent*> Components;
		Actor->GetComponents(Components);
		for (UActorComponent* Component : Components)
		{
			if (!IsValid(Component) || !Component->GetClass()->ImplementsInterface(USaveable::StaticClass()))
			{
				continue;
			}
			FSaveTarget Target;
			Target.Object = Component;
			Target.bIsComponent = true;
			Target.Key = ActorKey + TEXT("/") + Component->GetName();
			if (Component->CreationMethod == EComponentCreationMethod::Instance && !Warned.Contains(Target.Key))
			{
				Warned.Add(Target.Key);
				UE_LOG(LogHNUtilities, Warning,
				       TEXT("Saveable component '%s' was added at runtime, so its name may differ between sessions and its data may not be found again. Give it a fixed name or add it in the Components panel."),
				       *Target.Key);
			}
			Out.Add(Target);
		}
	}

	/** Target for one component that implements Saveable (key uses the owner's current path). */
	bool MakeComponentTarget(UActorComponent* Component, FSaveTarget& Out)
	{
		AActor* Owner = IsValid(Component) ? Component->GetOwner() : nullptr;
		if (!Owner || !Component->GetClass()->ImplementsInterface(USaveable::StaticClass()))
		{
			return false;
		}
		Out = FSaveTarget();
		Out.Object = Component;
		Out.bIsComponent = true;
		Out.Key = StripPIEPrefix(Owner->GetPathName()) + TEXT("/") + Component->GetName();
		return true;
	}

	/** Writes the fields every saved object has (lifecycle, actor class/name/transform, component kind/transform). */
	void WriteTargetHeader(const FSaveTarget& T, UJsonData* Json)
	{
		Json->JsonParsed->SetNumberField(TEXT("Lifecycle"), static_cast<int32>(GetLifecycle(T)));
		if (T.Actor)
		{
			Json->JsonParsed->SetStringField(TEXT("Class"), FSoftClassPath(T.Actor->GetClass()).ToString());
			Json->JsonParsed->SetStringField(TEXT("Name"), T.Actor->GetName());
			if (WantsTransform(T))
			{
				Json->SetValueAsTransform(TEXT("Transform"), T.Actor->GetActorTransform());
			}
		}
		else if (T.bIsComponent)
		{
			Json->JsonParsed->SetStringField(TEXT("Kind"), TEXT("Component"));
			if (WantsTransform(T))
			{
				if (const USceneComponent* Scene = Cast<USceneComponent>(T.Object))
				{
					Json->SetValueAsTransform(TEXT("Transform"), Scene->GetRelativeTransform());
				}
			}
		}
	}

	void ApplySavedTransform(const FSaveTarget& T, UJsonData* Json)
	{
		if (!WantsTransform(T) || !Json->JsonParsed->HasField(TEXT("Transform")))
		{
			return;
		}
		FTransform Transform;
		if (!Json->GetValueAsTransform(TEXT("Transform"), Transform))
		{
			return;
		}
		if (T.Actor)
		{
			T.Actor->SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
		}
		else if (USceneComponent* Scene = Cast<USceneComponent>(T.Object))
		{
			Scene->SetRelativeTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	void DispatchPreSave(const FSaveTarget& T)
	{
		if (HasInterface(T))
		{
			ISaveable::Execute_OnPreSave(T.Object);
		}
		if (T.Component)
		{
			T.Component->OnPreSave.Broadcast();
		}
	}

	void DispatchSave(const FSaveTarget& T, UJsonData* Json)
	{
		if (HasInterface(T))
		{
			ISaveable::Execute_OnSave(T.Object, Json);
		}
		if (T.Component)
		{
			T.Component->OnSave.Broadcast(Json);
		}
	}

	void DispatchLoad(const FSaveTarget& T, UJsonData* Json)
	{
		if (HasInterface(T))
		{
			ISaveable::Execute_OnLoad(T.Object, Json);
		}
		if (T.Component)
		{
			T.Component->bWasLoaded = true;
			T.Component->OnLoad.Broadcast(Json);
		}
	}

	void DispatchPostLoad(const FSaveTarget& T)
	{
		if (HasInterface(T))
		{
			ISaveable::Execute_OnPostLoad(T.Object);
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
	if (!Object->GetClass()->ImplementsInterface(USaveable::StaticClass()))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RegisterSaveableObject: %s does not implement the Saveable interface"), *GetNameSafe(Object));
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

void UHNSaveWorldSubsystem::GatherTargets(TArray<FSaveTarget>& OutTargets) const
{
	OutTargets.Reset();

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			FSaveTarget Target;
			if (MakeActorTarget(*It, Target))
			{
				OutTargets.Add(Target);
			}
			AppendComponentTargets(*It, StripPIEPrefix(It->GetPathName()), OutTargets);
		}
	}

	// Registered objects (skipping any that were already picked up as an actor or component).
	TSet<const UObject*> Already;
	for (const FSaveTarget& Existing : OutTargets)
	{
		Already.Add(Existing.Object);
	}
	for (const TPair<FString, TWeakObjectPtr<UObject>>& Pair : RegisteredObjects)
	{
		if (UObject* Object = Pair.Value.Get())
		{
			if (Already.Contains(Object))
			{
				continue;
			}
			FSaveTarget Target;
			Target.Object = Object;
			Target.Key = Pair.Key;
			OutTargets.Add(Target);
		}
	}
}

// -------------------------------------------------------------------------------------------------------------
// Reading save data
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::MakeTargetFor(UObject* Object, FSaveTarget& OutTarget) const
{
	if (!IsValid(Object))
	{
		return false;
	}
	if (AActor* Actor = Cast<AActor>(Object))
	{
		if (MakeActorTarget(Actor, OutTarget))
		{
			return true;
		}
	}
	if (UActorComponent* Component = Cast<UActorComponent>(Object))
	{
		if (MakeComponentTarget(Component, OutTarget))
		{
			return true;
		}
	}
	for (const TPair<FString, TWeakObjectPtr<UObject>>& Pair : RegisteredObjects)
	{
		if (Pair.Value.Get() == Object)
		{
			OutTarget = FSaveTarget();
			OutTarget.Object = Object;
			OutTarget.Key = Pair.Key;
			return true;
		}
	}
	return false;
}

UJsonData* UHNSaveWorldSubsystem::GetSavedObjectDataByKey(const FString& Key, const FString& LevelName, const FString& SaveName, bool& bFound)
{
	bFound = false;
	UHNSaveGameSubsystem* SaveSys = GetSaveGameSubsystem();
	if (!SaveSys || Key.IsEmpty())
	{
		return nullptr;
	}

	TSharedPtr<FJsonObject> Root;
	const FString Name = FPaths::GetBaseFilename(SaveName.TrimStartAndEnd());
	const bool bRead = Name.IsEmpty() ? SaveSys->ReadActiveOrLatestSave(Root) : SaveSys->ReadSave(Name, Root);
	if (!bRead || !Root.IsValid())
	{
		return nullptr;
	}

	const TSharedPtr<FJsonObject>* Maps = nullptr;
	const TSharedPtr<FJsonObject>* Level = nullptr;
	const TSharedPtr<FJsonObject>* Objects = nullptr;
	const TSharedPtr<FJsonObject>* Entry = nullptr;
	const FString LevelKey = LevelName.IsEmpty() ? GetLevelKey() : StripPIEPrefix(LevelName);

	if (Root->TryGetObjectField(TEXT("Maps"), Maps) && Maps
		&& (*Maps)->TryGetObjectField(LevelKey, Level) && Level
		&& (*Level)->TryGetObjectField(TEXT("Objects"), Objects) && Objects
		&& (*Objects)->TryGetObjectField(Key, Entry) && Entry && Entry->IsValid())
	{
		UJsonData* Json = NewObject<UJsonData>(this);
		Json->JsonParsed = *Entry;
		bFound = true;
		return Json;
	}
	return nullptr;
}

UJsonData* UHNSaveWorldSubsystem::GetSavedObjectData(UObject* Object, const FString& SaveName, bool& bFound)
{
	bFound = false;
	FSaveTarget Target;
	if (!MakeTargetFor(Object, Target))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("GetSavedObjectData: '%s' is not saveable (no Saveable interface/component, or it was never registered)."), *GetNameSafe(Object));
		return nullptr;
	}
	return GetSavedObjectDataByKey(Target.Key, FString(), SaveName, bFound);
}

UJsonData* UHNSaveWorldSubsystem::GetLoadedObjectData(UObject* Object, bool& bFound)
{
	bFound = false;
	FSaveTarget Target;
	if (!MakeTargetFor(Object, Target))
	{
		return nullptr;
	}
	if (UJsonData* const* Found = LoadedData.Find(Target.Key))
	{
		if (IsValid(*Found))
		{
			bFound = true;
			return *Found;
		}
	}
	return nullptr;
}

UJsonData* UHNSaveWorldSubsystem::CaptureObjectData(UObject* Object, bool& bFound)
{
	bFound = false;
	FSaveTarget Target;
	if (!MakeTargetFor(Object, Target))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("CaptureObjectData: '%s' is not saveable (no Saveable interface/component, or it was never registered)."), *GetNameSafe(Object));
		return nullptr;
	}

	DispatchPreSave(Target);

	UJsonData* Json = NewObject<UJsonData>(this);
	Json->JsonParsed = MakeShared<FJsonObject>();
	WriteTargetHeader(Target, Json);
	DispatchSave(Target, Json);

	bFound = true;
	return Json;
}

// -------------------------------------------------------------------------------------------------------------
// Save
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::SaveGame(int32 Slot)
{
	FSaveGameParams Params;
	Params.SelectedSlot = Slot;
	return SaveWithParams(ESaveType::User, Params);
}

bool UHNSaveWorldSubsystem::SaveLevel(const FSaveGameParams& SaveParams)
{
	return SaveWithParams(ESaveType::Auto, SaveParams);
}

bool UHNSaveWorldSubsystem::SaveWithParams(ESaveType Type, const FSaveGameParams& SaveParams)
{
	UHNSaveGameSubsystem* SaveSys = GetSaveGameSubsystem();
	if (!SaveSys)
	{
		return false;
	}

	const UHNUtilitiesSettings* Settings = UHNUtilitiesSettings::Get();
	const bool bSaveObjects = SaveParams.bSaveObjects && bSavingEnabled;

	const FString FileName = (Type == ESaveType::Auto)
		                         ? FString::Printf(TEXT("autosave%d"), SaveSys->GetCurrentAutosaveSlot())
		                         : SaveSys->MakeUserSaveFileName(SaveParams.SaveName, SaveParams.SelectedSlot);

	TArray<FName> Tags = SaveParams.Tags;
	if (Type == ESaveType::Auto)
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

		TArray<FSaveTarget> Targets;
		GatherTargets(Targets);

		for (const FSaveTarget& Target : Targets)
		{
			if (IsSkipped(Target))
			{
				continue;
			}

			DispatchPreSave(Target);

			UJsonData* Json = NewObject<UJsonData>(this);
			Json->JsonParsed = MakeShared<FJsonObject>();
			ObjectsJson->SetObjectField(Target.Key, Json->JsonParsed);

			WriteTargetHeader(Target, Json);
			DispatchSave(Target, Json);
		}
	}

	return SaveSys->WriteSave(Type, FileName, Root);
}

// -------------------------------------------------------------------------------------------------------------
// Load
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveWorldSubsystem::TrySpawnMissing(const FString& Key, const TSharedPtr<FJsonObject>& ObjectJson, FSaveTarget& OutTarget)
{
	UWorld* World = GetWorld();
	if (!World || Key.StartsWith(TEXT("Object:")))
	{
		return false;
	}

	int32 Lifecycle = 0;
	ObjectJson->TryGetNumberField(TEXT("Lifecycle"), Lifecycle);
	if (static_cast<ESaveLifecycle>(Lifecycle) == ESaveLifecycle::Persistent)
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
		UJsonData* Wrapper = NewObject<UJsonData>(this);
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

	TArray<FSaveTarget> Targets;
	GatherTargets(Targets);
	const int32 NumFoundInLevel = Targets.Num();
	LoadedData.Empty();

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

		// Actors first (they may be respawned), then components, so a respawned actor's components exist by then.
		TArray<TPair<FString, TSharedPtr<FJsonObject>>> Entries;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Item : (*ObjectsJson)->Values)
			{
				const TSharedPtr<FJsonObject> Obj = Item.Value.IsValid() ? Item.Value->AsObject() : nullptr;
				if (!Obj.IsValid())
				{
					continue;
				}
				FString Kind;
				Obj->TryGetStringField(TEXT("Kind"), Kind);
				if ((Kind == TEXT("Component")) == (Pass == 1))
				{
					Entries.Emplace(Item.Key, Obj);
				}
			}
		}

		for (const TPair<FString, TSharedPtr<FJsonObject>>& Pair : Entries)
		{
			const TSharedPtr<FJsonObject>& ObjectJson = Pair.Value;
			++NumInSave;

			int32 Index = INDEX_NONE;
			if (const int32* Found = IndexByKey.Find(Pair.Key))
			{
				Index = *Found;
			}
			else
			{
				FSaveTarget Spawned;
				if (TrySpawnMissing(Pair.Key, ObjectJson, Spawned))
				{
					Index = Targets.Add(Spawned);
					IndexByKey.Add(Pair.Key, Index);
					++NumSpawned;

					// The respawned actor's saveable components can now receive their data too (keyed from the saved actor key).
					const int32 FirstComponent = Targets.Num();
					AppendComponentTargets(Spawned.Actor, Pair.Key, Targets);
					for (int32 i = FirstComponent; i < Targets.Num(); ++i)
					{
						IndexByKey.Add(Targets[i].Key, i);
					}
				}
			}

			if (Index == INDEX_NONE)
			{
				MissedKeys.Add(Pair.Key);
				continue;
			}
			++NumRestored;

			const FSaveTarget& Target = Targets[Index];
			RestoredKeys.Add(Pair.Key);

			UJsonData* Json = NewObject<UJsonData>(this);
			Json->JsonParsed = ObjectJson;

			ApplySavedTransform(Target, Json);

			LoadedData.Add(Pair.Key, Json);
			DispatchLoad(Target, Json);
		}

		// Dynamic actors that exist now but were not part of the save were removed before it was made.
		for (const FSaveTarget& Target : Targets)
		{
			if (Target.Actor && !RestoredKeys.Contains(Target.Key)
				&& !IsSkipped(Target) && GetLifecycle(Target) == ESaveLifecycle::Dynamic)
			{
				Target.Actor->Destroy();
			}
		}
	}

	for (const FSaveTarget& Target : Targets)
	{
		if (IsValid(Target.Object) && !(Target.Actor && Target.Actor->IsPendingKill()))
		{
			DispatchPostLoad(Target);
		}
	}

	UE_LOG(LogHNUtilities, Log, TEXT("LoadLevelObjects: save '%s', level '%s': %d object(s) in save, %d restored (%d respawned), %d saveable object(s) found in the level."),
	       *SaveSys->GetActiveSlot().FileName, *GetLevelKey(), NumInSave, NumRestored, NumSpawned, NumFoundInLevel);
	for (const FString& Key : MissedKeys)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("  Not restored (no matching saveable object in the level): %s"), *Key);
	}
	if (NumFoundInLevel == 0)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("  No actor or component in this level implements Saveable (or has a Saveable Component), so nothing receives On Load."));
	}

	bLevelLoaded = bHasObjects;
	OnLevelLoaded.Broadcast(bHasObjects);
	return bHasObjects;
}
