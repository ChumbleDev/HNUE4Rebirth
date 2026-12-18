#include "Components/HingeComponent.h"

#include "Core/HNLog.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

UHingeComponent::UHingeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

FVector UHingeComponent::GetAxisWorld() const
{
	const FVector Axis = HingeAxis.IsNearlyZero() ? FVector::UpVector : HingeAxis.GetSafeNormal();
	return GetComponentQuat().RotateVector(Axis).GetSafeNormal();
}

float UHingeComponent::ClampAngle(float A) const
{
	return bLimitAngle ? FMath::Clamp(A, FMath::Min(MinAngle, MaxAngle), FMath::Max(MinAngle, MaxAngle)) : A;
}

float UHingeComponent::GetAngleAlpha() const
{
	if (!bLimitAngle || FMath::IsNearlyEqual(MinAngle, MaxAngle))
	{
		return 0.f;
	}
	return FMath::Clamp((Angle - MinAngle) / (MaxAngle - MinAngle), 0.f, 1.f);
}

void UHingeComponent::BeginPlay()
{
	Super::BeginPlay();

	USceneComponent* Parent = GetAttachParent();
	if (!Parent)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Hinge Component on '%s' is not attached to anything, so it has nothing to swing. Attach it to the door."), *GetNameSafe(GetOwner()));
		return;
	}
	Target = Parent;

	// Everything about the hinge is captured once, in the parent's space, so the angle is absolute and cannot drift.
	InitialRelative = Parent->GetRelativeTransform();
	const FTransform HingeInTarget = GetComponentTransform().GetRelativeTransform(Parent->GetComponentTransform());
	const FVector LocalAxis = HingeAxis.IsNearlyZero() ? FVector::UpVector : HingeAxis.GetSafeNormal();
	PivotParent = InitialRelative.TransformPosition(HingeInTarget.GetLocation());
	AxisParent = InitialRelative.TransformVectorNoScale(HingeInTarget.GetRotation().RotateVector(LocalAxis)).GetSafeNormal();
	bReady = true;

	if (bPushedByCharacters)
	{
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Parent))
		{
			Prim->OnComponentHit.AddDynamic(this, &UHingeComponent::OnTargetHit);
		}
	}

	if (!FMath::IsNearlyZero(StartAngle))
	{
		SetAngle(StartAngle);
	}
}

void UHingeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Target.Get()))
	{
		Prim->OnComponentHit.RemoveDynamic(this, &UHingeComponent::OnTargetHit);
	}
	Super::EndPlay(EndPlayReason);
}

FTransform UHingeComponent::RelativeAt(float AtAngle) const
{
	const FQuat Rot(AxisParent, FMath::DegreesToRadians(AtAngle));
	FTransform Result = InitialRelative;
	Result.SetLocation(PivotParent + Rot.RotateVector(InitialRelative.GetLocation() - PivotParent));
	Result.SetRotation((Rot * InitialRelative.GetRotation()).GetNormalized());
	return Result;
}

AActor* UHingeComponent::FindBlocker(const FTransform& NewRelative) const
{
	USceneComponent* Part = Target.Get();
	UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Part);
	UWorld* World = GetWorld();
	if (!Prim || !World || !Prim->IsCollisionEnabled())
	{
		return nullptr;
	}

	FTransform ParentWorld = FTransform::Identity;
	if (USceneComponent* Parent = Part->GetAttachParent())
	{
		ParentWorld = Parent->GetSocketTransform(Part->GetAttachSocketName());
	}
	const FTransform NewWorld = NewRelative * ParentWorld;

	FComponentQueryParams Params(SCENE_QUERY_STAT(HingeBlock), GetOwner());
	Params.AddIgnoredActor(GetOwner());
	TArray<FOverlapResult> Now, Next;
	World->ComponentOverlapMulti(Now, Prim, Prim->GetComponentLocation(), Prim->GetComponentQuat(), Params);
	World->ComponentOverlapMulti(Next, Prim, NewWorld.GetLocation(), NewWorld.GetRotation(), Params);
	for (const FOverlapResult& Overlap : Next)
	{
		if (!Overlap.bBlockingHit)
		{
			continue;
		}
		// Only things that are newly in the way count: a pawn already touching the door must not freeze it.
		bool bAlreadyThere = false;
		for (const FOverlapResult& Was : Now)
		{
			if (Was.Component == Overlap.Component)
			{
				bAlreadyThere = true;
				break;
			}
		}
		if (!bAlreadyThere)
		{
			return Overlap.GetActor();
		}
	}
	return nullptr;
}

