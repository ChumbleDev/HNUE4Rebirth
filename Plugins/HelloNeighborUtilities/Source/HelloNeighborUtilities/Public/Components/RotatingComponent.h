#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "RotatingComponent.generated.h"

class USceneComponent;

UENUM(BlueprintType)
enum class ERotatingMode : uint8
{
	/** Spins forever at Rotation Rate (degrees per second on each axis). */
	Continuous,
	/** Turns by Target Angle over Duration seconds, then stops, loops or ping-pongs (see Loop Mode). */
	ToAngle
};

UENUM(BlueprintType)
enum class ERotatingLoop : uint8
{
	/** One sweep, then finished. */
	Once,
	/** Sweeps again and again, jumping back to the start each time (seamless for a full 360 turn). */
	Loop,
	/** Goes there and back, forever. */
	PingPong
};

UENUM(BlueprintType)
enum class ERotatingEase : uint8
{
	Linear,
	EaseIn,
	EaseOut,
	EaseInOut
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRotatingEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRotatingCycleEvent, int32, CycleCount);

/**
 * Rotates another Scene Component: fans, windmills, doors, gears, radars, pickups, traps, platforms...
 * An original implementation: put it anywhere in an Actor and it turns the component it is attached to (or any
 * component you pick as Target Component). It is not tied to a mesh.
 *
 *  - Continuous mode spins at a rate per axis. ToAngle mode turns by an angle over a duration, with easing and
 *    Once / Loop / Ping-Pong.
 *  - Spin Up / Spin Down times ease the speed in and out, Speed Multiplier scales everything at run time.
 *  - Local or world space axes, an optional pivot point, a start delay, and a tick interval for cheap far-away props.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Rotating Component"))
class HELLONEIGHBORUTILITIES_API URotatingComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	URotatingComponent();

	// ---- Setup -------------------------------------------------------------------------------------------

	/** Which component turns. Leave empty to rotate the component this one is attached to (or this one, if it has no parent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (UseComponentPicker, AllowedClasses = "SceneComponent"))
	FComponentReference TargetComponent;

	/** Start rotating at Begin Play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	bool bStartRotating = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	ERotatingMode Mode = ERotatingMode::Continuous;

	/** Seconds to wait before rotation begins after it is started. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float StartDelay = 0.f;

	/** Rotate around the target's own axes (true) or the world's axes (false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	bool bLocalSpace = true;

	/** Rotate around this point instead of the target's origin. In the target's local space (0,0,0 = its origin). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	FVector PivotOffset = FVector::ZeroVector;

	// ---- Continuous --------------------------------------------------------------------------------------

	/** Degrees per second: Pitch (Y axis), Yaw (Z axis), Roll (X axis). Negative values turn the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuous", meta = (EditCondition = "Mode == ERotatingMode::Continuous"))
	FRotator RotationRate = FRotator(0.f, 90.f, 0.f);

	// ---- To Angle ----------------------------------------------------------------------------------------

	/** Total turn of one sweep, in degrees, from where the sweep started. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "To Angle", meta = (EditCondition = "Mode == ERotatingMode::ToAngle"))
	FRotator TargetAngle = FRotator(0.f, 90.f, 0.f);

	/** Seconds one sweep takes (at Speed Multiplier 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "To Angle", meta = (ClampMin = "0", EditCondition = "Mode == ERotatingMode::ToAngle"))
	float Duration = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "To Angle", meta = (EditCondition = "Mode == ERotatingMode::ToAngle"))
	ERotatingLoop LoopMode = ERotatingLoop::Once;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "To Angle", meta = (EditCondition = "Mode == ERotatingMode::ToAngle"))
	ERotatingEase Easing = ERotatingEase::EaseInOut;

	// ---- Speed -------------------------------------------------------------------------------------------

	/** Scales the speed of both modes. 0 = standing still, 2 = twice as fast, negative runs backwards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float SpeedMultiplier = 1.f;

	/** Seconds to reach full speed when started. 0 = instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float SpinUpTime = 0.f;

	/** Seconds to come to rest when stopped with "Spin Down". 0 = instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float SpinDownTime = 0.f;

	/** Seconds between updates. 0 = every frame. Raise it for far away or unimportant props. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (ClampMin = "0"))
	float TickInterval = 0.f;

	/** Keep rotating while the game is paused. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	bool bTickWhenPaused = false;

	// ---- Events ------------------------------------------------------------------------------------------

	/** Rotation was started (before the start delay). */
	UPROPERTY(BlueprintAssignable, Category = "Rotation")
	FRotatingEvent OnRotationStarted;

	/** Rotation came to a halt (stopped, spun down, or a Once sweep finished). */
	UPROPERTY(BlueprintAssignable, Category = "Rotation")
	FRotatingEvent OnRotationStopped;

	/** A Once sweep reached its end angle. Called before On Rotation Stopped. */
	UPROPERTY(BlueprintAssignable, Category = "Rotation")
	FRotatingEvent OnRotationFinished;

	/** A Loop or Ping-Pong sweep completed. Cycle Count is how many have completed since the rotation started. */
	UPROPERTY(BlueprintAssignable, Category = "Rotation")
	FRotatingCycleEvent OnCycleCompleted;

	// ---- Control -----------------------------------------------------------------------------------------

	/** Starts rotating, or resumes after Stop. A finished To Angle sweep starts over from the current angle. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void StartRotation();

	/** Stops rotating where it is. With Spin Down it eases to rest over Spin Down Time instead of halting instantly. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void StopRotation(bool bSpinDown = true);

	/** Stops and puts the target back to the transform it had at Begin Play. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void ResetRotation();

	/** Starts (or stops) in one call. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void SetRotating(bool bRotate, bool bSpinDown = true);

	/** Switches to To Angle mode and starts a fresh sweep of Angle degrees over Time seconds, once. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void RotateBy(FRotator Angle, float Time = 1.f, ERotatingEase Ease = ERotatingEase::EaseInOut);

	/** To Angle mode: runs the sweep towards the end angle (positive speed). Doors: open. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void PlayForward();

	/** To Angle mode: runs the sweep back towards the start angle (negative speed). Doors: close. Slows and turns around smoothly if already moving. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void PlayReverse();

	/** To Angle mode: reverses the direction if moving, else goes the way that is free (back if it sits at the end, forward otherwise). One node for a door button. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void ToggleDirection();

	/** Switches to Continuous mode at the given rate (degrees per second) and starts. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void SpinAt(FRotator NewRate);

	/**
	 * Puts a To Angle sweep at an exact point, 0 (start angle) to 1 (end angle), e.g. to drive a valve or lever
	 * from a puzzle value. It switches to To Angle mode. The sweep carries on from there if rotating, else it stays put.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void SetSweepProgress(float Alpha);

	/** Changes the speed. It eases there over Spin Up / Spin Down Time. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void SetSpeedMultiplier(float NewMultiplier);

	/** Picks which component turns (null = the one this is attached to). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Rotation")
	void SetTarget(USceneComponent* NewTarget);

	// ---- Queries -----------------------------------------------------------------------------------------

	/** The component that is being turned right now. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Rotation")
	USceneComponent* GetRotationTarget() const;

	/** True while started and not stopped (also during the start delay and while spinning down). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Rotation")
	bool IsRotating() const { return bRotating; }

	/** The speed multiplier right now (differs from Speed Multiplier while spinning up or down). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Rotation")
	float GetCurrentSpeed() const { return CurrentSpeed; }

	/** To Angle: how far through the current sweep it is, 0 to 1 (after easing: 0 at the start angle, 1 at the end). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Rotation")
	float GetSweepProgress() const;

	/** How many Loop / Ping-Pong sweeps have completed since the rotation started. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Rotation")
	int32 GetCycleCount() const { return CycleCount; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	USceneComponent* ResolveTarget() const;
	void ApplyDelta(USceneComponent* Target, const FQuat& Delta) const;
	void ApplySweepAlpha(USceneComponent* Target, float Alpha);
	float EaseAlpha(float Alpha) const;
	float SweepAlpha() const;
	void StartSweep();
	void Halt();

	bool bRotating = false;
	bool bStopping = false;
	bool bSweepActive = false;
	bool bHaveInitial = false;

	float CurrentSpeed = 0.f;
	float TargetSpeed = 0.f;
	float DelayLeft = 0.f;
	float Elapsed = 0.f;
	int32 CycleCount = 0;

	/** Rotation already applied by the current To Angle sweep (relative to where the sweep began). */
	FQuat AppliedQuat = FQuat::Identity;
	FTransform InitialRelativeTransform;
};
