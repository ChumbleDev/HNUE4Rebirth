// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#include "Behavior/BehAnim.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

void UBehAnim::Activate()
{
	Super::Activate();

	if (!Animation)
	{
		FinishBehavior(EBehaviorResult::Failed, "AnimNotSelected");
		return;
	}

	AI = Cast<ACharacter>(GetOwnerActor());
	if (!IsValid(AI) || !AI->GetMesh())
	{
		FinishBehavior(EBehaviorResult::Failed, "FindAI_Invalid");
		return;
	}

	AI->GetMesh()->PlayAnimation(Animation, bLooping);

	if (!bLooping)
	{
		FTimerHandle TimerHandle;
		BehDelay(TimerHandle, [this]()
		{
			if (!IsValid(AI))
			{
				return;
			}
			if (bResetPose && AI->GetMesh())
			{
				AI->GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			}

			bPlayed = true;
			OnAnimationFinished.Broadcast(Animation, bPlayed);

			if (!bIsFinishing)
			{
				FinishBehavior(EBehaviorResult::Success);
			}
		}, Animation->GetPlayLength());
	}
}

void UBehAnim::OnBehaviorFinished_Implementation(EBehaviorResult Result, const FString& FailedCode)
{
	Super::OnBehaviorFinished_Implementation(Result, FailedCode);

	if (bResetPose && IsValid(AI) && AI->GetMesh())
	{
		AI->GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	}

	if (!bPlayed)
	{
		OnAnimationFinished.Broadcast(Animation, false);
	}
}
