#include "Extensions/HNObjectExtensionLibrary.h"

#include "UObject/Interface.h"

namespace
{
	template <typename Pred>
	TArray<UHNObjectExtension*> Collect(const UObject* Owner, Pred&& Predicate, bool bFirstOnly = false)
	{
		TArray<UHNObjectExtension*> All;
		UHNObjectExtension::GetExtensions(Owner, All);

		TArray<UHNObjectExtension*> Result;
		for (UHNObjectExtension* Extension : All)
		{
			if (Predicate(Extension))
			{
				Result.Add(Extension);
				if (bFirstOnly)
				{
					break;
				}
			}
		}
		return Result;
	}

	UHNObjectExtension* First(const TArray<UHNObjectExtension*>& Array)
	{
		return Array.Num() > 0 ? Array[0] : nullptr;
	}

	auto ByClass(const TSubclassOf<UHNObjectExtension>& Class)
	{
		return [Class](const UHNObjectExtension* E) { return !Class || E->IsA(Class); };
	}

	auto ByInterface(const TSubclassOf<UInterface>& Interface)
	{
		return [Interface](const UHNObjectExtension* E) { return Interface && E->GetClass()->ImplementsInterface(Interface); };
	}
}

UHNObjectExtension* UHNObjectExtensionLibrary::AddObjectExtensionByClass(UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass, bool bUnique, const TArray<FName>& Tags)
{
	return UHNObjectExtension::AddExtension(Owner, ExtensionClass, Tags, bUnique);
}

void UHNObjectExtensionLibrary::RemoveObjectExtension(UHNObjectExtension* Extension)
{
	if (IsValid(Extension))
	{
		Extension->RemoveExtension();
	}
}

int32 UHNObjectExtensionLibrary::RemoveObjectExtensionsByClass(UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass)
{
	const TArray<UHNObjectExtension*> Found = Collect(Owner, ByClass(ExtensionClass));
	for (UHNObjectExtension* Extension : Found)
	{
		Extension->RemoveExtension();
	}
	return Found.Num();
}

int32 UHNObjectExtensionLibrary::RemoveObjectExtensionsByTag(UObject* Owner, FName Tag)
{
	const TArray<UHNObjectExtension*> Found = Collect(Owner, [Tag](const UHNObjectExtension* E) { return E->HasExtensionTag(Tag); });
	for (UHNObjectExtension* Extension : Found)
	{
		Extension->RemoveExtension();
	}
	return Found.Num();
}

UHNObjectExtension* UHNObjectExtensionLibrary::GetExtensionByClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass)
{
	return First(Collect(Owner, ByClass(ExtensionClass), true));
}

TArray<UHNObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass)
{
	return Collect(Owner, ByClass(ExtensionClass));
}

bool UHNObjectExtensionLibrary::HasExtensionOfClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass)
{
	return GetExtensionByClass(Owner, ExtensionClass) != nullptr;
}

UHNObjectExtension* UHNObjectExtensionLibrary::GetExtensionByTag(const UObject* Owner, FName Tag)
{
	return First(Collect(Owner, [Tag](const UHNObjectExtension* E) { return E->HasExtensionTag(Tag); }, true));
}

TArray<UHNObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByTag(const UObject* Owner, FName Tag)
{
	return Collect(Owner, [Tag](const UHNObjectExtension* E) { return E->HasExtensionTag(Tag); });
}

bool UHNObjectExtensionLibrary::HasExtensionWithTag(const UObject* Owner, FName Tag)
{
	return GetExtensionByTag(Owner, Tag) != nullptr;
}

UHNObjectExtension* UHNObjectExtensionLibrary::GetExtensionByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return First(Collect(Owner, ByInterface(InterfaceClass), true));
}

TArray<UHNObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return Collect(Owner, ByInterface(InterfaceClass));
}

bool UHNObjectExtensionLibrary::HasExtensionWithInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return GetExtensionByInterface(Owner, InterfaceClass) != nullptr;
}

TArray<UHNObjectExtension*> UHNObjectExtensionLibrary::GetAllExtensions(const UObject* Owner)
{
	TArray<UHNObjectExtension*> All;
	UHNObjectExtension::GetExtensions(Owner, All);
	return All;
}

int32 UHNObjectExtensionLibrary::GetExtensionCount(const UObject* Owner)
{
	return GetAllExtensions(Owner).Num();
}
