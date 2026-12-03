// (c) XenFFly

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlatActor.generated.h"

UCLASS()
class IGORSAVES_API AFlatActor : public AActor
{
	GENERATED_BODY()
	
public:	
	AFlatActor();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

	// Called before the game save process.
	UFUNCTION(BlueprintImplementableEvent)
	void OnPreSave();
	virtual void Pre_Save();

	// Save game process.
	UFUNCTION(BlueprintImplementableEvent)
	void OnSave(class UJSONLibrary* JsonObject);
	virtual void Save(class UJSONLibrary* JsonObject);

	// Load game process.
	UFUNCTION(BlueprintImplementableEvent)
	void OnLoad(class UJSONLibrary* JsonObject);
	virtual void Load(class UJSONLibrary* JsonObject);

	// Works like Begin Play, but after loading a save game.
	UFUNCTION(BlueprintImplementableEvent)
	void OnPostLoad();
	virtual void LoadPost();

 	bool m_bIsLoaded;
	bool m_bIsPostLoaded;

private:
	/* Save FlatComponent
	* 
	UPROPERTY()
	TEnumAsByte<EFlatType> FlatTypeLoaded;
	UPROPERTY()
	TEnumAsByte<EFlatMode> FlatModeLoaded;
	*/
	UPROPERTY()
	TSoftClassPtr<AActor> ClassGeneratedBy;
};
