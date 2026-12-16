#include "Components/DraggingComponent.h"

#include "Core/HNLog.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "PhysicsEngine/BodySetup.h"

UDraggingComponent::UDraggingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// After movement and physics: the dragger's position is final for the frame (the character movement component ticks
	// separately from the character actor, so ticking earlier follows a stale position on some frames and jitters).
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UDraggingComponent* UDraggingComponent::GetDraggingComponent(AActor* Actor)
{
	return IsValid(Actor) ? Actor->FindComponentByClass<UDraggingComponent>() : nullptr;
}

UPrimitiveComponent* UDraggingComponent::GetBody() const
{
	if (const AActor* Owner = GetOwner())
	{
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
		{
			return Root;
		}
		return Owner->FindComponentByClass<UPrimitiveComponent>();
	}
	return nullptr;
}

bool UDraggingComponent::StartDrag(AActor* NewDragger)
{
	AActor* Owner = GetOwner();
	if (!bCanBeDragged || !IsValid(Owner) || !IsValid(NewDragger) || NewDragger == Owner)
	{
		return false;
	}
	if (Dragger.IsValid())
	{
		return Dragger.Get() == NewDragger;
	}
	// Standing on the actor, or airborne: the dragger would fall through it (they ignore each other while dragging).
	if (IsStandingOnOwner(NewDragger))
	{
		return false;
	}
	if (const ACharacter* Character = Cast<ACharacter>(NewDragger))
	{
		if (Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling())
		{
			return false;
		}
	}

	Dragger = NewDragger;
	LastGroundedZ = NewDragger->GetActorLocation().Z;
	GrabOffset = Owner->GetActorLocation() - NewDragger->GetActorLocation();
	VerticalSpeed = 0.f;

	if (UPrimitiveComponent* Body = GetBody())
	{
		if (Body->Mobility != EComponentMobility::Movable)
		{
			UE_LOG(LogHNUtilities, Warning, TEXT("Dragging Component: '%s' is not Movable, it will not follow."), *GetNameSafe(Owner));
		}
		// A simulating body would fight us: take it over while dragged.
		bSavedSimulating = Body->IsSimulatingPhysics();
		if (bSavedSimulating)
		{
			Body->SetSimulatePhysics(false);
		}
	}
	if (bIgnoreDraggerCollision)
	{
		if (UPrimitiveComponent* DraggerBody = Cast<UPrimitiveComponent>(NewDragger->GetRootComponent()))
		{
			DraggerBody->IgnoreActorWhenMoving(Owner, true);
		}
	}
	if (ACharacter* Character = Cast<ACharacter>(NewDragger))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			SavedWalkSpeed = Movement->MaxWalkSpeed;
			if (DraggerWalkSpeed > 0.f)
			{
				Movement->MaxWalkSpeed = DraggerWalkSpeed;
			}
		}
	}

	// Follow after the dragger has moved this frame.
	AddTickPrerequisiteActor(NewDragger);
	SetComponentTickEnabled(true);
	OnDragStarted.Broadcast(NewDragger);
	return true;
}

void UDraggingComponent::StopDrag()
{
	AActor* Old = Dragger.Get();
	if (!Dragger.IsValid() && !bSavedSimulating)
	{
		return;
	}
	Dragger.Reset();
	SetComponentTickEnabled(false);

	AActor* Owner = GetOwner();
	if (IsValid(Old))
	{
		RemoveTickPrerequisiteActor(Old);
		if (ACharacter* Character = Cast<ACharacter>(Old))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				if (DraggerWalkSpeed > 0.f)
				{
					Movement->MaxWalkSpeed = SavedWalkSpeed;
				}
			}
		}
		if (IsValid(Owner))
		{
			if (UPrimitiveComponent* DraggerBody = Cast<UPrimitiveComponent>(Old->GetRootComponent()))
			{
				DraggerBody->IgnoreActorWhenMoving(Owner, false);
			}
		}
	}
	if (UPrimitiveComponent* Body = GetBody())
	{
		if (bSavedSimulating)
		{
			Body->SetSimulatePhysics(true);
		}
	}
	bSavedSimulating = false;
	OnDragEnded.Broadcast(Old);
}

void UDraggingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopDrag();
	Super::EndPlay(EndPlayReason);
}

