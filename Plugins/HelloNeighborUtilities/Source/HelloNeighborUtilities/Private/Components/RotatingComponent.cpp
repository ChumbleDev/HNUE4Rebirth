#include "Components/RotatingComponent.h"

#include "Core/HNLog.h"
#include "GameFramework/Actor.h"

URotatingComponent::URotatingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bAutoActivate = false;
}

USceneComponent* URotatingComponent::ResolveTarget() const
{
	if (const AActor* Owner = GetOwner())
	{
		if (USceneComponent* Picked = Cast<USceneComponent>(TargetComponent.GetComponent(const_cast<AActor*>(Owner))))
		{
			return Picked;
		}
	}
	if (USceneComponent* Parent = GetAttachParent())
	{
		return Parent;
	}
	// No parent (this is the root, or not attached): turn ourselves.
	return const_cast<URotatingComponent*>(this);
}

USceneComponent* URotatingComponent::GetRotationTarget() const
{
	return ResolveTarget();
}

void URotatingComponent::BeginPlay()
{
	Super::BeginPlay();

	PrimaryComponentTick.TickInterval = TickInterval;
	PrimaryComponentTick.bTickEvenWhenPaused = bTickWhenPaused;

	if (USceneComponent* Target = ResolveTarget())
	{
		InitialRelativeTransform = Target->GetRelativeTransform();
		bHaveInitial = true;
	}

	if (bStartRotating)
	{
		StartRotation();
	}
}

void URotatingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bRotating = false;
	Super::EndPlay(EndPlayReason);
}

void URotatingComponent::SetTarget(USceneComponent* NewTarget)
{
	TargetComponent = FComponentReference();
	TargetComponent.OverrideComponent = NewTarget;

	if (USceneComponent* Target = ResolveTarget())
	{
		InitialRelativeTransform = Target->GetRelativeTransform();
		bHaveInitial = true;
	}
	// A sweep in progress belongs to the old target.
	bSweepActive = false;
	AppliedQuat = FQuat::Identity;
	if (bRotating && Mode == ERotatingMode::ToAngle)
	{
		StartSweep();
	}
}

// ---- Control ------------------------------------------------------------------------------------------------

void URotatingComponent::StartSweep()
{
	Elapsed = 0.f;
	AppliedQuat = FQuat::Identity;
	bSweepActive = true;
}

void URotatingComponent::StartRotation()
{
	USceneComponent* Target = ResolveTarget();
	if (!Target)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Rotating Component '%s': no target to rotate."), *GetNameSafe(this));
		return;
	}
	if (Target->Mobility != EComponentMobility::Movable)
	{
		UE_LOG(LogHNUtilities, Warning,
		       TEXT("Rotating Component '%s': target '%s' is not Movable, set its Mobility to Movable or it will not turn."),
		       *GetNameSafe(this), *GetNameSafe(Target));
	}

	const bool bWasRotating = bRotating && !bStopping;

	bStopping = false;
	TargetSpeed = SpeedMultiplier;
	if (!bRotating)
	{
		DelayLeft = StartDelay;
		CurrentSpeed = SpinUpTime > 0.f ? 0.f : TargetSpeed;
		CycleCount = 0;
	}
	bRotating = true;

	if (Mode == ERotatingMode::ToAngle && (!bSweepActive || (!bWasRotating && SpeedMultiplier > 0.f && SweepAlpha() >= 1.f)))
	{
		StartSweep();
	}

	SetComponentTickEnabled(true);
	if (!bWasRotating)
	{
		OnRotationStarted.Broadcast();
	}
}

void URotatingComponent::StopRotation(bool bSpinDown)
{
	if (!bRotating)
	{
		return;
	}
	if (bSpinDown && SpinDownTime > 0.f && CurrentSpeed != 0.f)
	{
		bStopping = true;
		TargetSpeed = 0.f;
		return;
	}
	Halt();
}

void URotatingComponent::Halt()
{
	const bool bWas = bRotating;
	bRotating = false;
	bStopping = false;
	CurrentSpeed = 0.f;
	SetComponentTickEnabled(false);
	if (bWas)
	{
		OnRotationStopped.Broadcast();
	}
}

