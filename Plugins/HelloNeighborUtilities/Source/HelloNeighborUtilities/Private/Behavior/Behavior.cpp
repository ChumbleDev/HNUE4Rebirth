// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#include "Behavior/Behavior.h"

#include "Behavior/BehAnim.h"
#include "Behavior/BehMove.h"

#include "GameplayTasksComponent.h"

DEFINE_LOG_CATEGORY(LogBehavior);

UBehavior::UBehavior(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bTickingTask = true;
}

void UBehavior::Activate()
{
	Super::Activate();

	if (UBehavior* BehaviorOwner = GetBehaviorOwner())
	{
		if (bOneInstance)
		{
			BehaviorOwner->Instances.Add(GetClass());
		}
	}

	BehStart();

	Behaviors.StableSort([](const FBehaviorData& Lhs, const FBehaviorData& Rhs)
	{
		return Lhs.RandomWeight < Rhs.RandomWeight;
	});
}

void UBehavior::TickTask(float DeltaTime)
{
	Super::TickTask(DeltaTime);
	BehTick(DeltaTime);

	if (!IsLocked() && bNeedToFinish)
	{
		bNeedToFinish = false;
		EndTask();
		return;
	}

	// Delayed behaviors start once the delay ran out and nothing else is running below this task.
	if (!IsLocked() && DelayedTasks.Num() > 0)
	{
		for (int32 i = DelayedTasks.Num() - 1; i >= 0; --i)
		{
			FDelayedBehavior& Delayed = DelayedTasks[i];
			Delayed.Time = FMath::Max(0.f, Delayed.Time - DeltaTime);

			if (Delayed.Time <= 0.f && !GetChildBehavior() && !IsValid(TaskQueue))
			{
				UBehavior* Started = Delayed.Behavior;
				DelayedTasks.RemoveAt(i);
				if (Started && Started->GetState() == EGameplayTaskState::Uninitialized)
				{
					Started->InitTask(*this, Started->Priority);
					Started->ReadyForActivation();
				}
			}
		}
	}

	// A queued behavior starts when the running child has a priority that allows it.
	if (!IsLocked() && IsValid(TaskQueue))
	{
		if (TaskQueue->Type == EBehaviorType::Base)
		{
			if (UBehavior* Root = GetBehaviorOwner())
			{
				UBehavior* BehaviorBase = Root->GetChildBehavior();
				if (IsValid(BehaviorBase) && !BehaviorBase->IsFinished())
				{
					BehaviorBase->FinishBehavior(EBehaviorResult::Skipped, "OverrideTask");
				}
			}
		}
		else if (GetChildBehavior() && TaskQueue->Priority > GetChildBehavior()->Priority)
		{
			return;
		}

		if (TaskQueue->GetState() == EGameplayTaskState::Uninitialized)
		{
			UBehavior* Root = GetBehaviorOwner();
			UBehavior* Started = TaskQueue;
			TaskQueue = nullptr;
			Started->InitTask((Started->Type == EBehaviorType::Base && Root) ? *Root : *this, Started->Priority);
			Started->ReadyForActivation();
		}
	}

	if (Type == EBehaviorType::Base)
	{
		for (FBehaviorData& Data : Behaviors)
		{
			Data.CurrentCooldown = FMath::Clamp(Data.CurrentCooldown - DeltaTime, 0.f, Data.Cooldown);
		}
		SelectBehavior();
	}
}

UBehavior* UBehavior::RunBehavior(TSubclassOf<UBehavior> Behavior, bool bReady)
{
	if (!Behavior)
	{
		UE_LOG(LogBehavior, Error, TEXT("RunBehavior: the Behavior class is not set (%s)."), *GetFullName());
		return nullptr;
	}

	UBehavior* Root = GetBehaviorOwner();
	if (Root && Root->Instances.Contains(Behavior))
	{
		return nullptr; // Only One Instance
	}

	UBehavior* NewBehavior = NewObject<UBehavior>(this, Behavior);

	switch (NewBehavior->Type)
	{
	case EBehaviorType::Parallel:
		NewBehavior->InitTask(*GetGameplayTasksComponent(), NewBehavior->Priority);
		if (bReady)
		{
			NewBehavior->ReadyForActivation();
		}
		break;

	case EBehaviorType::Default:
	{
		UBehavior* Child = GetChildBehavior();
		if (!IsValid(Child) || (NewBehavior->Priority <= Child->Priority && !Child->IsLocked()))
		{
			if (IsValid(Child) && !Child->IsFinished())
			{
				Child->FinishBehavior(EBehaviorResult::Skipped, "OverrideTask");
			}

			NewBehavior->InitTask(*this, NewBehavior->Priority);
			if (bReady)
			{
				NewBehavior->ReadyForActivation();
			}
		}
		else
		{
			if (TaskQueue)
			{
				TaskQueue->MarkPendingKill();
			}
			TaskQueue = NewBehavior;
		}
		break;
	}

	case EBehaviorType::Base:
		if (!Root)
		{
			break;
		}

		if (!IsLocked())
		{
			NewBehavior->InitTask(*Root, NewBehavior->Priority);
			if (bReady)
			{
				NewBehavior->ReadyForActivation();
			}
		}
		else
		{
			if (TaskQueue)
			{
				TaskQueue->MarkPendingKill();
			}
			TaskQueue = NewBehavior;
		}
		break;
	}

	return NewBehavior;
}

