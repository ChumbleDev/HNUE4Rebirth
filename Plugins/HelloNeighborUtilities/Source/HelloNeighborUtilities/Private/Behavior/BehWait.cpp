// Based on ShatalovBehavior by XenFFly (MIT), see LICENSE-ShatalovBehavior.txt.

#include "Behavior/BehWait.h"

void UBehWait::Activate()
{
	Super::Activate();

	BehDelay(TimerHandle, [this]()
	{
		FinishBehavior(EBehaviorResult::Success);
	}, WaitTime);
}
