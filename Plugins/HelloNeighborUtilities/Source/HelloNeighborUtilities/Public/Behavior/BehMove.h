// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#pragma once

#include "CoreMinimal.h"
#include "Behavior/Behavior.h"
#include "BehMove.generated.h"

class UAITask_MoveTo;

/** Moves the Pawn to a location with the AI Controller's pathfinding, then finishes (Success/Failed). */
UCLASS(DisplayName = "Beh Move")
class HELLONEIGHBORUTILITIES_API UBehMove : public UBehavior
{
	GENERATED_BODY()

public:
	UBehMove(const FObjectInitializer& ObjectInitializer);

	virtual void Activate() override;
	virtual void OnBehaviorFinished_Implementation(EBehaviorResult Result, const FString& FailedCode) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move", meta = (ExposeOnSpawn = "true"))
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move", meta = (ExposeOnSpawn = "true"))
	float AcceptanceRadius = 50.f;

	UFUNCTION()
	void OnMoveFinished(FAIRequestID RequestID, EPathFollowingResult::Type Result);

private:
	UPROPERTY()
	UAITask_MoveTo* MoveTask = nullptr;
};
