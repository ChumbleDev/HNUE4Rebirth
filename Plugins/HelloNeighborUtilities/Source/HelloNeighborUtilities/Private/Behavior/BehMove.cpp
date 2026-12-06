// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#include "Behavior/BehMove.h"

#include "Tasks/AITask_MoveTo.h"

UBehMove::UBehMove(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UBehMove::Activate()
{
	Super::Activate();

	AAIController* Controller = GetAIController();
	if (!IsValid(Controller))
	{
		UE_LOG(LogBehavior, Error, TEXT("BehMove: needs a Pawn with an AI Controller."));
		FinishBehavior(EBehaviorResult::Failed, "AIController_Error");
		return;
	}

	if (UBehavior* Parent = GetParentBehavior())
	{
		if (Parent->IsA(StaticClass()))
		{
			UE_LOG(LogBehavior, Error, TEXT("BehMove was started as a child of a BehMove."));
			FinishBehavior(EBehaviorResult::Failed, "RepeatBehMove");
			return;
		}
	}

	Controller->ReceiveMoveCompleted.AddDynamic(this, &UBehMove::OnMoveFinished);

	MoveTask = UAITask_MoveTo::AIMoveTo(
		Controller,
		TargetLocation,
		nullptr,
		AcceptanceRadius,
		EAIOptionFlag::Default, // StopOnOverlap
		EAIOptionFlag::Disable, // AcceptPartialPath
		true // bUsePathfinding
	);
	if (MoveTask)
	{
		MoveTask->ReadyForActivation();
	}
}

void UBehMove::OnBehaviorFinished_Implementation(EBehaviorResult Result, const FString& FailedCode)
{
	Super::OnBehaviorFinished_Implementation(Result, FailedCode);

	if (AAIController* Controller = GetAIController())
	{
		Controller->ReceiveMoveCompleted.RemoveDynamic(this, &UBehMove::OnMoveFinished);
	}

	if (IsValid(MoveTask))
	{
		MoveTask->EndTask();
	}
}

void UBehMove::OnMoveFinished(FAIRequestID RequestID, EPathFollowingResult::Type Result)
{
	if (!IsBehaviorValid())
	{
		return;
	}

	UBehavior* Parent = GetParentBehavior(); // read before finishing: the task is gone afterwards

	switch (Result)
	{
	case EPathFollowingResult::Success: FinishBehavior(EBehaviorResult::Success); break;
	case EPathFollowingResult::Blocked: FinishBehavior(EBehaviorResult::Failed, "Blocked"); break;
	case EPathFollowingResult::OffPath: FinishBehavior(EBehaviorResult::Failed, "OffPath"); break;
	case EPathFollowingResult::Aborted: FinishBehavior(EBehaviorResult::Failed, "Aborted"); break;
	case EPathFollowingResult::Invalid: FinishBehavior(EBehaviorResult::Failed, "Invalid"); break;
	default: break;
	}

	if (IsValid(Parent))
	{
		Parent->OnMoveCompleted(Result);
	}
}
