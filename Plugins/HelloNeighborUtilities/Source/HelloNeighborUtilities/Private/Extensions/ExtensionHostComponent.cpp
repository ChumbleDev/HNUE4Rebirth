#include "Extensions/ExtensionHostComponent.h"

#include "Extensions/ObjectExtension.h"

UExtensionHostComponent::UExtensionHostComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UExtensionHostComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Actor = GetOwner();
	if (!Actor)
	{
		return;
	}

	for (const TSubclassOf<UObjectExtension>& Class : DefaultExtensions)
	{
		if (Class)
		{
			UObjectExtension::AddExtension(Actor, Class);
		}
	}
	for (UObjectExtension* Extension : InstancedExtensions)
	{
		if (Extension)
		{
			UObjectExtension::AttachExisting(Actor, Extension);
		}
	}
}
