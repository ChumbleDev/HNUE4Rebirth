#include "Extensions/HNObjectExtension.h"

#include "Core/HNLog.h"
#include "HNExtensionRegistry.h"

#include "Components/ActorComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	constexpr ETickingGroup GroupToEngine[4] = { TG_PrePhysics, TG_DuringPhysics, TG_PostPhysics, TG_PostUpdateWork };

	AActor* ActorOf(UObject* Object)
	{
		if (!Object)
		{
			return nullptr;
		}
		if (AActor* Actor = Cast<AActor>(Object))
		{
			return Actor;
		}
		if (UActorComponent* Component = Cast<UActorComponent>(Object))
		{
			return Component->GetOwner();
		}
		return Object->GetTypedOuter<AActor>();
	}
}

void FHNExtensionTickFunction::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent)
{
	if (IsValid(Target) && TickType != LEVELTICK_ViewportsOnly)
	{
		Target->DispatchTick(Group, DeltaTime);
	}
}

UHNObjectExtension::UHNObjectExtension()
{
}

UWorld* UHNObjectExtension::GetWorld() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}
	const UObject* Object = Owner.Get();
	return Object ? Object->GetWorld() : nullptr;
}

AActor* UHNObjectExtension::GetExtensionOwnerActor() const
{
	return ActorOf(Owner.Get());
}

void UHNObjectExtension::BeginDestroy()
{
	UnregisterTicks();
	Super::BeginDestroy();
}

// -------------------------------------------------------------------------------------------------------------
// Management
// -------------------------------------------------------------------------------------------------------------

UHNObjectExtension* UHNObjectExtension::AddExtension(UObject* InOwner, TSubclassOf<UHNObjectExtension> ExtensionClass, const TArray<FName>& Tags, bool bUnique)
{
	if (!IsValid(InOwner))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Add Object Extension: the owner is not valid."));
		return nullptr;
	}
	if (!ExtensionClass || ExtensionClass->HasAnyClassFlags(CLASS_Abstract))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Add Object Extension: no (or an abstract) extension class was given for owner %s."), *GetNameSafe(InOwner));
		return nullptr;
	}

	if (bUnique)
	{
		TArray<UHNObjectExtension*> Existing;
		GetExtensions(InOwner, Existing);
		for (UHNObjectExtension* Extension : Existing)
		{
			if (Extension->IsA(ExtensionClass))
			{
				return Extension;
			}
		}
	}

	UHNObjectExtension* Extension = NewObject<UHNObjectExtension>(InOwner, ExtensionClass, NAME_None, RF_Transient);
	for (const FName& Tag : Tags)
	{
		Extension->AddExtensionTag(Tag);
	}
	Extension->Bind(InOwner);
	Extension->BeginStart();
	return Extension;
}

bool UHNObjectExtension::AttachExisting(UObject* InOwner, UHNObjectExtension* Extension)
{
	if (!IsValid(InOwner) || !IsValid(Extension) || Extension->State != EState::Pending || Extension->Owner.IsValid())
	{
		return false;
	}
	Extension->Bind(InOwner);
	Extension->BeginStart();
	return true;
}

void UHNObjectExtension::GetExtensions(const UObject* InOwner, TArray<UHNObjectExtension*>& OutExtensions)
{
	UHNExtensionRegistry::Get()->GetFor(InOwner, OutExtensions);
}

void UHNObjectExtension::Bind(UObject* InOwner)
{
	Owner = InOwner;
	UHNExtensionRegistry::Get()->Add(InOwner, this);

	if (AActor* Actor = ActorOf(InOwner))
	{
		BoundActor = Actor;
		Actor->OnEndPlay.AddUniqueDynamic(this, &UHNObjectExtension::HandleOwnerEndPlay);
	}
}

void UHNObjectExtension::HandleOwnerEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	if (Actor == BoundActor.Get())
	{
		EndExtension(Reason);
	}
}

// -------------------------------------------------------------------------------------------------------------
// Start / end
// -------------------------------------------------------------------------------------------------------------

bool UHNObjectExtension::IsOwnerReady() const
{
	UObject* Object = Owner.Get();
	if (!Object)
	{
		return false;
	}
	if (AActor* Actor = ActorOf(Object))
	{
		return Actor->HasActorBegunPlay() || Actor->IsActorBeginningPlay();
	}
	return true; // GameInstance, widgets, plain objects: ready immediately
}

bool UHNObjectExtension::TryStartNow()
{
	if (State != EState::Pending)
	{
		return true;
	}

	UObject* Object = Owner.Get();
	if (!IsValid(Object))
	{
		EndExtension(EEndPlayReason::Destroyed);
		return true;
	}

	const UWorld* World = Object->GetWorld();
	if (World && !World->IsGameWorld())
	{
		// Editor preview / construction: extensions only run in game.
		State = EState::Ended;
		UnregisterTicks();
		UHNExtensionRegistry::Get()->Remove(this);
		return true;
	}

	if (!IsOwnerReady())
	{
		return false;
	}

	StartPlay();
	return true;
}

