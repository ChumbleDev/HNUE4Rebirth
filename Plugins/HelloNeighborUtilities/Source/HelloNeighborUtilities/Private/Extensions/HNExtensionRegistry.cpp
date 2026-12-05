#include "HNExtensionRegistry.h"

#include "Extensions/HNObjectExtension.h"

#include "Containers/Ticker.h"
#include "Engine/World.h"

UHNExtensionRegistry* UHNExtensionRegistry::Get()
{
	static UHNExtensionRegistry* Instance = nullptr;
	if (!Instance)
	{
		Instance = NewObject<UHNExtensionRegistry>(GetTransientPackage(), NAME_None, RF_Transient);
		Instance->AddToRoot();

		FWorldDelegates::OnWorldCleanup.AddUObject(Instance, &UHNExtensionRegistry::OnWorldCleanup);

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

void UHNExtensionRegistry::Add(UObject* Owner, UHNObjectExtension* Extension)
{
	if (!Owner || !Extension)
	{
		return;
	}
	Strong.AddUnique(Extension);
	ByOwner.FindOrAdd(Owner).AddUnique(Extension);
}

void UHNExtensionRegistry::Remove(UHNObjectExtension* Extension)
{
	Strong.Remove(Extension);

	for (auto It = ByOwner.CreateIterator(); It; ++It)
	{
		It.Value().RemoveAll([Extension](const TWeakObjectPtr<UHNObjectExtension>& Weak)
		{
			return !Weak.IsValid(true) || Weak.Get(true) == Extension;
		});
		if (It.Value().Num() == 0)
		{
			It.RemoveCurrent();
		}
	}
}

void UHNExtensionRegistry::GetFor(const UObject* Owner, TArray<UHNObjectExtension*>& Out) const
{
	Out.Reset();
	if (!Owner)
	{
		return;
	}
	if (const TArray<TWeakObjectPtr<UHNObjectExtension>>* List = ByOwner.Find(const_cast<UObject*>(Owner)))
	{
		for (const TWeakObjectPtr<UHNObjectExtension>& Weak : *List)
		{
			UHNObjectExtension* Extension = Weak.Get();
			if (Extension && !Extension->HasExtensionEnded())
			{
				Out.Add(Extension);
			}
		}
	}
}

void UHNExtensionRegistry::Prune()
{
	TArray<UHNObjectExtension*> ToEnd;
	for (const TPair<TWeakObjectPtr<UObject>, TArray<TWeakObjectPtr<UHNObjectExtension>>>& Pair : ByOwner)
	{
		if (!Pair.Key.IsValid())
		{
			for (const TWeakObjectPtr<UHNObjectExtension>& Weak : Pair.Value)
			{
				if (UHNObjectExtension* Extension = Weak.Get(true))
				{
					ToEnd.Add(Extension);
				}
			}
		}
	}
	for (UHNObjectExtension* Extension : ToEnd)
	{
		Extension->EndExtension(EEndPlayReason::Destroyed);
	}
}

void UHNExtensionRegistry::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	const TArray<UHNObjectExtension*> Copy = Strong;
	for (UHNObjectExtension* Extension : Copy)
	{
		if (Extension && Extension->GetWorld() == World)
		{
			Extension->EndExtension(GIsEditor ? EEndPlayReason::EndPlayInEditor : EEndPlayReason::Quit);
		}
	}
}
