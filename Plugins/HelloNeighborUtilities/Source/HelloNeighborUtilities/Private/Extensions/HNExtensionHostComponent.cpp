#include "Extensions/HNExtensionHostComponent.h"

#include "Extensions/HNObjectExtension.h"

UHNExtensionHostComponent::UHNExtensionHostComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHNExtensionHostComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Actor = GetOwner();
	if (!Actor)
	{
		return;
	}

	for (const TSubclassOf<UHNObjectExtension>& Class : DefaultExtensions)
	{
		if (Class)
		{
			UHNObjectExtension::AddExtension(Actor, Class);
		}
	}
	for (UHNObjectExtension* Extension : InstancedExtensions)
	{
		if (Extension)
		{
			UHNObjectExtension::AttachExisting(Actor, Extension);
		}
	}
}
