#include "Components/ClimbingBoxComponent.h"

#include "Core/HNLog.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"

UClimbingBoxComponent::UClimbingBoxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	BoxExtent = FVector(30.f, 60.f, 150.f);
	ShapeColor = FColor(255, 160, 0);

	// Overlap pawns, nothing else.
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SetGenerateOverlapEvents(true);
	CanCharacterStepUpOn = ECB_No;
}

void UClimbingBoxComponent::BeginPlay()
{
	Super::BeginPlay();

	OnComponentBeginOverlap.AddDynamic(this, &UClimbingBoxComponent::HandleBeginOverlap);
	OnComponentEndOverlap.AddDynamic(this, &UClimbingBoxComponent::HandleEndOverlap);

	// Anybody already standing inside at the start.
	TArray<AActor*> Inside;
	GetOverlappingActors(Inside, ACharacter::StaticClass());
	for (AActor* Actor : Inside)
	{
		if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			Candidates.Add(Character);
		}
	}
	UpdateTickState();
}

void UClimbingBoxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	OnComponentBeginOverlap.RemoveAll(this);
	OnComponentEndOverlap.RemoveAll(this);
	while (Climbers.Num() > 0)
	{
		EndClimb(Climbers.Num() - 1, EClimbEndReason::Interrupted, false);
	}
	Candidates.Reset();
	Super::EndPlay(EndPlayReason);
}

// ---- Overlaps --------------------------------------------------------------------------------------------------

void UClimbingBoxComponent::HandleBeginOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (ACharacter* Character = Cast<ACharacter>(OtherActor))
	{
		Candidates.Add(Character);
		UpdateTickState();
	}
}

void UClimbingBoxComponent::HandleEndOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character)
	{
		return;
	}
	Candidates.Remove(Character);
	// A climber that leaves the box has run off its end (the capsule is fully out).
	for (int32 i = 0; i < Climbers.Num(); ++i)
	{
		if (Climbers[i].Character.Get() == Character)
		{
			EndClimb(i, EClimbEndReason::LeftBox, false);
			break;
		}
	}
	UpdateTickState();
}

void UClimbingBoxComponent::UpdateTickState()
{
	SetComponentTickEnabled(Climbers.Num() > 0 || Candidates.Num() > 0);
}

// ---- Helpers ---------------------------------------------------------------------------------------------------

UClimbingBoxComponent::FClimber* UClimbingBoxComponent::FindClimber(const ACharacter* Character)
{
	return Climbers.FindByPredicate([Character](const FClimber& C) { return C.Character.Get() == Character; });
}

const UClimbingBoxComponent::FClimber* UClimbingBoxComponent::FindClimber(const ACharacter* Character) const
{
	return Climbers.FindByPredicate([Character](const FClimber& C) { return C.Character.Get() == Character; });
}

bool UClimbingBoxComponent::CanClimb(const ACharacter* Character) const
{
	if (!IsValid(Character) || !Character->GetCharacterMovement() || FindClimber(Character))
	{
		return false;
	}
	if (!RequiredActorTag.IsNone() && !Character->ActorHasTag(RequiredActorTag))
	{
		return false;
	}
	if (const float* Until = Cooldowns.Find(const_cast<ACharacter*>(Character)))
	{
		if (GetWorld() && GetWorld()->GetTimeSeconds() < *Until)
		{
			return false;
		}
	}
	return true;
}

/** Which side of the box the character is on, and whether it may climb from there. */
static bool PickNormal(const UClimbingBoxComponent* Box, const ACharacter* Character, bool bTwoSided, FVector& OutNormal)
{
	const FVector Front = Box->GetForwardVector();
	const float Side = FVector::DotProduct(Character->GetActorLocation() - Box->GetComponentLocation(), Front);
	if (Side < 0.f && !bTwoSided)
	{
		return false;
	}
	OutNormal = Side >= 0.f ? Front : -Front;
	return true;
}

float UClimbingBoxComponent::ProgressOf(const ACharacter* Character) const
{
	const FVector Local = GetComponentTransform().InverseTransformPositionNoScale(Character->GetActorLocation());
	const float Height = GetScaledBoxExtent().Z * 2.f;
	return Height > KINDA_SMALL_NUMBER ? FMath::Clamp(Local.Z / Height + 0.5f, 0.f, 1.f) : 0.f;
}