UBehavior* UBehavior::RunDelayedBehavior(TSubclassOf<UBehavior> Behavior, float Time)
{
	if (!Behavior)
	{
		UE_LOG(LogBehavior, Error, TEXT("RunDelayedBehavior: the Behavior class is not set (%s)."), *GetFullName());
		return nullptr;
	}

	UBehavior* NewBehavior = NewObject<UBehavior>(this, Behavior);
	DelayedTasks.Add(FDelayedBehavior(NewBehavior, Time));
	return NewBehavior;
}

void UBehavior::FinishBehavior(EBehaviorResult Result, const FString& FailedCode)
{
	if (!IsBehaviorValid())
	{
		UE_LOG(LogBehavior, Warning, TEXT("The behavior is already finished or invalid: %s"), *GetFullName());
		return;
	}

	if (bIsFinishing)
	{
		return;
	}
	bIsFinishing = true;

	// Children are finished through FinishBehavior (not EndTask) so their results and events are reported.
	UBehavior* Child = GetChildBehavior();
	if (IsValid(Child) && Child->IsBehaviorValid())
	{
		Child->FinishBehavior(EBehaviorResult::Skipped, "BehAbort");
	}

	FinishResult = Result;
	FinishFailedCode = FailedCode;

	if (IsLocked())
	{
		bNeedToFinish = true;
		return;
	}
	EndTask();
}

void UBehavior::OnDestroy(bool bInOwnerFinished)
{
	OnBehaviorFinished(FinishResult, FinishFailedCode);
	OnFinishBehavior.Broadcast(FinishResult, FinishFailedCode);

	if (bOneInstance)
	{
		if (UBehavior* Root = GetBehaviorOwner())
		{
			Root->Instances.Remove(GetClass());
		}
	}

	if (UBehavior* Parent = GetParentBehavior())
	{
		Parent->OnChildBehaviorFinished(GetClass(), FinishResult, FinishFailedCode);

		// A task picked by a Base behavior: repeat it a few times, or start its cooldown.
		if (Parent->Type == EBehaviorType::Base && Parent->GetChildBehavior() == this && bOwnedByBase
			&& Parent->Behaviors.IsValidIndex(Parent->SelectedIndex))
		{
			if (Parent->RepeatCount < Parent->MaxRandomRepeat)
			{
				Parent->RepeatCount++;
				Parent->RunBehavior(Parent->Behaviors[Parent->SelectedIndex].Behavior, true);
			}
			else
			{
				Parent->Behaviors[Parent->SelectedIndex].CurrentCooldown = Parent->Behaviors[Parent->SelectedIndex].Cooldown;
			}
		}
	}

	if (IsBehaviorValid())
	{
		Super::OnDestroy(bInOwnerFinished);
	}
}

void UBehavior::SetInterrupted()
{
	bIsInterrupted = true;
	OnInterrupt();
}

void UBehavior::SetIsLocked(bool bLocked)
{
	bIsLocked = bLocked;
	if (UBehavior* Parent = GetParentBehavior())
	{
		Parent->SetIsLocked(bLocked);
	}
}

TArray<FString> UBehavior::GetDebugHierarchy()
{
	TArray<FString> Result;
	if (IsPendingKill())
	{
		return Result;
	}

	if (GetParentBehavior())
	{
		Result.Add(GetFName().GetPlainNameString());
	}

	if (UBehavior* Child = GetChildBehavior())
	{
		Result.Append(Child->GetDebugHierarchy());
	}
	else
	{
		for (UBehavior* Parallel : GetParallelBehaviors())
		{
			Result.Add(Parallel->GetFName().GetPlainNameString());
		}
	}
	return Result;
}

UBehavior* UBehavior::GetParentBehavior() const
{
	return Cast<UBehavior>(TaskOwner.GetObject());
}

UBehavior* UBehavior::GetChildBehavior() const
{
	return Cast<UBehavior>(GetChildTask());
}

UBehavior* UBehavior::GetBehaviorOwner() const
{
	if (UBehavior* Parent = GetParentBehavior())
	{
		return Parent->GetBehaviorOwner();
	}
	return IsOwnedByTasksComponent() ? const_cast<UBehavior*>(this) : nullptr;
}