bool UDraggingComponent::IsStandingOnOwner(const AActor* Other) const
{
	const AActor* Owner = GetOwner();
	if (!IsValid(Other) || !IsValid(Owner))
	{
		return false;
	}
	if (const ACharacter* Character = Cast<ACharacter>(Other))
	{
		if (const UPrimitiveComponent* Base = Character->GetMovementBase())
		{
			if (Base->GetOwner() == Owner)
			{
				return true;
			}
		}
	}
	// Also: feet at or above the top of the actor and over it.
	FVector OwnerOrigin, OwnerExtent, OtherOrigin, OtherExtent;
	Owner->GetActorBounds(true, OwnerOrigin, OwnerExtent);
	Other->GetActorBounds(true, OtherOrigin, OtherExtent);
	const bool bAbove = OtherOrigin.Z - OtherExtent.Z >= OwnerOrigin.Z + OwnerExtent.Z - 10.f;
	const bool bOver = FMath::Abs(OtherOrigin.X - OwnerOrigin.X) < OtherExtent.X + OwnerExtent.X
		&& FMath::Abs(OtherOrigin.Y - OwnerOrigin.Y) < OtherExtent.Y + OwnerExtent.Y;
	return bAbove && bOver;
}

float UDraggingComponent::SweepMove(const FVector& Delta, FHitResult& OutHit)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	OutHit = FHitResult();
	if (!World || Delta.IsNearlyZero(0.001f))
	{
		return 1.f;
	}

	// Sweep EVERY solid part of the actor. (Moving the actor with a sweep only tests its root component, which is
	// usually just a scene root, so nothing would ever block it.)
	// The box is a little smaller than the mesh, so resting on the floor or touching a wall is not a hit.
	const float BoundsShrink = 0.5f;
	FComponentQueryParams Params(SCENE_QUERY_STAT(DraggingSweep), Owner);
	Params.AddIgnoredActor(Owner);
	if (AActor* Master = Dragger.Get())
	{
		Params.AddIgnoredActor(Master);
	}

	float MinTime = 1.f;
	TArray<UPrimitiveComponent*> Parts;
	Owner->GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (!IsValid(Part) || !Part->IsRegistered() || Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			|| Part->GetCollisionEnabled() == ECollisionEnabled::PhysicsOnly)
		{
			continue;
		}
		TArray<FHitResult> Hits;
		UBodySetup* Setup = Part->GetBodySetup();
		const bool bHasShapes = Setup && Setup->AggGeom.GetElementCount() > 0 && Setup->CollisionTraceFlag != CTF_UseComplexAsSimple;
		if (!bUseBoundsForCollision && bHasShapes)
		{
			const FVector From = Part->GetComponentLocation();
			World->ComponentSweepMulti(Hits, Part, From, From + Delta, Part->GetComponentQuat(), Params);
		}
		else
		{
			// Box around the part (its own shapes may be missing or unsweepable, e.g. complex-only collision).
			const FBoxSphereBounds LocalBounds = Part->CalcBounds(FTransform::Identity);
			const FTransform PartTransform = Part->GetComponentTransform();
			const FVector Center = PartTransform.TransformPosition(LocalBounds.Origin);
			const FVector Extent = (LocalBounds.BoxExtent * PartTransform.GetScale3D().GetAbs() - FVector(BoundsShrink)).ComponentMax(FVector(0.5f));
			FCollisionQueryParams QueryParams;
			FCollisionResponseParams ResponseParams;
			Part->InitSweepCollisionParams(QueryParams, ResponseParams);
			QueryParams.AddIgnoredActor(Owner);
			if (AActor* Master = Dragger.Get())
			{
				QueryParams.AddIgnoredActor(Master);
			}
			World->SweepMultiByChannel(Hits, Center, Center + Delta, PartTransform.GetRotation(), Part->GetCollisionObjectType(),
				FCollisionShape::MakeBox(Extent), QueryParams, ResponseParams);
		}
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bBlockingHit)
			{
				continue;
			}
			// Touching or moving away from a surface (resting on the floor, sliding along a wall) is not a block.
			if (!Hit.bStartPenetrating && FVector::DotProduct(Delta, Hit.ImpactNormal) >= -KINDA_SMALL_NUMBER)
			{
				continue;
			}
			float Time = Hit.Time;
			if (Hit.bStartPenetrating)
			{
				// Already inside something: only stop if moving deeper in, let it move out.
				if (FVector::DotProduct(Delta, Hit.Normal) >= 0.f)
				{
					continue;
				}
				Time = 0.f;
			}
			if (Time < MinTime)
			{
				MinTime = Time;
				OutHit = Hit;
			}
		}
	}

	if (bDebugDragging && GEngine && OutHit.bBlockingHit)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 1.f, FColor::Red,
			FString::Printf(TEXT("Dragging blocked by %s.%s  time %.2f  startPenetrating %d  normal %s"),
				*GetNameSafe(OutHit.GetActor()), *GetNameSafe(OutHit.GetComponent()), MinTime, OutHit.bStartPenetrating ? 1 : 0, *OutHit.ImpactNormal.ToString()));
		DrawDebugLine(World, OutHit.ImpactPoint, OutHit.ImpactPoint + OutHit.ImpactNormal * 40.f, FColor::Red, false, 0.5f, 0, 1.5f);
		DrawDebugPoint(World, OutHit.ImpactPoint, 8.f, FColor::Yellow, false, 0.5f);
	}

	const float Skin = 0.1f / Delta.Size();
	const float Allowed = FMath::Max(0.f, MinTime - (MinTime < 1.f ? Skin : 0.f));
	if (Allowed > 0.f)
	{
		Owner->AddActorWorldOffset(Delta * Allowed, false, nullptr, ETeleportType::None);
	}
	return MinTime;
}