float UClimbingBoxComponent::ReadInput(const ACharacter* Character, const FClimber& Climber) const
{
	if (!bUseMovementInput)
	{
		return FMath::Clamp(Climber.ManualInput, -1.f, 1.f);
	}
	FVector Input = Character->GetLastMovementInputVector();
	Input.Z = 0.f;
	if (Input.IsNearlyZero(0.01f))
	{
		return 0.f;
	}
	// "Forward" is where the player is looking (or where the character faces without a controller).
	const float Yaw = Character->GetController() ? Character->GetControlRotation().Yaw : Character->GetActorRotation().Yaw;
	const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
	return FMath::Clamp(FVector::DotProduct(Input, Forward), -1.f, 1.f);
}

bool UClimbingBoxComponent::WantsToGrab(const ACharacter* Character, FVector& OutNormal) const
{
	if (!PickNormal(this, Character, bTwoSided, OutNormal))
	{
		return false;
	}
	// Facing the box and pushing forward.
	const FVector Facing = Character->GetActorForwardVector();
	if (FVector::DotProduct(Facing, -OutNormal) < GrabFacingThreshold)
	{
		return false;
	}
	FVector Input = Character->GetLastMovementInputVector();
	Input.Z = 0.f;
	return !Input.IsNearlyZero(0.1f) && FVector::DotProduct(Input.GetSafeNormal(), -OutNormal) > 0.3f;
}

// ---- Control ---------------------------------------------------------------------------------------------------

bool UClimbingBoxComponent::GrabClimb(ACharacter* Character)
{
	if (!CanClimb(Character))
	{
		return false;
	}
	FVector Normal;
	if (!PickNormal(this, Character, bTwoSided, Normal))
	{
		return false;
	}

	FClimber& Climber = Climbers.AddDefaulted_GetRef();
	Climber.Character = Character;
	Climber.Normal = Normal;

	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		// Custom mode with no handler: the engine leaves the character alone and we move it ourselves below.
		Movement->SetMovementMode(MOVE_Custom, 0);
		// Run after the movement component so the input we read is this frame's.
		AddTickPrerequisiteComponent(Movement);
	}

	UpdateTickState();
	OnClimbStarted.Broadcast(Character);
	return true;
}

void UClimbingBoxComponent::EndClimb(int32 Index, EClimbEndReason Reason, bool bLaunch)
{
	if (!Climbers.IsValidIndex(Index))
	{
		return;
	}
	const FClimber Climber = Climbers[Index];
	Climbers.RemoveAt(Index);
	ACharacter* Character = Climber.Character.Get();

	if (IsValid(Character))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			RemoveTickPrerequisiteComponent(Movement);
			if (Reason != EClimbEndReason::Interrupted && Movement->MovementMode == MOVE_Custom)
			{
				Movement->SetMovementMode(MOVE_Falling);
			}
			if (bLaunch)
			{
				const FVector Impulse = Climber.Normal * JumpOffSpeed + FVector::UpVector * JumpOffUpSpeed;
				Character->LaunchCharacter(Impulse, true, true);
			}
		}
		if (UWorld* World = GetWorld())
		{
			Cooldowns.Add(Character, World->GetTimeSeconds() + RegrabCooldown);
		}
	}

	OnClimbEnded.Broadcast(Character, Reason);
	UpdateTickState();
}

void UClimbingBoxComponent::ReleaseClimb(ACharacter* Character, bool bLaunch)
{
	for (int32 i = 0; i < Climbers.Num(); ++i)
	{
		if (Climbers[i].Character.Get() == Character)
		{
			EndClimb(i, bLaunch ? EClimbEndReason::Jump : EClimbEndReason::Released, bLaunch);
			return;
		}
	}
}

void UClimbingBoxComponent::ReleaseAll()
{
	while (Climbers.Num() > 0)
	{
		EndClimb(Climbers.Num() - 1, EClimbEndReason::Released, false);
	}
}

void UClimbingBoxComponent::SetClimbInput(ACharacter* Character, float Input)
{
	if (FClimber* Climber = FindClimber(Character))
	{
		Climber->ManualInput = Input;
	}
}

// ---- Queries ---------------------------------------------------------------------------------------------------

bool UClimbingBoxComponent::IsClimbing(const ACharacter* Character) const
{
	return FindClimber(Character) != nullptr;
}

TArray<ACharacter*> UClimbingBoxComponent::GetClimbers() const
{
	TArray<ACharacter*> Out;
	for (const FClimber& C : Climbers)
	{
		if (ACharacter* Character = C.Character.Get())
		{
			Out.Add(Character);
		}
	}
	return Out;
}

