#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "HingeComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHingeAngleEvent, float, Angle, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHingeAngleReachedEvent, float, Angle);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHingeLimitEvent, bool, bMaxLimit, float, ImpactSpeed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHingeBlockedEvent, AActor*, Blocker);

/**
 * A hinge for doors, lids, gates, hatches, cabinet doors, levers... An original implementation, not tied to any mesh.
 *
 * Attach it to the thing that swings (the door mesh) and put the Hinge Component itself ON the hinge: its location is the
 * pivot and its Hinge Axis (in its own space, default Z = up) is the axis. The attach parent swings around it.
 *
 * It has no open / closed states, only an ANGLE (degrees from the pose you placed it in, 0 = as authored):
 *  - Set Angle snaps to an angle. Call it every frame from your own mover and the hinge just follows.
 *  - Move To Angle drives there with a motor (speed, acceleration) and fires On Angle Reached.
 *  - Push gives it angular velocity; it then swings freely with damping and friction, bounces off its limits,
 *    and stops when blocked by something solid. Characters walking into it push it (optional).
 * Nothing ticks while it is at rest.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Hinge Component"))
class HELLONEIGHBORUTILITIES_API UHingeComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHingeComponent();

	// ---- Hinge -------------------------------------------------------------------------------------------

	/** The axis it swings around, in this component's own space. Default Z (up) for an ordinary door. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hinge")
	FVector HingeAxis = FVector(0.f, 0.f, 1.f);

	/** The angle (degrees) it starts at, measured from the pose it was placed in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hinge")
	float StartAngle = 0.f;

	/** Keep the angle between Min Angle and Max Angle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits")
	bool bLimitAngle = true;

	/** Lowest angle (degrees). Negative = it can swing the other way from where it was placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (EditCondition = "bLimitAngle"))
	float MinAngle = -90.f;

	/** Highest angle (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (EditCondition = "bLimitAngle"))
	float MaxAngle = 90.f;

	/** How much speed is kept when it hits a limit while swinging freely. 0 = stops dead, 0.3 = a little bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Limits", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "bLimitAngle"))
	float LimitBounce = 0.15f;

	// ---- Swinging ----------------------------------------------------------------------------------------

	/** Free swinging slows down by this fraction per second (air / hinge drag). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swinging", meta = (ClampMin = "0"))
	float AngularDamping = 1.5f;

	/** Free swinging also loses this many degrees per second every second (hinge friction), so it comes to a stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swinging", meta = (ClampMin = "0"))
	float Friction = 15.f;

	// ---- Motor (Move To Angle) ---------------------------------------------------------------------------

	/** Top speed (degrees per second) of Move To Angle when you do not give one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motor", meta = (ClampMin = "0"))
	float MotorSpeed = 120.f;

	/** How quickly the motor reaches its speed (degrees per second, per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motor", meta = (ClampMin = "0"))
	float MotorAcceleration = 600.f;

	/** How strongly the motor slows down near its target (higher = brakes later, lower = longer ease-out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motor", meta = (ClampMin = "0.1"))
	float MotorGain = 5.f;

	/** The motor counts as arrived within this many degrees of its target (it then snaps there). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motor", meta = (ClampMin = "0.01"))
	float Tolerance = 0.25f;

	/** After arriving, the motor keeps holding the target (pushes are pushed back, like a latched door) instead of letting go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motor")
	bool bHoldTarget = false;

	// ---- Collision and pushing ---------------------------------------------------------------------------

	/** The swing stops when it would move into something solid that was not already touching it (a chair, a character). Needs the attach parent to be a primitive with collision. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Collision")
	bool bBlockedByCollision = true;

	/** Pawns (the player, the neighbor) walking into the door push it open, by their speed at the point they hit. Needs the door to block them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Collision")
	bool bPushedByCharacters = true;

	/** Scales how fast a walking pawn pushes it (1 = it keeps up with the pawn). A pawn push also cancels a running motor unless Hold Target is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Collision", meta = (ClampMin = "0", EditCondition = "bPushedByCharacters"))
	float PushStrength = 1.f;

	// ---- Events ------------------------------------------------------------------------------------------

	/** The angle changed. Delta is how much it changed this frame. */
	UPROPERTY(BlueprintAssignable, Category = "Hinge")
	FHingeAngleEvent OnAngleChanged;

	/** The motor reached the angle Move To Angle was given. */
	UPROPERTY(BlueprintAssignable, Category = "Hinge")
	FHingeAngleReachedEvent OnAngleReached;

	/** It came to rest (stopped swinging, and the motor is not running). */
	UPROPERTY(BlueprintAssignable, Category = "Hinge")
	FHingeAngleReachedEvent OnSettled;

	/** It hit its minimum or maximum angle. Impact Speed is degrees per second. */
	UPROPERTY(BlueprintAssignable, Category = "Hinge")
	FHingeLimitEvent OnLimitReached;

	/** Something solid is in the way. Fires once per obstruction. */
	UPROPERTY(BlueprintAssignable, Category = "Hinge")
	FHingeBlockedEvent OnBlocked;

	// ---- Control -----------------------------------------------------------------------------------------

	/** Snaps to an angle now (clamped to the limits), cancelling the motor and any swing. Call it every frame to drive the hinge from your own mover. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void SetAngle(float NewAngle, bool bStopMotion = true);

	/** Drives to an angle with the motor, then fires On Angle Reached. Speed 0 = Motor Speed. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void MoveToAngle(float TargetAngle, float Speed = 0.f);

	/** Moves to whichever of the two angles it is not at (the nearer one counts as "at"). One node for a door button. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void ToggleBetweenAngles(float AngleA, float AngleB, float Speed = 0.f);

	/** Stops the motor; it then swings freely with whatever speed it has. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void StopMotor();

	/** Stops the motor and all swinging right where it is. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void Stop();

	/** Adds angular speed (degrees per second, positive = increasing angle). It then swings freely. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void Push(float AngularSpeed);

	/** Pushes it so the door swings AWAY from a world location (someone standing there pushes it open). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void PushAwayFrom(FVector WorldLocation, float AngularSpeed);

	/** Pushes it so the door swings AWAY from an actor. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Hinge")
	void PushAwayFromActor(AActor* Pusher, float AngularSpeed);

	// ---- Queries -----------------------------------------------------------------------------------------

	/** The current angle in degrees (0 = the pose it was placed in). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	float GetAngle() const { return Angle; }

	/** The current angular speed in degrees per second. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	float GetAngularSpeed() const { return Velocity; }

	/** Where the angle is between Min Angle (0) and Max Angle (1). 0 if there are no limits. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	float GetAngleAlpha() const;

	/** True while the motor is driving (or holding) towards an angle. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	bool IsMotorActive() const { return bMotor; }

	/** The angle the motor is going to (only meaningful while the motor is active). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	float GetMotorTarget() const { return MotorTarget; }

	/** True while it is moving or driven. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	bool IsMoving() const { return bMotor || !FMath::IsNearlyZero(Velocity, 0.01f); }

	/** The component that swings (the attach parent). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Hinge")
	USceneComponent* GetHingeTarget() const { return Target.Get(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void OnTargetHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	FVector GetAxisWorld() const;
	FTransform RelativeAt(float AtAngle) const;
	AActor* FindBlocker(const FTransform& NewRelative) const;
	/** Moves the target to AtAngle. Returns false (and does not move) if something is in the way. */
	bool ApplyAngle(float AtAngle, bool bCheckBlocked);
	float SwingDirectionAwayFrom(const FVector& WorldLocation) const;
	float ClampAngle(float A) const;
	void Wake();

	TWeakObjectPtr<USceneComponent> Target;
	FTransform InitialRelative;
	FVector PivotParent = FVector::ZeroVector;
	FVector AxisParent = FVector::UpVector;
	bool bReady = false;

	float Angle = 0.f;
	float Velocity = 0.f;
	bool bMotor = false;
	float MotorTarget = 0.f;
	float MotorTopSpeed = 0.f;
	bool bBlocked = false;
	bool bArrivedFired = false;
};
