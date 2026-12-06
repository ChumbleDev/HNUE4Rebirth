#include "Extensions/HNObjectExtensionLibrary.h"

#include "UObject/Interface.h"

namespace
{
	template <typename Pred>
	TArray<UObjectExtension*> Collect(const UObject* Owner, Pred&& Predicate, bool bFirstOnly = false)
	{
		TArray<UObjectExtension*> All;
		UObjectExtension::GetExtensions(Owner, All);

		TArray<UObjectExtension*> Result;
		for (UObjectExtension* Extension : All)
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

	UObjectExtension* First(const TArray<UObjectExtension*>& Array)
	{
		return Array.Num() > 0 ? Array[0] : nullptr;
	}

	auto ByClass(const TSubclassOf<UObjectExtension>& Class)
	{
		return [Class](const UObjectExtension* E) { return !Class || E->IsA(Class); };
	}

	auto ByInterface(const TSubclassOf<UInterface>& Interface)
	{
		return [Interface](const UObjectExtension* E) { return Interface && E->GetClass()->ImplementsInterface(Interface); };
	}
}

UObjectExtension* UHNObjectExtensionLibrary::AddObjectExtensionByClass(UObject* Owner, TSubclassOf<UObjectExtension> ExtensionClass, bool bUnique, const TArray<FName>& Tags)
{
	return UObjectExtension::AddExtension(Owner, ExtensionClass, Tags, bUnique);
}

void UHNObjectExtensionLibrary::RemoveObjectExtension(UObjectExtension* Extension)
{
	if (IsValid(Extension))
	{
		Extension->RemoveExtension();
	}
}

int32 UHNObjectExtensionLibrary::RemoveObjectExtensionsByClass(UObject* Owner, TSubclassOf<UObjectExtension> ExtensionClass)
{
	const TArray<UObjectExtension*> Found = Collect(Owner, ByClass(ExtensionClass));
	for (UObjectExtension* Extension : Found)
	{
		Extension->RemoveExtension();
	}
	return Found.Num();
}

int32 UHNObjectExtensionLibrary::RemoveObjectExtensionsByTag(UObject* Owner, FName Tag)
{
	const TArray<UObjectExtension*> Found = Collect(Owner, [Tag](const UObjectExtension* E) { return E->HasExtensionTag(Tag); });
	for (UObjectExtension* Extension : Found)
	{
		Extension->RemoveExtension();
	}
	return Found.Num();
}

UObjectExtension* UHNObjectExtensionLibrary::GetExtensionByClass(const UObject* Owner, TSubclassOf<UObjectExtension> ExtensionClass)
{
	return First(Collect(Owner, ByClass(ExtensionClass), true));
}

TArray<UObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByClass(const UObject* Owner, TSubclassOf<UObjectExtension> ExtensionClass)
{
	return Collect(Owner, ByClass(ExtensionClass));
}

bool UHNObjectExtensionLibrary::HasExtensionOfClass(const UObject* Owner, TSubclassOf<UObjectExtension> ExtensionClass)
{
	return GetExtensionByClass(Owner, ExtensionClass) != nullptr;
}

UObjectExtension* UHNObjectExtensionLibrary::GetExtensionByTag(const UObject* Owner, FName Tag)
{
	return First(Collect(Owner, [Tag](const UObjectExtension* E) { return E->HasExtensionTag(Tag); }, true));
}

TArray<UObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByTag(const UObject* Owner, FName Tag)
{
	return Collect(Owner, [Tag](const UObjectExtension* E) { return E->HasExtensionTag(Tag); });
}

bool UHNObjectExtensionLibrary::HasExtensionWithTag(const UObject* Owner, FName Tag)
{
	return GetExtensionByTag(Owner, Tag) != nullptr;
}

UObjectExtension* UHNObjectExtensionLibrary::GetExtensionByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return First(Collect(Owner, ByInterface(InterfaceClass), true));
}

TArray<UObjectExtension*> UHNObjectExtensionLibrary::GetExtensionsByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return Collect(Owner, ByInterface(InterfaceClass));
}

bool UHNObjectExtensionLibrary::HasExtensionWithInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass)
{
	return GetExtensionByInterface(Owner, InterfaceClass) != nullptr;
}

TArray<UObjectExtension*> UHNObjectExtensionLibrary::GetAllExtensions(const UObject* Owner)
{
	TArray<UObjectExtension*> All;
	UObjectExtension::GetExtensions(Owner, All);
	return All;
}

int32 UHNObjectExtensionLibrary::GetExtensionCount(const UObject* Owner)
{
	return GetAllExtensions(Owner).Num();
}