float UClimbingBoxComponent::GetClimbProgress(const ACharacter* Character) const
{
	return IsValid(Character) ? ProgressOf(Character) : 0.f;
}

float UClimbingBoxComponent::GetClimbVelocity(const ACharacter* Character) const
{
	const FClimber* Climber = FindClimber(Character);
	return Climber ? Climber->Velocity : 0.f;
}

// ---- Tick ------------------------------------------------------------------------------------------------------

void UClimbingBoxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Grab: walkers that push into the box.
	if (bAutoGrab)
	{
		for (auto It = Candidates.CreateIterator(); It; ++It)
		{
			ACharacter* Character = It->Get();
			if (!IsValid(Character))
			{
				It.RemoveCurrent();
				continue;
			}
			FVector Normal;
			if (CanClimb(Character) && WantsToGrab(Character, Normal))
			{
				GrabClimb(Character);
			}
		}
	}

	const FVector Up = GetUpVector();

	for (int32 i = Climbers.Num() - 1; i >= 0; --i)
	{
		ACharacter* Character = Climbers[i].Character.Get();
		UCharacterMovementComponent* Movement = IsValid(Character) ? Character->GetCharacterMovement() : nullptr;
		if (!Movement)
		{
			EndClimb(i, EClimbEndReason::Interrupted, false);
			continue;
		}

		FClimber& Climber = Climbers[i];

		// Something else changed the movement mode (e.g. the game threw the character): let go.
		if (Movement->MovementMode != MOVE_Custom)
		{
			EndClimb(i, EClimbEndReason::Released, false);
			continue;
		}

		// Jump lets go.
		if (bAllowJumpOff && Character->bPressedJump)
		{
			Character->bPressedJump = false;
			EndClimb(i, EClimbEndReason::Jump, true);
			continue;
		}

		const float Input = ReadInput(Character, Climber);
		Climber.Velocity = Input * ClimbSpeed;

		// Step along the climb axis, and drift onto the climbing line.
		const FVector Location = Character->GetActorLocation();
		const FVector LineTarget = GetComponentLocation() + Climber.Normal * HoldDistance;
		FVector Lateral = LineTarget - Location;
		Lateral -= Up * FVector::DotProduct(Lateral, Up);
		const float MaxStep = SnapSpeed * DeltaTime;
		if (Lateral.SizeSquared() > FMath::Square(MaxStep))
		{
			Lateral = Lateral.GetSafeNormal() * MaxStep;
		}
		const FVector Delta = Up * (Climber.Velocity * DeltaTime) + Lateral;

		FQuat NewRotation = Character->GetActorQuat();
		if (bFaceBox && !Character->bUseControllerRotationYaw)
		{
			const FRotator Wanted = (-Climber.Normal).Rotation();
			const FRotator Current = Character->GetActorRotation();
			NewRotation = FRotator(0.f, FMath::FixedTurn(Current.Yaw, Wanted.Yaw, TurnSpeed * DeltaTime), 0.f).Quaternion();
		}

		FHitResult Hit;
		Movement->SafeMoveUpdatedComponent(Delta, NewRotation, true, Hit);
		if (Hit.IsValidBlockingHit())
		{
			static_cast<UMovementComponent*>(Movement)->SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
			// Walked down into the floor.
			if (Input < 0.f && Hit.ImpactNormal.Z > 0.7f)
			{
				EndClimb(i, EClimbEndReason::Bottom, false);
				continue;
			}
		}
		Movement->Velocity = FVector::ZeroVector;

		// Ends of the box.
		const float Progress = ProgressOf(Character);
		if (Input > 0.f && Progress >= TopExitPercent)
		{
			if (bMoveToTopExit)
			{
				const FVector TopCentre = GetComponentTransform().TransformPositionNoScale(FVector(0.f, 0.f, GetScaledBoxExtent().Z));
				const FVector Feet = TopCentre + GetComponentTransform().TransformVectorNoScale(TopExitOffset);
				const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
				Character->SetActorLocation(Feet + FVector(0.f, 0.f, HalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
			}
			EndClimb(i, EClimbEndReason::Top, false);
		}
		else if (Input < 0.f && Progress <= BottomExitPercent)
		{
			EndClimb(i, EClimbEndReason::Bottom, false);
		}
	}
}
