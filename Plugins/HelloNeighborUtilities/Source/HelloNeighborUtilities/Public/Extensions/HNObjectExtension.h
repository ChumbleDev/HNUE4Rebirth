#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/EngineTypes.h"
#include "UObject/Object.h"
#include "HNObjectExtension.generated.h"

class AActor;
class UHNObjectExtension;

/** The tick groups an extension can tick in. */
UENUM(BlueprintType)
enum class EHNExtensionTickGroup : uint8
{
	PrePhysics UMETA(DisplayName = "Pre Physics"),
	DuringPhysics UMETA(DisplayName = "During Physics"),
	PostPhysics UMETA(DisplayName = "Post Physics"),
	PostUpdateWork UMETA(DisplayName = "Post Update Work")
};

/** Engine tick function that forwards to one tick group of an extension. */
struct FHNExtensionTickFunction : public FTickFunction
{
	UHNObjectExtension* Target = nullptr;
	EHNExtensionTickGroup Group = EHNExtensionTickGroup::PrePhysics;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override { return TEXT("HNObjectExtension tick"); }
};

/**
 * Object Extension: like an Actor Component, but it can be added to ANY object (actors, components,
 * GameInstance, widgets, plain UObjects...). It follows its owner's lifetime and gives the owner extra,
 * reusable logic with more events than actors/components have (Post Begin Play, four tick groups, ...).
 *
 * Make one by creating a Blueprint class with parent "HN Object Extension", then add it to any object with the
 * "Add Object Extension by Class" node (or with an "HN Extensions" component, or from C++).
 *
 * Lifetime:  Add -> Event Begin Play -> (next frame) Event Post Begin Play -> ticks -> Event End Play.
 * End Play runs when the owner's play ends (actors), when the world is torn down, when the owner object is
 * destroyed, or when the extension is removed.
 */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced, DisplayName = "HN Object Extension")
class HELLONEIGHBORUTILITIES_API UHNObjectExtension : public UObject
{
	GENERATED_BODY()

public:
	UHNObjectExtension();

	// ---- Configuration (set in the Blueprint's Class Defaults) -----------------------------------------------

	/** Tags for finding this extension later ("Get Extensions by Tag"). Same idea as Actor / Component tags. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Extension")
	TArray<FName> ExtensionTags;

	/** If true the extension is active as soon as it begins play. Inactive extensions do not tick. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension")
	bool bAutoActivate = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick")
	bool bTickPrePhysics = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick")
	bool bTickDuringPhysics = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick")
	bool bTickPostPhysics = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick")
	bool bTickPostUpdateWork = false;

	/** Seconds between ticks. 0 = every frame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick", meta = (ClampMin = "0.0"))
	float TickInterval = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Extension|Tick")
	bool bTickWhenPaused = false;

	// ---- Events ---------------------------------------------------------------------------------------------

	/** The owner is ready and the extension starts. Like Actor Begin Play. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Begin Play"))
	void ReceiveBeginPlay();

	/**
	 * One frame after Begin Play. Everything created during Begin Play (widgets, other extensions, components of the
	 * owner) exists by now, so this is the place to bind to their events.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Post Begin Play"))
	void ReceivePostBeginPlay();

	/** The extension is ending (owner ended play / was destroyed, or it was removed). Unbind things here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event End Play"))
	void ReceiveEndPlay(EEndPlayReason::Type EndPlayReason);

	/** Needs "Tick Pre Physics" ticked in Class Defaults. Runs before physics starts (gameplay logic). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Tick Pre Physics"))
	void ReceiveTickPrePhysics(float DeltaSeconds);

	/** Needs "Tick During Physics". Runs while physics is simulating (async-safe work on the game thread). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Tick During Physics"))
	void ReceiveTickDuringPhysics(float DeltaSeconds);

	/** Needs "Tick Post Physics". Runs after physics finished (read simulated results). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Tick Post Physics"))
	void ReceiveTickPostPhysics(float DeltaSeconds);

	/** Needs "Tick Post Update Work". Runs after animation/movement updates (cameras, attachments, UI that follows things). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Tick Post Update Work"))
	void ReceiveTickPostUpdateWork(float DeltaSeconds);

	/** The extension became active (also fires after Begin Play when Auto Activate is on). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Activated"))
	void ReceiveActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Extension|Events", meta = (DisplayName = "Event Deactivated"))
	void ReceiveDeactivated();

	// ---- Native overridables (C++) ------------------------------------------------------------------------

	virtual void BeginPlay() { ReceiveBeginPlay(); }
	virtual void PostBeginPlay() { ReceivePostBeginPlay(); }
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) { ReceiveEndPlay(EndPlayReason); }
	virtual void TickPrePhysics(float DeltaSeconds) { ReceiveTickPrePhysics(DeltaSeconds); }
	virtual void TickDuringPhysics(float DeltaSeconds) { ReceiveTickDuringPhysics(DeltaSeconds); }
	virtual void TickPostPhysics(float DeltaSeconds) { ReceiveTickPostPhysics(DeltaSeconds); }
	virtual void TickPostUpdateWork(float DeltaSeconds) { ReceiveTickPostUpdateWork(DeltaSeconds); }
	virtual void OnActivated() { ReceiveActivated(); }
	virtual void OnDeactivated() { ReceiveDeactivated(); }

	// ---- Blueprint API --------------------------------------------------------------------------------------

	/** The object this extension was added to. */
	UFUNCTION(BlueprintPure, Category = "Extension")
	UObject* GetExtensionOwner() const { return Owner.Get(); }