void UHNObjectExtension::BeginStart()
{
	if (TryStartNow())
	{
		return;
	}

	// The owner has not begun play yet (e.g. added from a construction script): retry every frame.
	TWeakObjectPtr<UHNObjectExtension> Weak(this);
	FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float) -> bool
	{
		UHNObjectExtension* Extension = Weak.Get();
		return Extension && Extension->State == EState::Pending && !Extension->TryStartNow();
	}));
}

void UHNObjectExtension::StartPlay()
{
	State = EState::Playing;
	for (int32 i = 0; i < 4; ++i)
	{
		bTickRuntime[i] = (i == 0 && bTickPrePhysics) || (i == 1 && bTickDuringPhysics)
			|| (i == 2 && bTickPostPhysics) || (i == 3 && bTickPostUpdateWork);
	}

	BeginPlay();
	if (State != EState::Playing)
	{
		return; // ended during Begin Play
	}

	RegisterTicks();
	if (bAutoActivate)
	{
		SetActiveInternal(true);
	}

	TWeakObjectPtr<UHNObjectExtension> Weak(this);
	FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float) -> bool
	{
		UHNObjectExtension* Extension = Weak.Get();
		if (Extension && Extension->State == EState::Playing)
		{
			Extension->PostBeginPlay();
		}
		return false;
	}));
}

void UHNObjectExtension::EndExtension(EEndPlayReason::Type Reason)
{
	if (State == EState::Ended)
	{
		return;
	}

	const bool bWasPlaying = (State == EState::Playing);
	State = EState::Ended;

	UnregisterTicks();
	if (AActor* Actor = BoundActor.Get())
	{
		Actor->OnEndPlay.RemoveDynamic(this, &UHNObjectExtension::HandleOwnerEndPlay);
	}
	BoundActor.Reset();

	if (bWasPlaying)
	{
		if (bActive)
		{
			bActive = false;
			OnDeactivated();
		}
		EndPlay(Reason);
	}

	UHNExtensionRegistry::Get()->Remove(this);
	MarkPendingKill();
}

void UHNObjectExtension::RemoveExtension()
{
	EndExtension(EEndPlayReason::Destroyed);
}

// -------------------------------------------------------------------------------------------------------------
// Activation / ticking
// -------------------------------------------------------------------------------------------------------------

void UHNObjectExtension::Activate()
{
	SetActiveInternal(true);
}

void UHNObjectExtension::Deactivate()
{
	SetActiveInternal(false);
}

void UHNObjectExtension::SetActiveInternal(bool bNewActive)
{
	if (State == EState::Ended || bActive == bNewActive)
	{
		return;
	}
	bActive = bNewActive;
	RefreshTickEnabled();

	if (State == EState::Playing)
	{
		bNewActive ? OnActivated() : OnDeactivated();
	}
}

void UHNObjectExtension::RegisterTicks()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AActor* Actor = ActorOf(Owner.Get());
	ULevel* Level = (Actor && Actor->GetLevel()) ? Actor->GetLevel() : World->PersistentLevel;
	if (!Level)
	{
		return;
	}

	for (int32 i = 0; i < 4; ++i)
	{
		FHNExtensionTickFunction& Function = TickFunctions[i];
		if (Function.IsTickFunctionRegistered())
		{
			continue;
		}
		Function.Target = this;
		Function.Group = static_cast<EHNExtensionTickGroup>(i);
		Function.TickGroup = GroupToEngine[i];
		Function.EndTickGroup = GroupToEngine[i];
		Function.bCanEverTick = true;
		Function.bStartWithTickEnabled = false;
		Function.bTickEvenWhenPaused = bTickWhenPaused;
		Function.TickInterval = TickInterval;
		Function.RegisterTickFunction(Level);
	}
	RefreshTickEnabled();
}

void UHNObjectExtension::UnregisterTicks()
{
	for (FHNExtensionTickFunction& Function : TickFunctions)
	{
		if (Function.IsTickFunctionRegistered())
		{
			Function.UnRegisterTickFunction();
		}
		Function.Target = nullptr;
	}
}

void UHNObjectExtension::RefreshTickEnabled()
{
	for (int32 i = 0; i < 4; ++i)
	{
		if (TickFunctions[i].IsTickFunctionRegistered())
		{
			TickFunctions[i].SetTickFunctionEnable(bActive && bTickRuntime[i]);
		}
	}
}

void UHNObjectExtension::SetTickGroupEnabled(EHNExtensionTickGroup Group, bool bEnabled)
{
	bTickRuntime[static_cast<int32>(Group)] = bEnabled;
	RefreshTickEnabled();
}

bool UHNObjectExtension::IsTickGroupEnabled(EHNExtensionTickGroup Group) const
{
	return bTickRuntime[static_cast<int32>(Group)];
}

void UHNObjectExtension::DispatchTick(EHNExtensionTickGroup Group, float DeltaSeconds)
{
	if (State != EState::Playing || !bActive)
	{
		return;
	}
	switch (Group)
	{
	case EHNExtensionTickGroup::PrePhysics: TickPrePhysics(DeltaSeconds); break;
	case EHNExtensionTickGroup::DuringPhysics: TickDuringPhysics(DeltaSeconds); break;
	case EHNExtensionTickGroup::PostPhysics: TickPostPhysics(DeltaSeconds); break;
	case EHNExtensionTickGroup::PostUpdateWork: TickPostUpdateWork(DeltaSeconds); break;
	}
}
