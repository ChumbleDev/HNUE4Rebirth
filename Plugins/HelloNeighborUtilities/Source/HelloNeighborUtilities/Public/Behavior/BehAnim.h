// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#pragma once

#include "CoreMinimal.h"
#include "Behavior/Behavior.h"
#include "BehAnim.generated.h"

class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBehAnimFinished, UAnimSequenceBase*, Animation, bool, bFullPlayed);

/** Plays an animation on the Character's mesh and finishes when it ends (immediately never, if looping). */
UCLASS(DisplayName = "Beh Anim")
class HELLONEIGHBORUTILITIES_API UBehAnim : public UBehavior
{
	GENERATED_BODY()

public:
	virtual void Activate() override;
	virtual void OnBehaviorFinished_Implementation(EBehaviorResult Result, const FString& FailedCode) override;

	UPROPERTY(BlueprintAssignable, Category = "Animation")
	FOnBehAnimFinished OnAnimationFinished;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ExposeOnSpawn = "true"))
	UAnimSequenceBase* Animation = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ExposeOnSpawn = "true"))
	bool bLooping = false;

	/** Switch the mesh back to its Animation Blueprint when done. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ExposeOnSpawn = "true"))
	bool bResetPose = true;

private:
	UPROPERTY()
	ACharacter* AI = nullptr;

	bool bPlayed = false;
};
