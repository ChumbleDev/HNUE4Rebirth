#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HNExtensionHostComponent.generated.h"

class UHNObjectExtension;

/**
 * Drop this on an Actor to give it Object Extensions from the editor, without any Blueprint nodes.
 * The extensions are added to the Actor when it begins play.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "HN Extensions"))
class HELLONEIGHBORUTILITIES_API UHNExtensionHostComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHNExtensionHostComponent();

	/** Extensions created from these classes (class defaults only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extensions")
	TArray<TSubclassOf<UHNObjectExtension>> DefaultExtensions;

	/** Extensions you can configure per Actor in the Details panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Extensions")
	TArray<UHNObjectExtension*> InstancedExtensions;

protected:
	virtual void BeginPlay() override;
};
