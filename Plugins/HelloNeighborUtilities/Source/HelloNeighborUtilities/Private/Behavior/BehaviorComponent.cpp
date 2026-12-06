#include "Behavior/BehaviorComponent.h"

UBehaviorComponent::UBehaviorComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RootBehaviorClass = UBehavior::StaticClass();
}

void UBehaviorComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoStart)
	{
		StartBehaviors();
	}
}

void UBehaviorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopBehaviors(EBehaviorResult::Skipped, "OwnerEndPlay");
	Super::EndPlay(EndPlayReason);
}

void UBehaviorComponent::StartBehaviors()
{
	if (IsBehaviorRunning())
	{
		return;
	}

	UClass* RootClass = RootBehaviorClass ? RootBehaviorClass.Get() : UBehavior::StaticClass();
	RootBehavior = NewObject<UBehavior>(this, RootClass);
	RootBehavior->InitAsRoot(*this);
	RootBehavior->ReadyForActivation();

	if (StartBehavior)
	{
		RootBehavior->RunBehavior(StartBehavior, true);
	}
}

void UBehaviorComponent::StopBehaviors(EBehaviorResult Result, const FString& FailedCode)
{
	if (IsBehaviorRunning())
	{
		RootBehavior->FinishBehavior(Result, FailedCode);
	}
	RootBehavior = nullptr;
}

UBehavior* UBehaviorComponent::RunBehavior(TSubclassOf<UBehavior> Behavior, bool bReady)
{
	if (!IsBehaviorRunning())
	{
		StartBehaviors();
	}
	return IsBehaviorRunning() ? RootBehavior->RunBehavior(Behavior, bReady) : nullptr;
}
