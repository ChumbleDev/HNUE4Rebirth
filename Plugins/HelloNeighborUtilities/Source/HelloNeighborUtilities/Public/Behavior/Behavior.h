// Behavior system: a recreation of the task system used by Hello Neighbor.
// Based on ShatalovBehavior by XenFFly (MIT License, see Source/HelloNeighborUtilities/Private/Behavior/LICENSE-ShatalovBehavior.txt),
// which in turn recreates the task system by Anton Shatalov. Ported into this plugin: no custom GameInstance/Actor needed,
// use a Behavior Component on any Actor.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTask.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Behavior.generated.h"

class UBehavior;
class UBehMove;
class UBehAnim;
class UAnimSequenceBase;

HELLONEIGHBORUTILITIES_API DECLARE_LOG_CATEGORY_EXTERN(LogBehavior, Log, All);

UENUM(BlueprintType)
enum class EBehaviorType : uint8
{
	Default UMETA(DisplayName = "Default", ToolTip = "Default task. Runs as the child of the task that started it."),
	Parallel UMETA(DisplayName = "Parallel", ToolTip = "Parallel task, runs separately from the main chain."),
	Base UMETA(DisplayName = "Base", ToolTip = "A task that contains a list of Default tasks and picks from them at random (by weight).")
};

UENUM(BlueprintType)
enum class EBehaviorResult : uint8
{
	Success UMETA(ToolTip = "Task executed successfully."),
	Failed UMETA(ToolTip = "Failed while executing task."),
	Skipped UMETA(ToolTip = "Task was skipped.")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBehaviorFinished, EBehaviorResult, Result, FString, FailedCode);

USTRUCT(BlueprintType)
struct FDelayedBehavior
{
	GENERATED_BODY()

	UPROPERTY()
	UBehavior* Behavior = nullptr;

	UPROPERTY()
	float Time = 0.f;

	FDelayedBehavior() {}
	FDelayedBehavior(UBehavior* InBehavior, float InTime) : Behavior(InBehavior), Time(InTime) {}
};

/** One entry of a Base behavior's random list. */
USTRUCT(BlueprintType)
struct FBehaviorData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	TSubclassOf<UBehavior> Behavior;

	/** Do this Behavior at most N times per stage. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	int32 MaxPerStage = 0;

	/** Chance weight when the base picks a task. Higher = more likely. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	float RandomWeight = 0.5f;

	/** Seconds before this Behavior can be picked again after it finished. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	float Cooldown = 0.f;

	/** Repeat the Behavior a random number of times, at most N. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	int32 MaxRandRepeat = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Behavior")
	int32 CurrentPerStage = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Behavior")
	float CurrentCooldown = 0.f;

	FBehaviorData() {}

	FBehaviorData(TSubclassOf<UBehavior> InBehavior, int32 InMaxPerStage, float InRandomWeight, float InCooldown, int32 InMaxRandRepeat)
		: Behavior(InBehavior), MaxPerStage(InMaxPerStage), RandomWeight(InRandomWeight), Cooldown(InCooldown), MaxRandRepeat(InMaxRandRepeat)
	{
	}
};

/**
 * A Behavior is one task of an AI (walk somewhere, wait, play an animation, search a room...).
 * Behaviors form a chain: the root behavior (owned by the Behavior Component) -> a Base behavior that picks tasks at
 * random -> the task it picked -> that task's sub-tasks... A task's priority decides if a new task replaces the running
 * one (lower number = higher priority; equal or higher priority replaces) or waits in the queue.
 *
 * Create your own by making a Blueprint class with parent "Behavior" (or a C++ subclass). Add a "Behavior Component"
 * to the Actor to run them.
 */
