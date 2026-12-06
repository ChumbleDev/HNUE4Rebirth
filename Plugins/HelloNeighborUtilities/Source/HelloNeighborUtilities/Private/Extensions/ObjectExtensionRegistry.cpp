#include "ObjectExtensionRegistry.h"

#include "Extensions/ObjectExtension.h"

#include "Containers/Ticker.h"
#include "Engine/World.h"

UObjectExtensionRegistry* UObjectExtensionRegistry::Get()
{
	static UObjectExtensionRegistry* Instance = nullptr;
	if (!Instance)
	{
		Instance = NewObject<UObjectExtensionRegistry>(GetTransientPackage(), NAME_None, RF_Transient);
		Instance->AddToRoot();

		FWorldDelegates::OnWorldCleanup.AddUObject(Instance, &UObjectExtensionRegistry::OnWorldCleanup);

		// Owners that are not actors have no End Play: notice when they are gone.
		FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) -> bool
		{
			if (Instance)
			{
				Instance->Prune();
			}
			return true;
		}), 1.0f);
	}
	return Instance;
}

void UObjectExtensionRegistry::Add(UObject* Owner, UObjectExtension* Extension)
{
	if (!Owner || !Extension)
	{
		return;
	}
	Strong.AddUnique(Extension);
	ByOwner.FindOrAdd(Owner).AddUnique(Extension);
}

void UObjectExtensionRegistry::Remove(UObjectExtension* Extension)
{
	Strong.Remove(Extension);

	for (auto It = ByOwner.CreateIterator(); It; ++It)
	{
		It.Value().RemoveAll([Extension](const TWeakObjectPtr<UObjectExtension>& Weak)
		{
			return !Weak.IsValid(true) || Weak.Get(true) == Extension;
		});
		if (It.Value().Num() == 0)
		{
			It.RemoveCurrent();
		}
	}
}

void UObjectExtensionRegistry::GetFor(const UObject* Owner, TArray<UObjectExtension*>& Out) const
{
	Out.Reset();
	if (!Owner)
	{
		return;
	}
	if (const TArray<TWeakObjectPtr<UObjectExtension>>* List = ByOwner.Find(const_cast<UObject*>(Owner)))
	{
		for (const TWeakObjectPtr<UObjectExtension>& Weak : *List)
		{
			UObjectExtension* Extension = Weak.Get();
			if (Extension && !Extension->HasExtensionEnded())
			{
				Out.Add(Extension);
			}
		}
	}
}

void UObjectExtensionRegistry::Prune()
{
	TArray<UObjectExtension*> ToEnd;
	for (const TPair<TWeakObjectPtr<UObject>, TArray<TWeakObjectPtr<UObjectExtension>>>& Pair : ByOwner)
	{
		if (!Pair.Key.IsValid())
		{
			for (const TWeakObjectPtr<UObjectExtension>& Weak : Pair.Value)
			{
				if (UObjectExtension* Extension = Weak.Get(true))
				{
					ToEnd.Add(Extension);
				}
			}
		}
	}
	for (UObjectExtension* Extension : ToEnd)
	{
		Extension->EndExtension(EEndPlayReason::Destroyed);
	}
}

void UObjectExtensionRegistry::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	const TArray<UObjectExtension*> Copy = Strong;
	for (UObjectExtension* Extension : Copy)
	{
		if (Extension && Extension->GetWorld() == World)
		{
			Extension->EndExtension(GIsEditor ? EEndPlayReason::EndPlayInEditor : EEndPlayReason::Quit);
		}
	}
}
