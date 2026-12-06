// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#pragma once

#include "CoreMinimal.h"
#include "Behavior/Behavior.h"
#include "BehWait.generated.h"

/** Waits WaitTime seconds, then finishes with Success. */
UCLASS(DisplayName = "Beh Wait")
class HELLONEIGHBORUTILITIES_API UBehWait : public UBehavior
{
	GENERATED_BODY()

public:
	virtual void Activate() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wait", meta = (ExposeOnSpawn = "true"))
	float WaitTime = 5.f;

protected:
	FTimerHandle TimerHandle;
};