	/** The owner if it is an Actor, the owning Actor if the owner is a Component, else the Actor the owner lives in (or none). */
	UFUNCTION(BlueprintPure, Category = "Extension")
	AActor* GetExtensionOwnerActor() const;

	UFUNCTION(BlueprintPure, Category = "Extension|Tags")
	bool HasExtensionTag(FName Tag) const { return ExtensionTags.Contains(Tag); }

	UFUNCTION(BlueprintCallable, Category = "Extension|Tags")
	void AddExtensionTag(FName Tag) { if (!Tag.IsNone()) { ExtensionTags.AddUnique(Tag); } }

	UFUNCTION(BlueprintCallable, Category = "Extension|Tags")
	void RemoveExtensionTag(FName Tag) { ExtensionTags.Remove(Tag); }

	UFUNCTION(BlueprintPure, Category = "Extension")
	bool IsExtensionActive() const { return bActive; }

	UFUNCTION(BlueprintCallable, Category = "Extension")
	void Activate();

	UFUNCTION(BlueprintCallable, Category = "Extension")
	void Deactivate();

	UFUNCTION(BlueprintCallable, Category = "Extension")
	void SetExtensionActive(bool bNewActive) { bNewActive ? Activate() : Deactivate(); }

	/** True between Begin Play and End Play. */
	UFUNCTION(BlueprintPure, Category = "Extension")
	bool HasExtensionBegunPlay() const { return State == EState::Playing; }

	UFUNCTION(BlueprintPure, Category = "Extension")
	bool HasExtensionEnded() const { return State == EState::Ended; }

	/** Turn one tick group on/off at runtime (e.g. only tick while something is happening). */
	UFUNCTION(BlueprintCallable, Category = "Extension|Tick")
	void SetTickGroupEnabled(EHNExtensionTickGroup Group, bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Extension|Tick")
	bool IsTickGroupEnabled(EHNExtensionTickGroup Group) const;

	/** Ends and removes this extension from its owner. */
	UFUNCTION(BlueprintCallable, Category = "Extension")
	void RemoveExtension();

	// ---- UObject ------------------------------------------------------------------------------------------

	virtual UWorld* GetWorld() const override;
	virtual void BeginDestroy() override;

	// ---- Native management (used by the library; also available to C++) --------------------------------

	/** Creates an extension of ExtensionClass on Owner. bUnique returns the existing one of that class instead. */
	static UHNObjectExtension* AddExtension(UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass, const TArray<FName>& Tags = TArray<FName>(), bool bUnique = false);

	/** Adopts an extension object that already exists (e.g. an instanced one from the details panel). */
	static bool AttachExisting(UObject* Owner, UHNObjectExtension* Extension);

	/** All live extensions of Owner (in the order they were added). */
	static void GetExtensions(const UObject* Owner, TArray<UHNObjectExtension*>& OutExtensions);

	template <typename T>
	static T* FindExtension(const UObject* Owner)
	{
		TArray<UHNObjectExtension*> All;
		GetExtensions(Owner, All);
		for (UHNObjectExtension* Extension : All)
		{
			if (T* Match = Cast<T>(Extension))
			{
				return Match;
			}
		}
		return nullptr;
	}

	/** Ends the extension now (End Play + removal). Safe to call twice. */
	void EndExtension(EEndPlayReason::Type Reason);

	void DispatchTick(EHNExtensionTickGroup Group, float DeltaSeconds);

private:
	enum class EState : uint8 { Pending, Playing, Ended };

	UFUNCTION()
	void HandleOwnerEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	void Bind(UObject* InOwner);
	bool IsOwnerReady() const;
	/** Returns true once the extension has started or been abandoned (so no more retries are needed). */
	bool TryStartNow();
	void BeginStart();
	void StartPlay();
	void RegisterTicks();
	void UnregisterTicks();
	void SetActiveInternal(bool bNewActive);
	void RefreshTickEnabled();

	TWeakObjectPtr<UObject> Owner;
	TWeakObjectPtr<AActor> BoundActor;
	EState State = EState::Pending;
	bool bActive = false;
	bool bTickRuntime[4] = { false, false, false, false };

	FHNExtensionTickFunction TickFunctions[4];
};
