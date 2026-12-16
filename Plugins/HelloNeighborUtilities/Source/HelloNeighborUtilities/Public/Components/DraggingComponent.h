#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DraggingComponent.generated.h"

class UPrimitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDraggingEvent, AActor*, Dragger);

/**
 * Makes the actor it is added to draggable: furniture, crates, carts, bodies.
 * Call Start Drag with whoever is dragging (usually the player's Character, from an interact or input event) and the
 * actor follows that dragger, keeping the offset it had when grabbed, until Stop Drag.
 *
 * By default the actor is solid: it is swept through the world, steps over low edges, slides along walls, falls to the
 * floor, and never passes through other things. With Phase Through Others on, it follows the dragger exactly, through anything.
 * Inspired by the Hello Neighbor pre-alpha's right hand "drag" behavior, but it works with any actor and any dragger.
 *
 * The dragger and the dragged actor do not collide with each other while dragging, so the dragger can push as well as pull.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Dragging Component"))
class HELLONEIGHBORUTILITIES_API UDraggingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDraggingComponent();

	/** Turn off to make the actor undraggable for now (also lets go if it is being dragged). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging")
	bool bCanBeDragged = true;

	/** Off (default): the dragged actor collides with the world and cannot go through anything. On: it follows the dragger through everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging")
	bool bPhaseThroughOthers = false;

	/**
	 * On (default): collision while dragging is tested with a box around each solid part of the actor, which works for any mesh.
	 * Off: the parts' own simple collision shapes are used. Those only work when the mesh has simple collision (a mesh that
	 * only has complex collision, or Use Complex Collision As Simple, has nothing to sweep and would pass through everything).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (EditCondition = "!bPhaseThroughOthers"))
	bool bUseBoundsForCollision = true;

	/** If the dragged actor is blocked (a wall behind a push), the dragger is pulled back so it cannot walk away from it. Off: the actor just lags behind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (EditCondition = "!bPhaseThroughOthers"))
	bool bPullDraggerBack = true;

	/** The actor falls to the floor (and stays on it) instead of keeping the height it had when grabbed. Not used when phasing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (EditCondition = "!bPhaseThroughOthers"))
	bool bApplyGravity = true;

	/** Edges up to this high (cm) are stepped over instead of blocking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (ClampMin = "0", EditCondition = "!bPhaseThroughOthers"))
	float MaxStepHeight = 3.f;

	/**
	 * Off (default): when the dragger jumps or falls, the actor stays at the height it had (it follows the dragger on the ground,
	 * including slopes and stairs, but not in the air). On: the actor goes up and down with the dragger, jumps included.
	 * Only matters with Apply Gravity off (with gravity the actor always rests on the floor).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (EditCondition = "!bApplyGravity || bPhaseThroughOthers"))
	bool bFollowDraggerJumps = false;

	/** Shows what is blocking the actor while it is dragged (on-screen text, plus a red line along the surface normal). Turn on to find out why it stops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging|Debug")
	bool bDebugDragging = false;

	/** If the dragger is a Character, its Max Walk Speed is set to this while dragging (heavy things slow you down). 0 or less = leave it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (ClampMin = "0"))
	float DraggerWalkSpeed = 100.f;

	/** Let go automatically if the dragged actor gets further than this (cm) from the dragger. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging", meta = (ClampMin = "0"))
	float MaxDragDistance = 0.f;

	/** Dragger and dragged actor ignore each other's collision while dragging. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dragging")
	bool bIgnoreDraggerCollision = true;

	/** A dragger grabbed on. */
	UPROPERTY(BlueprintAssignable, Category = "Dragging")
	FDraggingEvent OnDragStarted;

	/** The dragger let go (or was lost). */
	UPROPERTY(BlueprintAssignable, Category = "Dragging")
	FDraggingEvent OnDragEnded;

	/**
	 * Grabs the actor. It keeps its current offset to the dragger. Returns false if it can't be dragged, is already dragged by
	 * someone else, or the dragger is standing on it or in the air (grabbing then would drop the dragger through it).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Dragging")
	bool StartDrag(AActor* Dragger);

	/** Lets go. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Dragging")
	void StopDrag();

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Dragging")
	bool IsBeingDragged() const { return Dragger.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Dragging")
	AActor* GetDragger() const { return Dragger.Get(); }

	/** The Dragging Component of an actor, or null. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Dragging")
	static UDraggingComponent* GetDraggingComponent(AActor* Actor);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPrimitiveComponent* GetBody() const;
	/** Moves the whole actor by Delta as far as every solid part of it can go. Returns the fraction of Delta it moved (0..1) and the blocking hit. */
	float SweepMove(const FVector& Delta, FHitResult& OutHit);
	/** SweepMove, plus stepping over low edges and sliding along what blocks. */
	void MoveSolid(const FVector& Delta);
	bool IsStandingOnOwner(const AActor* Other) const;

	TWeakObjectPtr<AActor> Dragger;
	FVector GrabOffset = FVector::ZeroVector;
	float VerticalSpeed = 0.f;
	float LastGroundedZ = 0.f;
	float SavedWalkSpeed = 0.f;
	bool bSavedSimulating = false;
};
