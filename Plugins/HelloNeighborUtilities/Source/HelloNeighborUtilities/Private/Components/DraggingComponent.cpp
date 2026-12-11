#include "Components/DraggingComponent.h"

#include "Core/HNLog.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

UDraggingComponent::UDraggingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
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

	Dragger = NewDragger;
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
		if (bIgnoreDraggerCollision)
		{
			Body->IgnoreActorWhenMoving(NewDragger, true);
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
		if (IsValid(Old))
		{
			Body->IgnoreActorWhenMoving(Old, false);
		}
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

void UDraggingComponent::MoveSolid(const FVector& Delta)
{
	AActor* Owner = GetOwner();
	if (Delta.IsNearlyZero(0.01f))
	{
		return;
	}

	const FVector Start = Owner->GetActorLocation();
	FHitResult Hit;
	Owner->SetActorLocation(Start + Delta, true, &Hit, ETeleportType::None);
	if (!Hit.bBlockingHit)
	{
		return;
	}
	const FVector Remaining = Delta * (1.f - Hit.Time);

	// Step over a low edge: up, forward, down.
	if (MaxStepHeight > 0.f)
	{
		const FVector Here = Owner->GetActorLocation();
		FHitResult UpHit, ForwardHit, DownHit;
		Owner->SetActorLocation(Here + FVector(0.f, 0.f, MaxStepHeight), true, &UpHit, ETeleportType::None);
		Owner->SetActorLocation(Owner->GetActorLocation() + Remaining, true, &ForwardHit, ETeleportType::None);
		if (!ForwardHit.bBlockingHit)
		{
			Owner->SetActorLocation(Owner->GetActorLocation() - FVector(0.f, 0.f, MaxStepHeight), true, &DownHit, ETeleportType::None);
			return;
		}
		Owner->SetActorLocation(Here, false, nullptr, ETeleportType::None);
	}

	// Slide along what is in the way.
	const FVector Slide = FVector::VectorPlaneProject(Remaining, Hit.Normal);
	if (!Slide.IsNearlyZero(0.01f))
	{
		FHitResult SlideHit;
		Owner->SetActorLocation(Owner->GetActorLocation() + Slide, true, &SlideHit, ETeleportType::None);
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

	const FVector Desired = Master->GetActorLocation() + GrabOffset;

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
			Owner->SetActorLocation(Owner->GetActorLocation() + FVector(0.f, 0.f, VerticalSpeed * DeltaTime), true, &Hit, ETeleportType::None);
			if (Hit.bBlockingHit)
			{
				VerticalSpeed = 0.f;
			}
		}

		if (bPullDraggerBack)
		{
			FVector Error = Owner->GetActorLocation() - Desired;
			Error.Z = 0.f;
			if (Error.Size2D() > 1.f)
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