bool UHingeComponent::ApplyAngle(float AtAngle, bool bCheckBlocked)
{
	USceneComponent* Part = Target.Get();
	if (!bReady || !Part)
	{
		return false;
	}
	const FTransform NewRelative = RelativeAt(AtAngle);
	if (bCheckBlocked && bBlockedByCollision && !FMath::IsNearlyEqual(AtAngle, Angle))
	{
		if (AActor* Blocker = FindBlocker(NewRelative))
		{
			if (!bBlocked)
			{
				bBlocked = true;
				OnBlocked.Broadcast(Blocker);
			}
			return false;
		}
	}
	bBlocked = false;
	Part->SetRelativeLocationAndRotation(NewRelative.GetLocation(), NewRelative.GetRotation(), false, nullptr, ETeleportType::None);
	const float Old = Angle;
	Angle = AtAngle;
	if (!FMath::IsNearlyEqual(Old, Angle, 0.0001f))
	{
		OnAngleChanged.Broadcast(Angle, Angle - Old);
	}
	return true;
}

void UHingeComponent::Wake()
{
	if (bReady)
	{
		SetComponentTickEnabled(true);
	}
}

void UHingeComponent::SetAngle(float NewAngle, bool bStopMotion)
{
	if (bStopMotion)
	{
		bMotor = false;
		Velocity = 0.f;
	}
	ApplyAngle(ClampAngle(NewAngle), false);
}

void UHingeComponent::MoveToAngle(float TargetAngle, float Speed)
{
	MotorTarget = ClampAngle(TargetAngle);
	MotorTopSpeed = Speed > 0.f ? Speed : MotorSpeed;
	bMotor = true;
	bArrivedFired = false;
	Wake();
}

void UHingeComponent::ToggleBetweenAngles(float AngleA, float AngleB, float Speed)
{
	// Where it is going counts when the motor is running, so the button works in the middle of a swing.
	const float Reference = bMotor ? MotorTarget : Angle;
	const bool bNearerA = FMath::Abs(Reference - AngleA) <= FMath::Abs(Reference - AngleB);
	MoveToAngle(bNearerA ? AngleB : AngleA, Speed);
}

void UHingeComponent::StopMotor()
{
	bMotor = false;
	Wake();
}

void UHingeComponent::Stop()
{
	bMotor = false;
	Velocity = 0.f;
}

void UHingeComponent::Push(float AngularSpeed)
{
	Velocity += AngularSpeed;
	Wake();
}

float UHingeComponent::SwingDirectionAwayFrom(const FVector& WorldLocation) const
{
	const USceneComponent* Part = Target.Get();
	if (!Part)
	{
		return 1.f;
	}
	const FVector Axis = GetAxisWorld();
	const FVector Point = Part->Bounds.Origin;
	FVector R = Point - GetComponentLocation();
	R -= Axis * FVector::DotProduct(R, Axis);
	// Tangent: the way the door's middle moves when the angle increases.
	const FVector Tangent = FVector::CrossProduct(Axis, R);
	return FVector::DotProduct(Tangent, Point - WorldLocation) >= 0.f ? 1.f : -1.f;
}

