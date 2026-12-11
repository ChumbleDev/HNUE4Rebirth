// (c) XenFFly

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "JsonObjectConverter.h"
#include "Core/HNLog.h"
#include "JsonData.generated.h"

#define JsonFindFProperty(ClassName, VariableName) ClassName::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(ClassName, VariableName))

DECLARE_DYNAMIC_DELEGATE_OneParam(FUploadSaveState, bool, bSuccess);


UCLASS(Blueprintable, DisplayName="Json Data", meta=(ScriptName="JsonData"))
class HELLONEIGHBORUTILITIES_API UJsonData : public UObject
{
	GENERATED_BODY()

public:
	TSharedPtr<FJsonObject> JsonParsed = MakeShareable(new FJsonObject);

private:
	UPROPERTY()
		TArray<FTransform> Transform;
	UPROPERTY()
		TArray<FVector> Vector;
	UPROPERTY()
		TArray<FRotator> Rotator;

public:
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsBool(FString FieldName, bool& BoolValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsBool(FString FieldName, bool BoolValue);


	UFUNCTION(BlueprintPure)
		bool GetValueAsString(FString FieldName, FString& StringValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsString(FString FieldName, FString StringValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsVector(FString FieldName, FVector& VectorValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsVector(FString FieldName, FVector VectorValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsRotator(FString FieldName, FRotator& RotatorValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsRotator(FString FieldName, FRotator RotatorValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsTransform(FString FieldName, FTransform& TransformValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsTransform(FString FieldName, FTransform TransformValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsFloat(FString FieldName, float& FloatValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsFloat(FString FieldName, float FloatValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsInteger(FString FieldName, int32& IntegerValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsInteger(FString FieldName, int32 IntegerValue);


	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetValueAsInteger64(FString FieldName, int64& Integer64Value);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool SetValueAsInteger64(FString FieldName, int64 Integer64Value);

	/*
	* Creates an object that defined as an array.
	* Создает объект, определенный как массив.
	*/ 
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool CreateObjectValue(FString FieldName, UJsonData*& ObjectValue);
	
	/*
	* Serves as a support for accurately retrieving data from an object array.
	* Служит поддержкой для точного извлечения данных из объекта-массива.
	*/ 
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON", meta = (DisplayName = "Get Value as Json Data"))
		bool GetValueAsObject(FString FieldName, UJsonData*& ObjectValue);
	/*
	* Serves to simple retrieving data from an object array.
	* Служит для простого получения данных из объекта-массива.
	*/
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON", meta = (DisplayName = "Get Value as Json Data Array"))
		bool GetValueAsObjects(FString FieldName, TArray<UJsonData*>& ObjectsValue);
	/*
	* Get object by name from an object array. Use with GetValueAsObject().
	* Получить объект по имени из объекта-массива. Используйте с GetValueAsObject().
	*/
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		bool GetObjectByKey(const FString& FieldName, UJsonData*& ReturnObject);
	/*
	* Get name of an object from an object array. Use with GetValueAsObject().
	* Получить имя объекта из объекта-массива. Используйте с GetValueAsObject().
	*/
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON")
		FString GetRootFieldName(UJsonData* ChildJsonObject);
	/*
	* Get object names of an object array. Use with GetValueAsObject().
	* Получить имена объектов из объекта-массива. Используйте с GetValueAsObject().
	*/
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool GetFieldNames(TArray<FString>& FieldNames);
	/*
	* Get objects num in object
	* Получить кол-во объектов внутри объекта.
	*/
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		int32 GetObjectsNum();

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool RemoveField(FString FieldName);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON")
		bool HasField(FString FieldName);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsStringArray(FString FieldName, TArray<FString> StringArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsStringArray(FString FieldName, TArray<FString>& StringArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsVectorArray(FString FieldName, TArray<FVector> VectorArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsVectorArray(FString FieldName, TArray<FVector>& VectorArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsRotatorArray(FString FieldName, TArray<FRotator> RotatorArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsRotatorArray(FString FieldName, TArray<FRotator>& RotatorArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsTransformArray(FString FieldName, TArray<FTransform> TransformArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsTransformArray(FString FieldName, TArray<FTransform>& TransformArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsFloatArray(FString FieldName, TArray<float> FloatArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsFloatArray(FString FieldName, TArray<float>& FloatArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsIntegerArray(FString FieldName, TArray<int32> IntegerArray);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsIntegerArray(FString FieldName, TArray<int32>& IntegerArray);


	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Array")
		bool SetValueAsInteger64Array(FString FieldName, TArray<int64> Integer64Array);

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Array")
		bool GetValueAsInteger64Array(FString FieldName, TArray<int64>& Integer64Array);



	// ---- Object, Class, Soft Object and Soft Class references ------------------------------------------------
	// Objects are saved by path together with their class, so Get Value as Object returns what was saved, as it really is.
	// Get Value as Object with Class casts it to As Class: a wrong class gives null and false, like a Blueprint cast.
	// (Soft Object and Class are stored as plain paths, and a Class is already a class, so they have no "with Class" version.)
	// Objects only come back if they still exist (level actors, loaded or loadable assets).

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Object"))
		bool SetValueAsObjectRef(FString FieldName, UObject* ObjectValue);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Object"))
		bool GetValueAsObjectRef(FString FieldName, UObject*& ObjectValue);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Object with Class", DeterminesOutputType = "AsClass", DynamicOutputParam = "ObjectValue"))
		bool GetValueAsObjectWithClass(FString FieldName, TSubclassOf<UObject> AsClass, UObject*& ObjectValue);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Object Array"))
		bool SetValueAsObjectRefArray(FString FieldName, const TArray<UObject*>& ObjectArray);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Object Array"))
		bool GetValueAsObjectRefArray(FString FieldName, TArray<UObject*>& ObjectArray);
	/** Elements of another class come back as null (indices are kept) and the node returns false. */
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Object Array with Class", DeterminesOutputType = "AsClass", DynamicOutputParam = "ObjectArray"))
		bool GetValueAsObjectArrayWithClass(FString FieldName, TSubclassOf<UObject> AsClass, TArray<UObject*>& ObjectArray);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Class"))
		bool SetValueAsClass(FString FieldName, UClass* ClassValue);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Class"))
		bool GetValueAsClass(FString FieldName, UClass*& ClassValue);
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Class Array"))
		bool SetValueAsClassArray(FString FieldName, const TArray<UClass*>& ClassArray);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Class Array"))
		bool GetValueAsClassArray(FString FieldName, TArray<UClass*>& ClassArray);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Soft Object"))
		bool SetValueAsSoftObject(FString FieldName, TSoftObjectPtr<UObject> SoftObjectValue);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Soft Object"))
		bool GetValueAsSoftObject(FString FieldName, TSoftObjectPtr<UObject>& SoftObjectValue);
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Soft Object Array"))
		bool SetValueAsSoftObjectArray(FString FieldName, const TArray<TSoftObjectPtr<UObject>>& SoftObjectArray);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Soft Object Array"))
		bool GetValueAsSoftObjectArray(FString FieldName, TArray<TSoftObjectPtr<UObject>>& SoftObjectArray);

	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Soft Class"))
		bool SetValueAsSoftClass(FString FieldName, TSoftClassPtr<UObject> SoftClassValue);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Soft Class"))
		bool GetValueAsSoftClass(FString FieldName, TSoftClassPtr<UObject>& SoftClassValue);
	UFUNCTION(BlueprintCallable, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Set Value as Soft Class Array"))
		bool SetValueAsSoftClassArray(FString FieldName, const TArray<TSoftClassPtr<UObject>>& SoftClassArray);
	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Reference", meta = (DisplayName = "Get Value as Soft Class Array"))
		bool GetValueAsSoftClassArray(FString FieldName, TArray<TSoftClassPtr<UObject>>& SoftClassArray);

	// Variable must be defined as UPROPERTY in header file. Use: JsonFindFProperty(AMyActor, MyVariable);
	void SetValueAsWildcard(FString FieldName, FProperty* Property, void* ValuePtr)
	{
		if (Property)
		{
			JsonParsed->SetField(FieldName, UJsonData::SetupValueWildcard(Property, ValuePtr));
		}
		else
		{
			ValuePtr = nullptr;
			UE_LOG(LogTemp, Warning, TEXT("Property not found."));
		}
	};

	// A Universal node.
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (CustomStructureParam = "Value", DisplayName="Set Value as Wildcard"), category = "Hello Neighbor|JSON|Universal")
		void K2_SetValueAsWildcard(FString FieldName, const UStruct* Value) {};
		DECLARE_FUNCTION(execK2_SetValueAsWildcard)
		{
			UJsonData* Target = (UJsonData*)P_THIS_OBJECT;

			P_GET_STRUCT_REF(FString, FieldName);

			Stack.Step(Stack.Object, NULL);

			FProperty* Prop = Stack.MostRecentProperty;
			void* Ptr = Stack.MostRecentPropertyAddress;

			P_FINISH;

			Target->JsonParsed->SetField(FieldName, UJsonData::SetupValueWildcard(Prop, Ptr));
		}


	// Variable must be defined as UPROPERTY in header file. Use: JsonFindFProperty(AMyActor, MyVariable);
	void GetValueAsWildcard(FString FieldName, FProperty* Property, void* ValuePtr)
	{
		if (IsValid(this) && JsonParsed.IsValid())
		{
			TSharedRef<FJsonValue> InJsonValue = UJsonData::ReceiveValueWildcard(Property, JsonParsed->TryGetField(FieldName));

			if (InJsonValue->Type != EJson::None && InJsonValue->Type != EJson::Null)
			{
				FJsonObjectConverter::JsonValueToUProperty(InJsonValue, Property, ValuePtr, 0, 0);
			}
			else ValuePtr = nullptr;
		}
	};
	
	// A Universal node.
	UFUNCTION(BlueprintPure, CustomThunk, meta = (CustomStructureParam = "Value", DisplayName = "Get Value as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	void K2_GetValueAsWildcard(FString FieldName, UStruct*& Value) {}
	DECLARE_FUNCTION(execK2_GetValueAsWildcard)
	{
		UJsonData* Target = (UJsonData*)P_THIS_OBJECT;
		P_GET_STRUCT_REF(FString, FieldName);

		Stack.Step(Stack.Object, NULL);

		FProperty* Prop = Stack.MostRecentProperty;
		void* Ptr = Stack.MostRecentPropertyAddress;

		P_FINISH;

		TSharedRef<FJsonValue> InJsonValue = UJsonData::ReceiveValueWildcard(Prop, Target->JsonParsed->TryGetField(FieldName));

		if (InJsonValue->Type != EJson::None && InJsonValue->Type != EJson::Null)
		{
			FJsonObjectConverter::JsonValueToUProperty(InJsonValue, Prop, Ptr, 0, 0);
		}
	}
	// ---- Containers: any Array, Set or Map, of any element type ----------------------------------------------
	// Elements can be anything the single-value wildcard supports. Map keys should be simple types (string, name, number, enum).

	/** Saves any Array variable (any element type) under FieldName. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (ArrayParm = "Value", DisplayName = "Set Array as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	void K2_SetArrayAsWildcard(const FString& FieldName, const TArray<int32>& Value) {}
	DECLARE_FUNCTION(execK2_SetArrayAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FArrayProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FArrayProperty* ContainerProp = CastField<FArrayProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		((UJsonData*)P_THIS_OBJECT)->SetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	/** Reads the array saved with Set Array as Wildcard. Returns false (leaving the array untouched) if the field is missing or is not a array. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (ArrayParm = "Value", DisplayName = "Get Array as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	bool K2_GetArrayAsWildcard(const FString& FieldName, TArray<int32>& Value) { return false; }
	DECLARE_FUNCTION(execK2_GetArrayAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FArrayProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FArrayProperty* ContainerProp = CastField<FArrayProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		*(bool*)RESULT_PARAM = ((UJsonData*)P_THIS_OBJECT)->GetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	/** Saves any Set variable (any element type) under FieldName. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (SetParam = "Value", DisplayName = "Set Set as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	void K2_SetSetAsWildcard(const FString& FieldName, const TSet<int32>& Value) {}
	DECLARE_FUNCTION(execK2_SetSetAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FSetProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FSetProperty* ContainerProp = CastField<FSetProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		((UJsonData*)P_THIS_OBJECT)->SetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	/** Reads the set saved with Set Set as Wildcard. Returns false (leaving the set untouched) if the field is missing or is not a set. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (SetParam = "Value", DisplayName = "Get Set as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	bool K2_GetSetAsWildcard(const FString& FieldName, TSet<int32>& Value) { return false; }
	DECLARE_FUNCTION(execK2_GetSetAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FSetProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FSetProperty* ContainerProp = CastField<FSetProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		*(bool*)RESULT_PARAM = ((UJsonData*)P_THIS_OBJECT)->GetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	/** Saves any Map variable (any key and value type) under FieldName. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (MapParam = "Value", DisplayName = "Set Map as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	void K2_SetMapAsWildcard(const FString& FieldName, const TMap<int32, int32>& Value) {}
	DECLARE_FUNCTION(execK2_SetMapAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FMapProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FMapProperty* ContainerProp = CastField<FMapProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		((UJsonData*)P_THIS_OBJECT)->SetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	/** Reads the map saved with Set Map as Wildcard. Returns false (leaving the map untouched) if the field is missing or is not a map. */
	UFUNCTION(BlueprintCallable, CustomThunk, meta = (MapParam = "Value", DisplayName = "Get Map as Wildcard"), category = "Hello Neighbor|JSON|Universal")
	bool K2_GetMapAsWildcard(const FString& FieldName, TMap<int32, int32>& Value) { return false; }
	DECLARE_FUNCTION(execK2_GetMapAsWildcard)
	{
		P_GET_PROPERTY(FStrProperty, FieldName);

		Stack.MostRecentProperty = nullptr;
		Stack.StepCompiledIn<FMapProperty>(nullptr);
		void* ContainerAddr = Stack.MostRecentPropertyAddress;
		FMapProperty* ContainerProp = CastField<FMapProperty>(Stack.MostRecentProperty);

		P_FINISH;

		if (!ContainerProp)
		{
			Stack.bArrayContextFailed = true;
			return;
		}
		P_NATIVE_BEGIN;
		*(bool*)RESULT_PARAM = ((UJsonData*)P_THIS_OBJECT)->GetContainerWildcard(FieldName, ContainerProp, ContainerAddr);
		P_NATIVE_END;
	}

	// Resolves a FString into Soft Reference.
	UFUNCTION(BlueprintPure, category="Hello Neighbor|JSON|Utils", meta=(CompactNodeTitle = "->"))
		static TSoftObjectPtr<UObject> ResolveStringSoftReference(const FString& String) 
		{
			FSoftObjectPath SoftRef;
			SoftRef.SetPath(String);

			return SoftRef.ResolveObject();
		}

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Utils", meta = (CompactNodeTitle = "->"))
		static TArray<TSoftObjectPtr<UObject>> ObjectArrayToSoftReferenceArray(TArray<UObject*> In) 
		{
			TArray<TSoftObjectPtr<UObject>> SoftArray;

			for (UObject* Object : In)
			{
				SoftArray.Add(TSoftObjectPtr<UObject>(Object));
			}
			return SoftArray;
		}

	UFUNCTION(BlueprintPure, category = "Hello Neighbor|JSON|Utils", meta = (CustomStructureParam = "Out", CompactNodeTitle = "->"))
		static void SoftReferenceArrayToObjectArray(TArray<TSoftObjectPtr<UObject>> In, TArray<UStruct*>& Out) 
		{
			TArray<UStruct*> ObjectArray;

			for (TSoftObjectPtr<UObject> Soft : In)
			{
				ObjectArray.Add((UStruct*)Soft.Get());
			}
			Out = ObjectArray;
		}

private:

	bool SetContainerWildcard(const FString& FieldName, FProperty* Property, void* ValuePtr);
	bool GetContainerWildcard(const FString& FieldName, FProperty* Property, void* ValuePtr);

	static TSharedRef<FJsonValue> SetupValueWildcard(FProperty* Property, void* ValuePtr);
	static TSharedRef<FJsonValue> ReceiveValueWildcard(FProperty* Property, TSharedPtr<FJsonValue> Value);

};