UBehavior* UBehavior::GetBehaviorBase() const
{
	if (UBehavior* Parent = GetParentBehavior())
	{
		return Parent->GetBehaviorBase();
	}
	if (IsOwnedByTasksComponent())
	{
		UBehavior* Child = GetChildBehavior();
		if (Child && Child->Type == EBehaviorType::Base)
		{
			return Child;
		}
	}
	return nullptr;
}

UBehavior* UBehavior::GetLastBehavior()
{
	UBehavior* Child = GetChildBehavior();
	return IsValid(Child) ? Child->GetLastBehavior() : this;
}

void UBehavior::Ready()
{
	if (IsLocked())
	{
		return;
	}

	if (GetState() == EGameplayTaskState::AwaitingActivation)
	{
		ReadyForActivation();
	}
	else
	{
		UE_LOG(LogBehavior, Error, TEXT("Cannot make the behavior ready (it is not waiting for activation): %s"), *GetFullName());
	}
}

TArray<UBehavior*> UBehavior::GetParallelBehaviors() const
{
	TArray<UBehavior*> Result;
	if (UGameplayTasksComponent* Component = GetGameplayTasksComponent())
	{
		for (auto Task = Component->GetKnownTaskIterator(); Task; ++Task)
		{
			UBehavior* Behavior = Cast<UBehavior>(*Task);
			if (IsValid(Behavior) && Behavior->Type == EBehaviorType::Parallel)
			{
				Result.Add(Behavior);
			}
		}
	}
	return Result;
}

AAIController* UBehavior::GetAIController() const
{
	if (APawn* PawnOwner = Cast<APawn>(GetOwnerActor()))
	{
		return Cast<AAIController>(PawnOwner->GetController());
	}
	return nullptr;
}

void UBehavior::SelectBehavior()
{
	if (Behaviors.Num() == 0)
	{
		UE_LOG(LogBehavior, Error, TEXT("Behavior Type is Base, but the Behaviors list is empty: %s"), *GetFullName());
		return;
	}
	if (!IsBehaviorValid() || bSelectingTask || IsValid(GetChildBehavior()))
	{
		return;
	}

	SelectedIndex = 0;
	bSelectingTask = true;

	float TotalWeight = 0.f;
	bool bAnyBlocked = false;
	for (const FBehaviorData& Data : Behaviors)
	{
		if (CanExecuteBehavior(Data))
		{
			TotalWeight += Data.RandomWeight;
		}
		else
		{
			bAnyBlocked = true;
		}
	}

	if (TotalWeight <= 0.f && !bAnyBlocked)
	{
		UE_LOG(LogBehavior, Error, TEXT("All tasks have zero weight: %s"), *GetFullName());
		bSelectingTask = false;
		if (UBehavior* Parent = GetParentBehavior())
		{
			Parent->FinishBehavior(EBehaviorResult::Failed, "BehBase_Failed_Weight=ZERO");
		}
		return;
	}

	const float RandomPoint = FMath::FRandRange(0.f, TotalWeight);
	float Accumulated = 0.f;
	for (int32 i = 0; i < Behaviors.Num(); ++i)
	{
		if (!CanExecuteBehavior(Behaviors[i]))
		{
			continue;
		}

		Accumulated += Behaviors[i].RandomWeight;
		if (RandomPoint <= Accumulated)
		{
			SelectedIndex = i;
			MaxRandomRepeat = FMath::RandRange(0, FMath::Max(0, Behaviors[i].MaxRandRepeat));
			RepeatCount = 0;

			if (UBehavior* Picked = RunBehavior(Behaviors[i].Behavior, false))
			{
				Picked->bOwnedByBase = true;
				Picked->Ready();
				Behaviors[i].CurrentPerStage++;
			}
			break;
		}
	}
	bSelectingTask = false;
}

bool UBehavior::CanExecuteBehavior(const FBehaviorData& Behavior)
{
	return Behavior.CurrentCooldown == 0.f && (Behavior.MaxPerStage == 0 || Behavior.MaxPerStage != Behavior.CurrentPerStage);
}

UBehMove* UBehavior::RunBehMove(FVector TargetLocation, float AcceptanceRadius)
{
	UBehMove* Move = Cast<UBehMove>(RunBehavior(UBehMove::StaticClass(), false));
	if (!Move)
	{
		return nullptr;
	}
	Move->TargetLocation = TargetLocation;
	Move->AcceptanceRadius = AcceptanceRadius;
	Move->Ready();
	return Move;
}

UBehAnim* UBehavior::RunBehAnim(UAnimSequenceBase* Animation, bool bLooping, bool bResetPose)
{
	UBehAnim* Anim = Cast<UBehAnim>(RunBehavior(UBehAnim::StaticClass(), false));
	if (!Anim)
	{
		return nullptr;
	}
	Anim->Animation = Animation;
	Anim->bLooping = bLooping;
	Anim->bResetPose = bResetPose;
	Anim->Ready();
	return Anim;
}
