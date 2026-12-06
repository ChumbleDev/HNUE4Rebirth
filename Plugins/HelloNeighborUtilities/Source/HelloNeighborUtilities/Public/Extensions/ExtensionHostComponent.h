#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ExtensionHostComponent.generated.h"

class UObjectExtension;

/**
 * Drop this on an Actor to give it Object Extensions from the editor, without any Blueprint nodes.
 * The extensions are added to the Actor when it begins play.
 */
UCLASS(ClassGroup = "Hello Neighbor", meta = (BlueprintSpawnableComponent, DisplayName = "Extension Host"))
class HELLONEIGHBORUTILITIES_API UExtensionHostComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UExtensionHostComponent();

	/** Extensions created from these classes (class defaults only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extensions")
	TArray<TSubclassOf<UObjectExtension>> DefaultExtensions;

	/** Extensions you can configure per Actor in the Details panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category = "Extensions")
	TArray<UObjectExtension*> InstancedExtensions;

protected:
	virtual void BeginPlay() override;
};
