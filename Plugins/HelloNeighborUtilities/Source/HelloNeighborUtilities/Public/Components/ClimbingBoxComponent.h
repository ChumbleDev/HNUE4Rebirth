#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "ClimbingBoxComponent.generated.h"

class ACharacter;

UENUM(BlueprintType)
enum class EClimbEndReason : uint8
{
	/** Reached the top of the box. */
	Top,
	/** Reached the bottom (the floor, or the bottom of the box). */
	Bottom,
	/** Jumped off. */
	Jump,
	/** Left the box some other way (walked, was moved or teleported out). */
	LeftBox,
	/** Released by Release Climb. */
	Released,
	/** The character or this component went away. */
	Interrupted
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FClimbStartedEvent, ACharacter*, Character);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FClimbEndedEvent, ACharacter*, Character, EClimbEndReason, Reason);

/**
 * A box that turns whatever it covers into something Characters can climb: ladders, vines, pipes, ropes, scaffolding,
 * cargo nets. The Hello Neighbor ladder, but as one reusable component instead of a special actor.
 *
 * A Character that walks into the box towards it grabs on, gets lined up with the box, and then moves up and down the
 * box's up axis (its blue Z axis, so tilted boxes make sloped climbs) while forward / back input is held. It lets go at the
 * ends (optionally placing the character at an exit point on top), or by jumping off.
 *
 * Size the box around the climbable part: its X axis is the climbing face (the red arrow points out of the front the
 * character climbs from). Only Characters are handled. Built for single player or the server.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Climbing Box Component"))
class HELLONEIGHBORUTILITIES_API UClimbingBoxComponent : public UBoxComponent
{
	GENERATED_BODY()

public:
	UClimbingBoxComponent();

	// ---- Grabbing ----------------------------------------------------------------------------------------

	/** Characters grab on by themselves when they walk into the box facing it. Off = only Grab Climb starts a climb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Grab")
	bool bAutoGrab = true;

	/** Can be climbed from the back as well as the front (the front is the +X side of the box). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Grab")
	bool bTwoSided = false;

	/** Auto grab: how much the character has to face the box, 0 (sideways is fine) to 1 (dead on). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Grab", meta = (ClampMin = "0", ClampMax = "1"))
	float GrabFacingThreshold = 0.3f;

	/** Seconds after letting go before the same character can grab this box again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Grab", meta = (ClampMin = "0"))
	float RegrabCooldown = 0.5f;

	/** If not empty, only Characters with this Actor Tag can climb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Grab")
	FName RequiredActorTag;

	// ---- Climbing ----------------------------------------------------------------------------------------

	/** Centimetres per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing", meta = (ClampMin = "0"))
	float ClimbSpeed = 150.f;

	/** How far in front of the box's centre line the character hangs (along the box's X axis, away from the climbing face is negative). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing")
	float HoldDistance = 0.f;

	/** How fast (cm/s) the character is pulled onto the climbing line when it grabs on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing", meta = (ClampMin = "0"))
	float SnapSpeed = 400.f;

	/** Turn the character to face the box while it climbs (skipped if the character already follows the camera's yaw). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing")
	bool bFaceBox = true;

	/** Turn speed (degrees per second) for Face Box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing", meta = (ClampMin = "0", EditCondition = "bFaceBox"))
	float TurnSpeed = 360.f;

	/** Move with the character's own movement input (forward = up). Off = you drive it with Set Climb Input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing")
	bool bUseMovementInput = true;

	// ---- Leaving -----------------------------------------------------------------------------------------

	/** Pressing Jump lets go and throws the character away from the box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit")
	bool bAllowJumpOff = true;

	/** Speed away from the box (along its front direction) when jumping off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit", meta = (ClampMin = "0", EditCondition = "bAllowJumpOff"))
	float JumpOffSpeed = 300.f;

	/** Upward speed when jumping off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit", meta = (ClampMin = "0", EditCondition = "bAllowJumpOff"))
	float JumpOffUpSpeed = 250.f;

	/** How far up the box (0 bottom, 1 top) counts as "the top" when moving up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit", meta = (ClampMin = "0", ClampMax = "1"))
	float TopExitPercent = 0.97f;

	/** How far down the box (0 bottom, 1 top) counts as "the bottom" when moving down. Hitting the floor also lets go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit", meta = (ClampMin = "0", ClampMax = "1"))
	float BottomExitPercent = 0.02f;

	/** At the top, put the character at Top Exit Offset (e.g. onto the roof). Off = just let go in place. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit")
	bool bMoveToTopExit = true;

	/** Where the character is placed when it climbs off the top, in the box's local space, relative to the centre of its top face. The character's feet land there. Negative X is behind the box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climbing|Exit", meta = (EditCondition = "bMoveToTopExit"))
	FVector TopExitOffset = FVector(-70.f, 0.f, 0.f);

	// ---- Events ------------------------------------------------------------------------------------------

	/** A character grabbed on. */
	UPROPERTY(BlueprintAssignable, Category = "Climbing")
	FClimbStartedEvent OnClimbStarted;

	/** A character let go, and why. */
	UPROPERTY(BlueprintAssignable, Category = "Climbing")
	FClimbEndedEvent OnClimbEnded;

	// ---- Control -----------------------------------------------------------------------------------------

	/** Makes the character grab on right now (from either side if Two Sided, else it must be on the front). Returns false if it can't. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Climbing")
	bool GrabClimb(ACharacter* Character);

	/** Lets the character go. With Launch it is thrown off like a jump, otherwise it just drops. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Climbing")
	void ReleaseClimb(ACharacter* Character, bool bLaunch = false);

	/** Lets everyone go. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Climbing")
	void ReleaseAll();

	/** When Use Movement Input is off: -1 (down) to 1 (up) for this character. Stays until set again. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Climbing")
	void SetClimbInput(ACharacter* Character, float Input);

	// ---- Queries -----------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Climbing")
	bool IsClimbing(const ACharacter* Character) const;

	/** True if anybody is climbing this box. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Climbing")
	bool HasClimbers() const { return Climbers.Num() > 0; }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Climbing")
	TArray<ACharacter*> GetClimbers() const;

	/** How far up the box the character is, 0 (bottom) to 1 (top). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Climbing")
	float GetClimbProgress(const ACharacter* Character) const;

	/** The speed the character is climbing at right now (negative = down). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Climbing")
	float GetClimbVelocity(const ACharacter* Character) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FClimber
	{
		TWeakObjectPtr<ACharacter> Character;
		FVector Normal = FVector::ForwardVector; // points from the box towards the side the character is on
		float ManualInput = 0.f;
		float Velocity = 0.f;
	};

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool CanClimb(const ACharacter* Character) const;
	bool WantsToGrab(const ACharacter* Character, FVector& OutNormal) const;
	FClimber* FindClimber(const ACharacter* Character);
	const FClimber* FindClimber(const ACharacter* Character) const;
	float ProgressOf(const ACharacter* Character) const;
	float ReadInput(const ACharacter* Character, const FClimber& Climber) const;
	void EndClimb(int32 Index, EClimbEndReason Reason, bool bLaunch);
	void UpdateTickState();

	TArray<FClimber> Climbers;
	TSet<TWeakObjectPtr<ACharacter>> Candidates;
	TMap<TWeakObjectPtr<ACharacter>, float> Cooldowns; // time (world seconds) when grabbing is allowed again
};