void URotatingComponent::ResetRotation()
{
	Halt();
	bSweepActive = false;
	AppliedQuat = FQuat::Identity;
	Elapsed = 0.f;
	CycleCount = 0;
	if (bHaveInitial)
	{
		if (USceneComponent* Target = ResolveTarget())
		{
			Target->SetRelativeTransform(InitialRelativeTransform);
		}
	}
}

void URotatingComponent::SetRotating(bool bRotate, bool bSpinDown)
{
	if (bRotate)
	{
		StartRotation();
	}
	else
	{
		StopRotation(bSpinDown);
	}
}

void URotatingComponent::RotateBy(FRotator Angle, float Time, ERotatingEase Ease)
{
	Mode = ERotatingMode::ToAngle;
	LoopMode = ERotatingLoop::Once;
	TargetAngle = Angle;
	Duration = FMath::Max(0.f, Time);
	Easing = Ease;
	StartDelay = 0.f;

	if (bRotating)
	{
		StartSweep();
		bStopping = false;
		TargetSpeed = SpeedMultiplier;
		DelayLeft = 0.f;
	}
	else
	{
		bSweepActive = false;
		StartRotation();
		StartSweep();
	}
}

void URotatingComponent::PlayForward()
{
	Mode = ERotatingMode::ToAngle;
	SpeedMultiplier = FMath::Abs(SpeedMultiplier);
	StartRotation();
}

void URotatingComponent::PlayReverse()
{
	Mode = ERotatingMode::ToAngle;
	SpeedMultiplier = -FMath::Abs(SpeedMultiplier);
	StartRotation();
}

void URotatingComponent::ToggleDirection()
{
	Mode = ERotatingMode::ToAngle;
	if (bRotating && !bStopping)
	{
		SpeedMultiplier = -SpeedMultiplier;
		TargetSpeed = SpeedMultiplier;
		return;
	}
	if (bSweepActive && SweepAlpha() >= 1.f)
	{
		PlayReverse();
	}
	else
	{
		PlayForward();
	}
}

void URotatingComponent::SpinAt(FRotator NewRate)
{
	Mode = ERotatingMode::Continuous;
	RotationRate = NewRate;
	bSweepActive = false;
	if (bRotating)
	{
		bStopping = false;
		TargetSpeed = SpeedMultiplier;
	}
	else
	{
		StartRotation();
	}
}

void URotatingComponent::SetSweepProgress(float Alpha)
{
	USceneComponent* Target = ResolveTarget();
	if (!Target)
	{
		return;
	}
	if (Mode != ERotatingMode::ToAngle || !bSweepActive)
	{
		Mode = ERotatingMode::ToAngle;
		StartSweep();
	}
	Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
	Elapsed = Alpha * Duration;
	ApplySweepAlpha(Target, Alpha);
}

void URotatingComponent::SetSpeedMultiplier(float NewMultiplier)
{
	SpeedMultiplier = NewMultiplier;
	if (bRotating && !bStopping)
	{
		TargetSpeed = NewMultiplier;
		if (SpinUpTime <= 0.f && SpinDownTime <= 0.f)
		{
			CurrentSpeed = NewMultiplier;
		}
	}
}

// ---- Sweep maths ---------------------------------------------------------------------------------------------

float URotatingComponent::EaseAlpha(float Alpha) const
{
	Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
	switch (Easing)
	{
	case ERotatingEase::EaseIn:    return Alpha * Alpha;
	case ERotatingEase::EaseOut:   return 1.f - (1.f - Alpha) * (1.f - Alpha);
	case ERotatingEase::EaseInOut: return Alpha * Alpha * (3.f - 2.f * Alpha);
	default:                       return Alpha;
	}
}

/** Raw 0..1 position inside the sweep (ping-pong goes 0 -> 1 -> 0). */
float URotatingComponent::SweepAlpha() const
{
	if (Duration <= 0.f)
	{
		return 1.f;
	}
	if (LoopMode == ERotatingLoop::PingPong)
	{
		const float P = FMath::Clamp(Elapsed / Duration, 0.f, 2.f);
		return P <= 1.f ? P : 2.f - P;
	}
	return FMath::Clamp(Elapsed / Duration, 0.f, 1.f);
}