void UHingeComponent::PushAwayFrom(FVector WorldLocation, float AngularSpeed)
{
	Push(FMath::Abs(AngularSpeed) * SwingDirectionAwayFrom(WorldLocation));
}

void UHingeComponent::PushAwayFromActor(AActor* Pusher, float AngularSpeed)
{
	if (IsValid(Pusher))
	{
		PushAwayFrom(Pusher->GetActorLocation(), AngularSpeed);
	}
}

void UHingeComponent::OnTargetHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!bReady || !bPushedByCharacters || !Cast<APawn>(OtherActor))
	{
		return;
	}

	// How fast the door's surface would have to move, at the point of contact, to keep up with the pawn.
	const FVector Axis = GetAxisWorld();
	FVector R = Hit.ImpactPoint - GetComponentLocation();
	R -= Axis * FVector::DotProduct(R, Axis);
	const float Radius = R.Size();
	if (Radius < 5.f)
	{
		return;
	}
	const FVector Tangent = FVector::CrossProduct(Axis, R) / Radius;
	const float Speed = FMath::RadiansToDegrees(FVector::DotProduct(OtherActor->GetVelocity(), Tangent) / Radius) * PushStrength;
	if (FMath::Abs(Speed) < 1.f)
	{
		return;
	}
	Velocity = Speed > 0.f ? FMath::Max(Velocity, Speed) : FMath::Min(Velocity, Speed);
	if (!bHoldTarget)
	{
		bMotor = false;
	}
	Wake();
}

void UHingeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bReady)
	{
		SetComponentTickEnabled(false);
		return;
	}
	const float Dt = FMath::Min(DeltaTime, 0.05f);

	if (bMotor)
	{
		const float Error = MotorTarget - Angle;
		const float Desired = FMath::Clamp(Error * MotorGain, -MotorTopSpeed, MotorTopSpeed);
		Velocity = FMath::FInterpConstantTo(Velocity, Desired, Dt, MotorAcceleration);
	}
	else
	{
		Velocity = FMath::FInterpConstantTo(Velocity, 0.f, Dt, Friction);
		Velocity *= FMath::Exp(-AngularDamping * Dt);
	}

	float NewAngle = Angle + Velocity * Dt;

	// Limits.
	if (bLimitAngle)
	{
		const float Lo = FMath::Min(MinAngle, MaxAngle);
		const float Hi = FMath::Max(MinAngle, MaxAngle);
		if (NewAngle > Hi || NewAngle < Lo)
		{
			const bool bMax = NewAngle > Hi;
			const float Impact = FMath::Abs(Velocity);
			NewAngle = bMax ? Hi : Lo;
			Velocity = bMotor ? 0.f : -Velocity * LimitBounce;
			if (FMath::Abs(Velocity) < 8.f)
			{
				Velocity = 0.f;
			}
			if (Impact > 1.f)
			{
				OnLimitReached.Broadcast(bMax, Impact);
			}
		}
	}

	if (!ApplyAngle(NewAngle, true))
	{
		// Something is in the way: stop dead (the motor keeps pushing, call Stop Motor from On Blocked to give up).
		Velocity = 0.f;
	}

	// Motor arrival.
	if (bMotor && FMath::Abs(MotorTarget - Angle) <= Tolerance)
	{
		ApplyAngle(MotorTarget, false);
		Velocity = 0.f;
		const bool bHold = bHoldTarget;
		if (!bHold)
		{
			bMotor = false;
		}
		if (!bArrivedFired)
		{
			bArrivedFired = true;
			OnAngleReached.Broadcast(Angle);
		}
		if (!bHold)
		{
			OnSettled.Broadcast(Angle);
			SetComponentTickEnabled(false);
		}
		return;
	}

	// Free swing at rest.
	if (!bMotor && FMath::Abs(Velocity) < 0.5f)
	{
		Velocity = 0.f;
		OnSettled.Broadcast(Angle);
		SetComponentTickEnabled(false);
	}
}