void UDraggingComponent::MoveSolid(const FVector& Delta)
{
	AActor* Owner = GetOwner();
	if (Delta.IsNearlyZero(0.01f))
	{
		return;
	}

	FHitResult Hit;
	const float Moved = SweepMove(Delta, Hit);
	if (Moved >= 1.f)
	{
		return;
	}
	const FVector Remaining = Delta * (1.f - Moved);

	// Step over a low edge: up, forward, down.
	if (MaxStepHeight > 0.f)
	{
		const FVector Here = Owner->GetActorLocation();
		const FVector Step(0.f, 0.f, MaxStepHeight);
		FHitResult StepHit;
		if (SweepMove(Step, StepHit) >= 1.f && SweepMove(Remaining, StepHit) >= 1.f)
		{
			SweepMove(-Step, StepHit);
			return;
		}
		Owner->SetActorLocation(Here, false, nullptr, ETeleportType::None);
	}

	// Slide along what is in the way.
	const FVector Slide = FVector::VectorPlaneProject(Remaining, Hit.Normal);
	if (!Slide.IsNearlyZero(0.01f))
	{
		FHitResult SlideHit;
		SweepMove(Slide, SlideHit);
	}
}

void UDraggingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	AActor* Master = Dragger.Get();
	if (!IsValid(Owner) || !IsValid(Master) || !bCanBeDragged)
	{
		StopDrag();
		return;
	}

	// Height the dragger counts as being at: its own, or (airborne, without Follow Dragger Jumps) where it last stood.
	float DraggerZ = Master->GetActorLocation().Z;
	if (!bFollowDraggerJumps)
	{
		const ACharacter* Character = Cast<ACharacter>(Master);
		const bool bAirborne = Character && Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
		if (bAirborne)
		{
			DraggerZ = LastGroundedZ;
		}
		else
		{
			LastGroundedZ = DraggerZ;
		}
	}
	FVector Desired = Master->GetActorLocation() + GrabOffset;
	Desired.Z = DraggerZ + GrabOffset.Z;

	if (bPhaseThroughOthers)
	{
		Owner->SetActorLocation(Desired, false, nullptr, ETeleportType::None);
	}
	else
	{
		FVector Target = Desired;
		if (bApplyGravity)
		{
			Target.Z = Owner->GetActorLocation().Z;
		}
		MoveSolid(Target - Owner->GetActorLocation());

		if (bApplyGravity)
		{
			const float Gravity = GetWorld() ? FMath::Abs(GetWorld()->GetGravityZ()) : 980.f;
			VerticalSpeed -= Gravity * DeltaTime;
			FHitResult Hit;
			if (SweepMove(FVector(0.f, 0.f, VerticalSpeed * DeltaTime), Hit) < 1.f)
			{
				VerticalSpeed = 0.f;
			}
		}

		if (bPullDraggerBack)
		{
			FVector Error = Owner->GetActorLocation() - Desired;
			Error.Z = 0.f;
			if (Error.Size2D() > 2.f)
			{
				// The actor could not follow: the dragger cannot go further either.
				Master->SetActorLocation(Master->GetActorLocation() + Error, true, nullptr, ETeleportType::None);
			}
		}
	}

	if (MaxDragDistance > 0.f && FVector::Dist(Owner->GetActorLocation(), Master->GetActorLocation()) > MaxDragDistance)
	{
		StopDrag();
	}
}