UCLASS(Blueprintable, HideFunctions = (EndTask), meta = (ShortTooltip = "A task of the Hello Neighbor style AI task system."))
class HELLONEIGHBORUTILITIES_API UBehavior : public UGameplayTask
{
	GENERATED_BODY()

public:
	UBehavior(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
	EBehaviorType Type = EBehaviorType::Default;

	/**
	 * Lower number = higher priority. If the new task's priority is higher or equal to the running child's, the old
	 * task is finished and the new one starts. Otherwise the new task waits in the queue.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
	uint8 Priority = 127;

	/** Only one instance of this class may run per owner behavior at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
	bool bOneInstance = false;

	/** (Type = Base) The tasks this Base behavior chooses from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Base", meta = (EditCondition = "Type==EBehaviorType::Base"))
	TArray<FBehaviorData> Behaviors;

	UPROPERTY(BlueprintReadOnly, Category = "Behavior")
	bool bIsFinishing = false;

	/** Called when this behavior finishes. */
	UPROPERTY(BlueprintAssignable, Category = "Behavior")
	FOnBehaviorFinished OnFinishBehavior;

	// ---- UGameplayTask ------------------------------------------------------------------------------------
	virtual void TickTask(float DeltaTime) override;
	virtual void Activate() override;
	virtual void OnDestroy(bool bInOwnerFinished) override;

	/** Makes this behavior the root of a chain owned by a Behavior Component (used by the component). */
	void InitAsRoot(IGameplayTaskOwnerInterface& InOwner) { InitTask(InOwner, Priority); }

	// ---- Events -------------------------------------------------------------------------------------------

	/** Called when the task starts. */
	UFUNCTION(BlueprintImplementableEvent, DisplayName = "Event Beh Start", Category = "Hello Neighbor|Behavior")
	void BehStart();

	/** Tick of this task. */
	UFUNCTION(BlueprintImplementableEvent, DisplayName = "Event Beh Tick", Category = "Hello Neighbor|Behavior")
	void BehTick(float DeltaTime);

	/** This behavior has finished. Unbind anything you bound in Beh Start here. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hello Neighbor|Behavior")
	void OnBehaviorFinished(EBehaviorResult Result, const FString& FailedCode);
	virtual void OnBehaviorFinished_Implementation(EBehaviorResult Result, const FString& FailedCode) {}

	/** A move task (Run Beh Move) started by a child has finished. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hello Neighbor|Behavior")
	void OnMoveCompleted(EPathFollowingResult::Type Result);
	virtual void OnMoveCompleted_Implementation(EPathFollowingResult::Type Result) {}

	/** A child behavior has finished. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hello Neighbor|Behavior")
	void OnChildBehaviorFinished(TSubclassOf<UBehavior> Behavior, EBehaviorResult Result, const FString& FailedCode);
	virtual void OnChildBehaviorFinished_Implementation(TSubclassOf<UBehavior> Behavior, EBehaviorResult Result, const FString& FailedCode) {}

	/** This task was interrupted from outside (Set Interrupted): wrap up quickly. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hello Neighbor|Behavior")
	void OnInterrupt();
	virtual void OnInterrupt_Implementation() {}

	// ---- Control ------------------------------------------------------------------------------------------

	/** Starts a child behavior (or queues it, depending on priorities). bReady = false lets you set properties first, then call Ready. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	UBehavior* RunBehavior(TSubclassOf<UBehavior> Behavior, bool bReady = true);

	/** Starts the behavior after Time seconds, once no child or queued task is active. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	UBehavior* RunDelayedBehavior(TSubclassOf<UBehavior> Behavior, float Time);

	/** Finishes this behavior (and its children) with a result and an optional failure code. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void FinishBehavior(EBehaviorResult Result, const FString& FailedCode = "");

	/** Marks the task interrupted and calls On Interrupt. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void SetInterrupted();

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	bool IsInterrupted() const { return bIsInterrupted; }

	/** While locked, this task and all its parents cannot finish. Finishing is postponed until unlocked. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void SetIsLocked(bool bLocked);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	bool IsLocked() const { return bIsLocked; }

	/** Starts the task if it is waiting for activation (use after Run Behavior with bReady = false). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void Ready();

	/** True while the task is still running (not finished and not destroyed). Check this in delegates/timers. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	bool IsBehaviorValid() const { return !IsFinished() && !IsPendingKill(); }

	// ---- Hierarchy ----------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	TArray<FString> GetDebugHierarchy();

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetParentBehavior() const;

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetChildBehavior() const;

	/** The first/root behavior of the chain: for "Root -> Main -> Action -> Anim" this is Root. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetBehaviorOwner() const;

	/** The Base behavior right after the root ("Main" in the example above), or none. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetBehaviorBase() const;

	/** The deepest behavior of the chain ("Anim" in the example above). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetLastBehavior();

	/** The behavior waiting in the queue, if any. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetBehaviorInQueue() const { return TaskQueue; }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior", DisplayName = "Is Owned By Tasks Component")
	bool BehaviorIsOwnedByTasksComponent() const { return IsOwnedByTasksComponent(); }

	/** Active parallel behaviors on the same Behavior Component. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	TArray<UBehavior*> GetParallelBehaviors() const;

	/** The AI Controller of the Pawn this behavior runs on. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	AAIController* GetAIController() const;

	/** Remember an actor this behavior is working with (a door, a chair...). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void SetUsedActor(AActor* ActorToUse) { UsedActor = ActorToUse; }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	AActor* GetUsedActor() const { return UsedActor; }

	// ---- Built-in tasks -----------------------------------------------------------------------------------

	/** Moves the Pawn to a location (AI Controller needed). Result arrives in On Move Completed of this behavior. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	UBehMove* RunBehMove(FVector TargetLocation, float AcceptanceRadius = 10.f);

	/** Plays an animation on the Character's mesh. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	UBehAnim* RunBehAnim(UAnimSequenceBase* Animation, bool bLooping, bool bResetPose = true);

	/**
	 * Timer that is cancelled safely: the lambda only runs while this behavior is still valid.
	 * Use it instead of a raw timer manager call.
	 */
	template <typename TLambda>
	void BehDelay(FTimerHandle& TimerHandle, TLambda&& Lambda, float DelayTime)
	{
		TWeakObjectPtr<UBehavior> WeakThis(this);
		GetWorld()->GetTimerManager().SetTimer(
			TimerHandle,
			[WeakThis, Lambda = std::forward<TLambda>(Lambda)]()
			{
				if (WeakThis.IsValid() && WeakThis.Get()->IsBehaviorValid())
				{
					Lambda();
				}
			},
			DelayTime,
			false);
	}

	/** Classes with Only One Instance that currently run under this (root) behavior. */
	UPROPERTY()
	TArray<TSubclassOf<UBehavior>> Instances;

private:
	void SelectBehavior();
	static bool CanExecuteBehavior(const FBehaviorData& Behavior);

	UPROPERTY()
	UBehavior* TaskQueue = nullptr;

	UPROPERTY()
	TArray<FDelayedBehavior> DelayedTasks;

	UPROPERTY()
	AActor* UsedActor = nullptr;

	bool bIsInterrupted = false;
	bool bIsLocked = false;
	bool bSelectingTask = false;
	bool bOwnedByBase = false;
	bool bNeedToFinish = false;

	int32 RepeatCount = 0;
	int32 MaxRandomRepeat = 0;
	int32 SelectedIndex = 0;

	EBehaviorResult FinishResult = EBehaviorResult::Skipped;
	FString FinishFailedCode;
};
