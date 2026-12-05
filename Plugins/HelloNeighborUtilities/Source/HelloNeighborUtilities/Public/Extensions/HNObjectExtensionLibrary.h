#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Extensions/HNObjectExtension.h"
#include "HNObjectExtensionLibrary.generated.h"

/** Blueprint nodes to add, find and remove Object Extensions on any object. */
UCLASS()
class HELLONEIGHBORUTILITIES_API UHNObjectExtensionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Adds an extension of the given class to ANY object and starts it. Returns the new extension.
	 * Unique = true returns the existing extension of that class (if any) instead of adding a second one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Extensions",
		meta = (DefaultToSelf = "Owner", DeterminesOutputType = "ExtensionClass", DisplayName = "Add Object Extension by Class", AdvancedDisplay = "bUnique,Tags"))
	static UHNObjectExtension* AddObjectExtensionByClass(UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass, bool bUnique, const TArray<FName>& Tags);

	/** Ends and removes one extension (its End Play runs). */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Extensions", meta = (DisplayName = "Remove Object Extension"))
	static void RemoveObjectExtension(UHNObjectExtension* Extension);

	/** Removes every extension of that class (or child class) from Owner. Returns how many were removed. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Remove Object Extensions by Class"))
	static int32 RemoveObjectExtensionsByClass(UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass);

	/** Removes every extension with the tag from Owner. Returns how many were removed. */
	UFUNCTION(BlueprintCallable, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Remove Object Extensions by Tag"))
	static int32 RemoveObjectExtensionsByTag(UObject* Owner, FName Tag);

	// ---- Class ----------------------------------------------------------------------------------------------

	/** First extension of that class (or a child class), or none. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions",
		meta = (DefaultToSelf = "Owner", DeterminesOutputType = "ExtensionClass", DisplayName = "Get Extension by Class"))
	static UHNObjectExtension* GetExtensionByClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass);

	/** All extensions of that class (or child classes). */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions",
		meta = (DefaultToSelf = "Owner", DeterminesOutputType = "ExtensionClass", DynamicOutputParam = "ReturnValue", DisplayName = "Get Extensions by Class"))
	static TArray<UHNObjectExtension*> GetExtensionsByClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Has Extension of Class"))
	static bool HasExtensionOfClass(const UObject* Owner, TSubclassOf<UHNObjectExtension> ExtensionClass);

	// ---- Tag ------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get Extension by Tag"))
	static UHNObjectExtension* GetExtensionByTag(const UObject* Owner, FName Tag);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get Extensions by Tag"))
	static TArray<UHNObjectExtension*> GetExtensionsByTag(const UObject* Owner, FName Tag);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Has Extension with Tag"))
	static bool HasExtensionWithTag(const UObject* Owner, FName Tag);

	// ---- Interface ------------------------------------------------------------------------------------------

	/** First extension that implements the (Blueprint or C++) interface. Use Execute/Message nodes on the result. */
	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get Extension by Interface"))
	static UHNObjectExtension* GetExtensionByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get Extensions by Interface"))
	static TArray<UHNObjectExtension*> GetExtensionsByInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Has Extension with Interface"))
	static bool HasExtensionWithInterface(const UObject* Owner, TSubclassOf<UInterface> InterfaceClass);

	// ---- All ------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get All Extensions"))
	static TArray<UHNObjectExtension*> GetAllExtensions(const UObject* Owner);

	UFUNCTION(BlueprintPure, Category = "Hello Neighbor|Extensions", meta = (DefaultToSelf = "Owner", DisplayName = "Get Extension Count"))
	static int32 GetExtensionCount(const UObject* Owner);
};
