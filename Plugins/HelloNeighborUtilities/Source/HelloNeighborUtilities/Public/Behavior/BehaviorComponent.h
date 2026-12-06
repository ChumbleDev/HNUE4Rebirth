#pragma once

#include "CoreMinimal.h"
#include "GameplayTasksComponent.h"
#include "Behavior/Behavior.h"
#include "BehaviorComponent.generated.h"

/**
 * Add this component to ANY Actor (a Character with an AI Controller for movement tasks) to run Behaviors on it.
 * It replaces the owner Actor class of the original system: nothing has to inherit from a special Actor.
 *
 * At Begin Play it creates the root behavior and (if set) starts "Start Behavior" under it, which is normally a
 * Base behavior that picks the AI's tasks at random. When the Actor ends play the root behavior is finished, which
 * cleans up every task below it.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Behavior Component"))
class HELLONEIGHBORUTILITIES_API UBehaviorComponent : public UGameplayTasksComponent
{
	GENERATED_BODY()

public:
	UBehaviorComponent(const FObjectInitializer& ObjectInitializer);

	/** Start the root behavior automatically at Begin Play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	bool bAutoStart = true;

	/** Class of the root behavior (the "Core" of the chain). The plain Behavior class is fine for nearly everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	TSubclassOf<UBehavior> RootBehaviorClass;

	/** Behavior started under the root as soon as it exists (usually a Base behavior with a list of tasks). Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	TSubclassOf<UBehavior> StartBehavior;

	/** The running root behavior, or none. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	UBehavior* GetRootBehavior() const { return RootBehavior; }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Behavior")
	bool IsBehaviorRunning() const { return IsValid(RootBehavior) && RootBehavior->IsBehaviorValid(); }

	/** Creates the root behavior and starts Start Behavior. Does nothing if it is already running. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void StartBehaviors();

	/** Finishes the root behavior and everything below it. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	void StopBehaviors(EBehaviorResult Result = EBehaviorResult::Skipped, const FString& FailedCode = "");

	/** Runs a behavior under the root (starting the root first if needed). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Behavior")
	UBehavior* RunBehavior(TSubclassOf<UBehavior> Behavior, bool bReady = true);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	UBehavior* RootBehavior = nullptr;
};