float URotatingComponent::GetSweepProgress() const
{
	return Mode == ERotatingMode::ToAngle ? EaseAlpha(SweepAlpha()) : 0.f;
}

void URotatingComponent::ApplyDelta(USceneComponent* Target, const FQuat& Delta) const
{
	if (Delta.IsIdentity(1e-8f))
	{
		return;
	}

	const bool bPivot = !PivotOffset.IsNearlyZero();
	const FVector PivotBefore = bPivot ? Target->GetComponentTransform().TransformPosition(PivotOffset) : FVector::ZeroVector;

	if (bLocalSpace)
	{
		Target->AddLocalRotation(Delta);
	}
	else
	{
		Target->AddWorldRotation(Delta);
	}

	if (bPivot)
	{
		const FVector PivotAfter = Target->GetComponentTransform().TransformPosition(PivotOffset);
		Target->AddWorldOffset(PivotBefore - PivotAfter);
	}
}

void URotatingComponent::ApplySweepAlpha(USceneComponent* Target, float Alpha)
{
	const FQuat Wanted = (TargetAngle * EaseAlpha(Alpha)).Quaternion();
	const FQuat Delta = bLocalSpace ? (AppliedQuat.Inverse() * Wanted) : (Wanted * AppliedQuat.Inverse());
	ApplyDelta(Target, Delta);
	AppliedQuat = Wanted;
}

// ---- Tick ----------------------------------------------------------------------------------------------------

void URotatingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bRotating)
	{
		return;
	}

	USceneComponent* Target = ResolveTarget();
	if (!Target || !IsValid(Target))
	{
		Halt();
		return;
	}

	// Start delay.
	if (DelayLeft > 0.f)
	{
		DelayLeft -= DeltaTime;
		if (DelayLeft > 0.f)
		{
			return;
		}
		DeltaTime = -DelayLeft; // the part of this tick that is past the delay
		DelayLeft = 0.f;
	}

	// Ease the speed towards its goal.
	if (CurrentSpeed != TargetSpeed)
	{
		const float RampTime = FMath::Abs(TargetSpeed) > FMath::Abs(CurrentSpeed) ? SpinUpTime : SpinDownTime;
		const float RatePerSecond = RampTime > 0.f ? 1.f / RampTime : 1.0e6f;
		CurrentSpeed = FMath::FInterpConstantTo(CurrentSpeed, TargetSpeed, DeltaTime, RatePerSecond);
	}

	if (Mode == ERotatingMode::Continuous)
	{
		ApplyDelta(Target, (RotationRate * (DeltaTime * CurrentSpeed)).Quaternion());
	}
	else
	{
		if (!bSweepActive)
		{
			StartSweep();
		}

		Elapsed += DeltaTime * CurrentSpeed;
		const float Span = LoopMode == ERotatingLoop::PingPong ? Duration * 2.f : Duration;

		bool bFinished = false;
		if (Span <= 0.f)
		{
			bFinished = true;
		}
		else if (LoopMode == ERotatingLoop::Once)
		{
			bFinished = Elapsed >= Span || Elapsed < 0.f;
		}
		else
		{
			// Loop / Ping-Pong: wrap (also backwards when the speed is negative).
			while (Elapsed >= Span)
			{
				Elapsed -= Span;
				OnCycleCompleted.Broadcast(++CycleCount);
			}
			while (Elapsed < 0.f)
			{
				Elapsed += Span;
				OnCycleCompleted.Broadcast(++CycleCount);
			}
		}

		if (bFinished)
		{
			const bool bAtStart = Elapsed < 0.f;
			ApplySweepAlpha(Target, bAtStart ? 0.f : 1.f);
			// Stay parked at the end that was reached, so Play Reverse / Toggle Direction can continue from there.
			Elapsed = bAtStart ? 0.f : Span;
			OnRotationFinished.Broadcast();
			Halt();
			return;
		}

		ApplySweepAlpha(Target, SweepAlpha());
	}

	if (bStopping && FMath::IsNearlyZero(CurrentSpeed, 1.0e-3f))
	{
		Halt();
	}
}
