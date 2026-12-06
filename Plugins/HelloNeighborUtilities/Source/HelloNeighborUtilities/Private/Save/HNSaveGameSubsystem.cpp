#include "Save/HNSaveGameSubsystem.h"

#include "Core/HNLog.h"
#include "Core/HNUtilitiesSettings.h"
#include "Json/JsonData.h"
#include "Save/HNSaveWorldSubsystem.h"

#include "Algo/Sort.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFilemanager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/AES.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* AutosavePrefix = TEXT("autosave");
	const TCHAR* UsersavePrefix = TEXT("sf_");
	const TCHAR* GameParamsFile = TEXT("gp");
	const TCHAR* OtherSettingsFile = TEXT("os");

	bool IsSaveFileUsable(const FString& SaveName)
	{
		return !SaveName.IsEmpty() && FPlatformFileManager::Get().GetPlatformFile().FileExists(*UHNSaveGameSubsystem::GetSavePath(SaveName));
	}

	FString NormalizeSaveName(const FString& Name)
	{
		return FPaths::GetBaseFilename(Name.TrimStartAndEnd());
	}

	bool LevelNamesMatch(const FString& A, const FString& B)
	{
		return A.Equals(B, ESearchCase::IgnoreCase) || FPaths::GetBaseFilename(A).Equals(FPaths::GetBaseFilename(B), ESearchCase::IgnoreCase);
	}

	bool JsonToString(const TSharedPtr<FJsonObject>& Json, FString& OutString)
	{
		if (!Json.IsValid())
		{
			return false;
		}
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutString);
		return FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);
	}

	bool StringToJson(const FString& String, TSharedPtr<FJsonObject>& OutJson)
	{
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(String);
		return FJsonSerializer::Deserialize(Reader, OutJson) && OutJson.IsValid();
	}
}

// -------------------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------------------

void UHNSaveGameSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	GameParams = NewObject<UJsonData>(this);
	OtherSettings = NewObject<UJsonData>(this);

	ReadSettingsFile(GameParamsFile, GameParams);
	ReadSettingsFile(OtherSettingsFile, OtherSettings);

	LoadSlotIndex();

	const UHNUtilitiesSettings* Settings = UHNUtilitiesSettings::Get();
	int32 SavedSlot = 0;
	OtherSettings->GetValueAsInteger(TEXT("SlotSave"), SavedSlot);
	CurrentAutosaveSlot = FMath::Clamp(SavedSlot, 0, FMath::Max(0, Settings->AutosaveSlotCount - 1));

	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().SetTimer(AutosaveRotationTimer, this, &UHNSaveGameSubsystem::AdvanceAutosaveSlot,
		                               Settings->AutosaveSlotRotationSeconds, true);
	}
}

void UHNSaveGameSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(AutosaveRotationTimer);
	}

	SaveSettingsInternal();
	Super::Deinitialize();
}

// -------------------------------------------------------------------------------------------------------------
// Paths / crypto helpers
// -------------------------------------------------------------------------------------------------------------

FString UHNSaveGameSubsystem::GetSavePath(const FString& SaveName)
{
	return FString::Printf(TEXT("%s/SaveGames/%s.sav"), *FPaths::ProjectSavedDir(), *SaveName);
}

void UHNSaveGameSubsystem::FillAesKey(ANSICHAR (&OutKey)[33])
{
	// AES-256 needs exactly 32 bytes. Longer keys are truncated, shorter ones padded with '0'.
	FTCHARToUTF8 Utf8(*UHNUtilitiesSettings::Get()->EncryptionKey);
	const int32 Copy = FMath::Min(Utf8.Length(), 32);
	FMemory::Memcpy(OutKey, Utf8.Get(), Copy);
	for (int32 i = Copy; i < 32; ++i)
	{
		OutKey[i] = '0';
	}
	for (int32 i = 0; i < 32; ++i)
	{
		if (OutKey[i] == '\0')
		{
			OutKey[i] = '0';
		}
	}
	OutKey[32] = '\0';
}

bool UHNSaveGameSubsystem::DecryptSaveFile(const FString& SaveName, FString& JsonString)
{
	if (SaveName.IsEmpty())
	{
		return false;
	}

	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *GetSavePath(SaveName)) || Data.Num() == 0 || (Data.Num() % FAES::AESBlockSize) != 0)
	{
		return false;
	}

	ANSICHAR Key[33];
	FillAesKey(Key);
	FAES::DecryptData(Data.GetData(), Data.Num(), Key);

	// PKCS#7-style padding written by WriteSave.
	const int32 PaddingSize = Data.Last();
	if (PaddingSize > 0 && PaddingSize <= static_cast<int32>(FAES::AESBlockSize))
	{
		bool bValidPadding = true;
		for (int32 i = 0; i < PaddingSize; ++i)
		{
			if (Data[Data.Num() - 1 - i] != PaddingSize)
			{
				bValidPadding = false;
				break;
			}
		}
		if (bValidPadding)
		{
			Data.SetNum(Data.Num() - PaddingSize, false);
		}
	}

	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Data.GetData()), Data.Num());
	const FString Base64String(Converter.Length(), Converter.Get());

	return FBase64::Decode(Base64String, JsonString);
}

bool UHNSaveGameSubsystem::DecryptSaveAsString(const FString& SaveName, FString& JsonString) const
{
	return DecryptSaveFile(SaveName, JsonString);
}

bool UHNSaveGameSubsystem::ReadSaveFile(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson)
{
	FString JsonString;
	if (!DecryptSaveFile(SaveName, JsonString))
	{
		return false;
	}
	return StringToJson(JsonString, OutJson);
}

bool UHNSaveGameSubsystem::ReadSave(const FString& SaveName, TSharedPtr<FJsonObject>& OutJson) const
{
	return ReadSaveFile(SaveName, OutJson);
}

bool UHNSaveGameSubsystem::WriteSave(ESaveType Type, const FString& FileName, const TSharedPtr<FJsonObject>& Json)
{
	FString JsonString;
	if (!JsonToString(Json, JsonString))
	{
		OnSaveGame.Broadcast(false);
		return false;
	}

	const FString Base64String = FBase64::Encode(JsonString);

	TArray<uint8> Data;
	FTCHARToUTF8 Utf8(*Base64String);
	Data.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());

	const int32 PaddingSize = FAES::AESBlockSize - (Data.Num() % FAES::AESBlockSize);
	for (int32 i = 0; i < PaddingSize; ++i)
	{
		Data.Add(static_cast<uint8>(PaddingSize));
	}

	ANSICHAR Key[33];
	FillAesKey(Key);
	FAES::EncryptData(Data.GetData(), Data.Num(), Key);

	const bool bAutosave = (Type == ESaveType::Auto);

	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*FPaths::GetPath(GetSavePath(FileName)));
	if (!FFileHelper::SaveArrayToFile(Data, *GetSavePath(FileName)))
	{
		UE_LOG(LogHNUtilities, Error, TEXT("Failed to write save file '%s'"), *FileName);
		OnSaveGame.Broadcast(false);
		return false;
	}

	const FSaveSlotData NewData = SlotDataFromJson(*Json, FileName, bAutosave);
	(bAutosave ? AutosavesData : UsersavesData).Add(FileName, NewData);
	ActiveSlot = NewData;

	SaveSettingsInternal();

	if (UHNUtilitiesSettings::Get()->bVerboseLogging)
	{
		UE_LOG(LogHNUtilities, Log, TEXT("Saved '%s'"), *FileName);
	}

	OnSaveGame.Broadcast(true);
	return true;
}

// -------------------------------------------------------------------------------------------------------------
// Slot index
// -------------------------------------------------------------------------------------------------------------

FSaveSlotData UHNSaveGameSubsystem::SlotDataFromJson(const FJsonObject& Json, const FString& FileName, bool bAutosave)
{
	FSaveSlotData Data;
	Data.FileName = FileName;
	Data.bAutosave = bAutosave;

	int32 Version = 0;
	Json.TryGetNumberField(TEXT("Version"), Version);
	Data.Version = Version;
	Json.TryGetStringField(TEXT("StartMap"), Data.LevelName);

	const TArray<TSharedPtr<FJsonValue>>* TagValues = nullptr;
	if (Json.TryGetArrayField(TEXT("Tags"), TagValues) && TagValues)
	{
		for (const TSharedPtr<FJsonValue>& Value : *TagValues)
		{
			FString TagString;
			if (Value.IsValid() && Value->TryGetString(TagString) && !TagString.IsEmpty())
			{
				Data.Tags.AddUnique(FName(*TagString));
			}
		}
	}

	const TSharedPtr<FJsonObject>* DateTimeObject = nullptr;
	if (Json.TryGetObjectField(TEXT("DateTime"), DateTimeObject) && DateTimeObject)
	{
		(*DateTimeObject)->TryGetStringField(TEXT("Date"), Data.Date);
		if (!(*DateTimeObject)->TryGetStringField(TEXT("Time"), Data.Time))
		{
			// The original code wrote/read this key with a typo.
			(*DateTimeObject)->TryGetStringField(TEXT("TIme"), Data.Time);
		}
	}
	return Data;
}

bool UHNSaveGameSubsystem::BuildSlotData(const FString& FileName, bool bAutosave, FSaveSlotData& OutData) const
{
	TSharedPtr<FJsonObject> Json;
	if (!ReadSave(FileName, Json))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Could not read save '%s' (wrong key or corrupted file)"), *FileName);
		return false;
	}
	OutData = SlotDataFromJson(*Json, FileName, bAutosave);
	return true;
}

TArray<FString> UHNSaveGameSubsystem::FindSaveFileNames()
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *FString::Printf(TEXT("%s/SaveGames/*.sav"), *FPaths::ProjectSavedDir()), true, false);

	TArray<FString> Names;
	for (const FString& File : Files)
	{
		const FString Name = FPaths::GetBaseFilename(File);
		// gp / os are the settings files, not save slots.
		if (!Name.Equals(GameParamsFile, ESearchCase::IgnoreCase) && !Name.Equals(OtherSettingsFile, ESearchCase::IgnoreCase))
		{
			Names.Add(Name);
		}
	}
	return Names;
}

FSaveSlotData UHNSaveGameSubsystem::ReadSlotDataFromDisk(const FString& SaveName, bool& bOutReadable)
{
	TSharedPtr<FJsonObject> Json;
	bOutReadable = ReadSaveFile(SaveName, Json) && Json.IsValid();
	return bOutReadable ? SlotDataFromJson(*Json, SaveName, SaveName.StartsWith(AutosavePrefix)) : FSaveSlotData();
}

void UHNSaveGameSubsystem::LoadSlotIndex()
{
	AutosavesData.Empty();
	UsersavesData.Empty();

	for (const FString& FileName : FindSaveFileNames())
	{
		bool bReadable = false;
		const FSaveSlotData Data = ReadSlotDataFromDisk(FileName, bReadable);
		if (!bReadable)
		{
			UE_LOG(LogHNUtilities, Warning, TEXT("Could not read save '%s' (wrong key or corrupted file)"), *FileName);
			continue;
		}
		(Data.bAutosave ? AutosavesData : UsersavesData).Add(FileName, Data);
	}
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetAllSaves(bool bIncludeAutoSave, bool bSort, bool bCheckExists) const
{
	TArray<FSaveSlotData> Result;
	UsersavesData.GenerateValueArray(Result);

	if (bIncludeAutoSave)
	{
		TArray<FSaveSlotData> Autosaves;
		AutosavesData.GenerateValueArray(Autosaves);
		Result.Append(Autosaves);
	}

	if (bCheckExists)
	{
		Result.RemoveAll([](const FSaveSlotData& Element) { return !IsSaveFileUsable(Element.FileName); });
	}

	if (bSort)
	{
		Algo::Sort(Result, [](const FSaveSlotData& A, const FSaveSlotData& B) { return A.GetDateTime() > B.GetDateTime(); });
	}

	return Result;
}

int32 UHNSaveGameSubsystem::GetSaveCount() const
{
	return AutosavesData.Num() + UsersavesData.Num();
}

int32 UHNSaveGameSubsystem::GetMaxSaves() const
{
	return UHNUtilitiesSettings::Get()->MaxUserSaves;
}

FSaveSlotData UHNSaveGameSubsystem::GetInfoSaveFile(const FString& SaveName) const
{
	if (const FSaveSlotData* Found = AutosavesData.Find(SaveName))
	{
		return *Found;
	}
	if (const FSaveSlotData* Found = UsersavesData.Find(SaveName))
	{
		return *Found;
	}

	UE_LOG(LogHNUtilities, Warning, TEXT("Save file '%s' not found"), *SaveName);
	return FSaveSlotData();
}

bool UHNSaveGameSubsystem::DoesSaveExist(const FString& SaveName) const
{
	return (AutosavesData.Contains(SaveName) || UsersavesData.Contains(SaveName)) && IsSaveFileUsable(SaveName);
}

FString UHNSaveGameSubsystem::MakeUserSaveFileName(const FString& Prefix, int32 Slot) const
{
	FString Clean = FPaths::MakeValidFileName(Prefix.TrimStartAndEnd());
	if (Clean.IsEmpty() || Clean.StartsWith(AutosavePrefix, ESearchCase::IgnoreCase)
		|| Clean.Equals(GameParamsFile, ESearchCase::IgnoreCase) || Clean.Equals(OtherSettingsFile, ESearchCase::IgnoreCase))
	{
		Clean = Clean.IsEmpty() ? FString(UsersavePrefix) : FString(UsersavePrefix) + Clean;
	}
	if (!Clean.EndsWith(TEXT("_")))
	{
		Clean += TEXT("_");
	}

	if (Slot < 0)
	{
		Slot = 0;
		for (const TPair<FString, FSaveSlotData>& Pair : UsersavesData)
		{
			FString Number = Pair.Key;
			if (Number.RemoveFromStart(Clean, ESearchCase::IgnoreCase) && Number.IsNumeric())
			{
				Slot = FMath::Max(Slot, FCString::Atoi(*Number) + 1);
			}
		}
	}
	return FString::Printf(TEXT("%s%d"), *Clean, Slot);
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetSavesWithTag(FName Tag, bool bIncludeAutosaves) const
{
	TArray<FSaveSlotData> Result = GetAllSaves(bIncludeAutosaves, true, true);
	Result.RemoveAll([Tag](const FSaveSlotData& Slot) { return !Slot.HasTag(Tag); });
	return Result;
}

const FSaveSlotData* UHNSaveGameSubsystem::FindSlot(const FString& NormalizedName) const
{
	for (const TMap<FString, FSaveSlotData>* Map : { &UsersavesData, &AutosavesData })
	{
		if (const FSaveSlotData* Exact = Map->Find(NormalizedName))
		{
			return Exact;
		}
		for (const TPair<FString, FSaveSlotData>& Pair : *Map)
		{
			if (Pair.Key.Equals(NormalizedName, ESearchCase::IgnoreCase))
			{
				return &Pair.Value;
			}
		}
	}
	return nullptr;
}

FSaveSlotData UHNSaveGameSubsystem::GetSaveByName(const FString& SaveName, bool& bFound)
{
	const FString Name = NormalizeSaveName(SaveName);
	bFound = false;
	if (Name.IsEmpty())
	{
		return FSaveSlotData();
	}

	const FSaveSlotData* Slot = FindSlot(Name);
	if (!Slot)
	{
		LoadSlotIndex();
		Slot = FindSlot(Name);
	}
	if (Slot && IsSaveFileUsable(Slot->FileName))
	{
		bFound = true;
		return *Slot;
	}
	return FSaveSlotData();
}

UJsonData* UHNSaveGameSubsystem::GetSaveData(const FString& SaveName, bool& bFound)
{
	bFound = false;
	TSharedPtr<FJsonObject> Root;
	const FString Name = NormalizeSaveName(SaveName);
	const bool bRead = Name.IsEmpty() ? ReadActiveOrLatestSave(Root) : ReadSave(Name, Root);
	if (!bRead || !Root.IsValid())
	{
		return nullptr;
	}
	UJsonData* Json = NewObject<UJsonData>(this);
	Json->JsonParsed = Root;
	bFound = true;
	return Json;
}

bool UHNSaveGameSubsystem::HasAnySaves() const
{
	return GetAllSaves(true, false, true).Num() > 0;
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetUserSaves() const
{
	TArray<FSaveSlotData> Result = GetAllSaves(false, true, true);
	return Result;
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetAutosaves() const
{
	TArray<FSaveSlotData> Result = GetAllSaves(true, true, true);
	Result.RemoveAll([](const FSaveSlotData& Slot) { return !Slot.bAutosave; });
	return Result;
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetSavesByLevel(const FString& LevelName, bool bIncludeAutosaves) const
{
	TArray<FSaveSlotData> Result = GetAllSaves(bIncludeAutosaves, true, true);
	Result.RemoveAll([&LevelName](const FSaveSlotData& Slot) { return !LevelNamesMatch(Slot.LevelName, LevelName); });
	return Result;
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetSavesWithAnyTag(const TArray<FName>& Tags, bool bIncludeAutosaves) const
{
	TArray<FSaveSlotData> Result = GetAllSaves(bIncludeAutosaves, true, true);
	Result.RemoveAll([&Tags](const FSaveSlotData& Slot)
	{
		for (const FName& Tag : Tags)
		{
			if (Slot.HasTag(Tag))
			{
				return false;
			}
		}
		return true;
	});
	return Result;
}

TArray<FSaveSlotData> UHNSaveGameSubsystem::GetSavesWithAllTags(const TArray<FName>& Tags, bool bIncludeAutosaves) const
{
	TArray<FSaveSlotData> Result = GetAllSaves(bIncludeAutosaves, true, true);
	Result.RemoveAll([&Tags](const FSaveSlotData& Slot)
	{
		for (const FName& Tag : Tags)
		{
			if (!Slot.HasTag(Tag))
			{
				return true;
			}
		}
		return false;
	});
	return Result;
}

FSaveSlotData UHNSaveGameSubsystem::GetLatestSaveWithTag(FName Tag, bool& bFound, bool bIncludeAutosaves) const
{
	const TArray<FSaveSlotData> Saves = GetSavesWithTag(Tag, bIncludeAutosaves);
	bFound = Saves.Num() > 0;
	return bFound ? Saves[0] : FSaveSlotData();
}

FSaveSlotData UHNSaveGameSubsystem::GetLatestUserSave(bool& bFound) const
{
	const TArray<FSaveSlotData> Saves = GetUserSaves();
	bFound = Saves.Num() > 0;
	return bFound ? Saves[0] : FSaveSlotData();
}

FSaveSlotData UHNSaveGameSubsystem::GetLatestAutosave(bool& bFound) const
{
	const TArray<FSaveSlotData> Saves = GetAutosaves();
	bFound = Saves.Num() > 0;
	return bFound ? Saves[0] : FSaveSlotData();
}

FSaveSlotData UHNSaveGameSubsystem::GetOldestSave(bool& bFound, bool bIncludeAutosaves) const
{
	const TArray<FSaveSlotData> Saves = GetAllSaves(bIncludeAutosaves, true, true);
	bFound = Saves.Num() > 0;
	return bFound ? Saves.Last() : FSaveSlotData();
}

bool UHNSaveGameSubsystem::ContinueLatestSaveWithTag(FName Tag, bool bIncludeAutosaves)
{
	bool bFound = false;
	const FSaveSlotData Slot = GetLatestSaveWithTag(Tag, bFound, bIncludeAutosaves);
	if (!bFound)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("ContinueLatestSaveWithTag: no save carries the tag '%s'."), *Tag.ToString());
		return false;
	}
	return LoadSlotFile(Slot.FileName);
}

bool UHNSaveGameSubsystem::RenameSave(const FString& SaveName, const FString& NewName)
{
	bool bFound = false;
	FSaveSlotData Slot = GetSaveByName(SaveName, bFound);
	if (!bFound || Slot.bAutosave)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RenameSave: '%s' is not a user save."), *SaveName);
		return false;
	}

	const FString Clean = FPaths::MakeValidFileName(NormalizeSaveName(NewName));
	if (Clean.IsEmpty() || Clean.StartsWith(AutosavePrefix, ESearchCase::IgnoreCase)
		|| Clean.Equals(GameParamsFile, ESearchCase::IgnoreCase) || Clean.Equals(OtherSettingsFile, ESearchCase::IgnoreCase))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RenameSave: '%s' is not a valid or is a reserved save name."), *NewName);
		return false;
	}
	if (FindSlot(Clean) || IsSaveFileUsable(Clean))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RenameSave: a save named '%s' already exists."), *Clean);
		return false;
	}

	if (!IFileManager::Get().Move(*GetSavePath(Clean), *GetSavePath(Slot.FileName)))
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("RenameSave: could not move the file of '%s'."), *Slot.FileName);
		return false;
	}

	const bool bWasActive = ActiveSlot.IsValidSlot() && ActiveSlot.FileName.Equals(Slot.FileName, ESearchCase::IgnoreCase);
	UsersavesData.Remove(Slot.FileName);
	Slot.FileName = Clean;
	UsersavesData.Add(Clean, Slot);
	if (bWasActive)
	{
		ActiveSlot = Slot;
	}
	SaveSettingsInternal();
	return true;
}

bool UHNSaveGameSubsystem::SetSaveTags(const FString& SaveName, const TArray<FName>& Tags)
{
	bool bFound = false;
	const FSaveSlotData Slot = GetSaveByName(SaveName, bFound);
	TSharedPtr<FJsonObject> Root;
	if (!bFound || !ReadSave(Slot.FileName, Root) || !Root.IsValid())
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("SetSaveTags: could not read save '%s'."), *SaveName);
		return false;
	}

	TArray<FName> Final = Tags;
	if (Slot.bAutosave)
	{
		Final.AddUnique(FName(TEXT("Autosave")));
	}
	TArray<TSharedPtr<FJsonValue>> Values;
	TSet<FName> Seen;
	for (const FName& Tag : Final)
	{
		if (!Tag.IsNone() && !Seen.Contains(Tag))
		{
			Seen.Add(Tag);
			Values.Add(MakeShared<FJsonValueString>(Tag.ToString()));
		}
	}
	Root->SetArrayField(TEXT("Tags"), Values);

	// WriteSave makes the written file the active save; rewriting tags must not change what is active.
	const FSaveSlotData PreviousActive = ActiveSlot;
	const bool bOk = WriteSave(Slot.bAutosave ? ESaveType::Auto : ESaveType::User, Slot.FileName, Root);
	ActiveSlot = PreviousActive;
	return bOk;
}

bool UHNSaveGameSubsystem::AddSaveTag(const FString& SaveName, FName Tag)
{
	bool bFound = false;
	FSaveSlotData Slot = GetSaveByName(SaveName, bFound);
	if (!bFound || Tag.IsNone())
	{
		return false;
	}
	TArray<FName> Tags = Slot.Tags;
	Tags.AddUnique(Tag);
	return SetSaveTags(Slot.FileName, Tags);
}

bool UHNSaveGameSubsystem::RemoveSaveTag(const FString& SaveName, FName Tag)
{
	bool bFound = false;
	FSaveSlotData Slot = GetSaveByName(SaveName, bFound);
	if (!bFound)
	{
		return false;
	}
	TArray<FName> Tags = Slot.Tags;
	Tags.Remove(Tag);
	return SetSaveTags(Slot.FileName, Tags);
}

bool UHNSaveGameSubsystem::IsSaveProtected(const FSaveSlotData& Slot)
{
	for (const FName& Protected : UHNUtilitiesSettings::Get()->ProtectedSaveTags)
	{
		if (Slot.HasTag(Protected))
		{
			return true;
		}
	}
	return false;
}

int32 UHNSaveGameSubsystem::ClearSavesOnDisk(bool bIncludeProtected, int32* OutKept, int32* OutUnreadable)
{
	int32 Deleted = 0, Kept = 0, Unreadable = 0;
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

	for (const FString& Name : FindSaveFileNames())
	{
		bool bReadable = false;
		const FSaveSlotData Data = ReadSlotDataFromDisk(Name, bReadable);

		bool bDelete = bIncludeProtected;
		if (!bIncludeProtected)
		{
			if (!bReadable)
			{
				++Unreadable; // can't know its tags, so it is left alone
			}
			bDelete = bReadable && !IsSaveProtected(Data);
		}

		if (bDelete && PlatformFile.DeleteFile(*GetSavePath(Name)))
		{
			++Deleted;
		}
		else
		{
			++Kept;
		}
	}

	if (OutKept) { *OutKept = Kept; }
	if (OutUnreadable) { *OutUnreadable = Unreadable; }
	return Deleted;
}

int32 UHNSaveGameSubsystem::ClearSaves(bool bIncludeProtected)
{
	const int32 Deleted = ClearSavesOnDisk(bIncludeProtected);

	LoadSlotIndex();
	if (ActiveSlot.IsValidSlot() && !IsSaveFileUsable(ActiveSlot.FileName))
	{
		ActiveSlot = FSaveSlotData();
	}
	SaveSettingsInternal();
	return Deleted;
}

// -------------------------------------------------------------------------------------------------------------
// Actions
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveGameSubsystem::LoadSlotFile(const FString& FileName)
{
	auto Fail = [](const FString& Reason)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("Load failed: %s"), *Reason);
#if !UE_BUILD_SHIPPING
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Red, FString::Printf(TEXT("Load failed: %s"), *Reason));
		}
#endif
		return false;
	};

	// Accept "sf_0", "sf_0.sav", " SF_0 " and full paths.
	FString Name = FPaths::GetBaseFilename(FileName.TrimStartAndEnd());
	if (Name.IsEmpty())
	{
		return Fail(TEXT("Save name is empty."));
	}

	// The index can be stale (files added or removed outside the game, or a different save session): refresh once on a miss.
	if (!AutosavesData.Contains(Name) && !UsersavesData.Contains(Name))
	{
		LoadSlotIndex();
	}

	if (!AutosavesData.Contains(Name) && !UsersavesData.Contains(Name))
	{
		return Fail(FString::Printf(TEXT("No readable save named '%s' in %s/SaveGames (%d known: %d user, %d autosave). If the file exists, the Encryption Key may not match the one it was saved with."),
		                            *Name, *FPaths::ProjectSavedDir(), GetSaveCount(), UsersavesData.Num(), AutosavesData.Num()));
	}

	const FSaveSlotData Info = GetInfoSaveFile(Name);
	if (!IsSaveFileUsable(Name))
	{
		return Fail(FString::Printf(TEXT("Save file '%s' no longer exists on disk."), *Name));
	}
	if (Info.LevelName.IsEmpty())
	{
		return Fail(FString::Printf(TEXT("Save '%s' has no StartMap (level) stored."), *Name));
	}

	UGameInstance* GI = GetGameInstance();
	if (!GI || !GI->GetWorld())
	{
		return Fail(TEXT("No world to open the level in."));
	}

	ActiveSlot = Info;

	// The save belongs to the level we are already in: restore in place instead of reopening it.
	// Reopening would re-run this level's BeginPlay, and anything that calls Load from BeginPlay
	// (e.g. a GameMode) would then reload forever.
	if (UHNSaveWorldSubsystem* WorldSys = GI->GetWorld()->GetSubsystem<UHNSaveWorldSubsystem>())
	{
		if (WorldSys->GetLevelKey().Equals(Info.LevelName, ESearchCase::IgnoreCase))
		{
			UE_LOG(LogHNUtilities, Log, TEXT("Loading save '%s' into the current level '%s' (no reopen)"), *Name, *Info.LevelName);
			WorldSys->ApplyActiveSaveInPlace();
			return true;
		}
	}

	UE_LOG(LogHNUtilities, Log, TEXT("Loading save '%s' -> opening level '%s'"), *Name, *Info.LevelName);
	UGameplayStatics::OpenLevel(GI->GetWorld(), FName(*Info.LevelName));
	return true;
}

bool UHNSaveGameSubsystem::LoadActiveSave()
{
	if (!HasActiveSave())
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("LoadActiveSave: there is no active save (nothing was loaded or saved this session). Use Load Save or Continue Latest Save."));
		return false;
	}
	return LoadSlotFile(ActiveSlot.FileName);
}

FSaveSlotData UHNSaveGameSubsystem::GetLatestSave(bool& bFound, bool bIncludeAutosaves) const
{
	const TArray<FSaveSlotData> Saves = GetAllSaves(bIncludeAutosaves, true, true);
	bFound = Saves.Num() > 0;
	return bFound ? Saves[0] : FSaveSlotData();
}

bool UHNSaveGameSubsystem::ContinueLatestSave()
{
	const TArray<FSaveSlotData> Saves = GetAllSaves(true, true, true);
	if (Saves.Num() == 0)
	{
		UE_LOG(LogHNUtilities, Warning, TEXT("ContinueLatestSave: no saves found."));
		return false;
	}
	return LoadSlotFile(Saves[0].FileName);
}

void UHNSaveGameSubsystem::ClearActiveSave()
{
	ActiveSlot = FSaveSlotData();
}

void UHNSaveGameSubsystem::DeleteSave(const FString& InSaveName)
{
	const FString SaveName = NormalizeSaveName(InSaveName);
	AutosavesData.Remove(SaveName);
	UsersavesData.Remove(SaveName);

	if (ActiveSlot.FileName == SaveName)
	{
		ActiveSlot = FSaveSlotData();
	}

	FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*GetSavePath(SaveName));
	SaveSettingsInternal();
}

void UHNSaveGameSubsystem::ClearCurrentAutosaveSlot()
{
	DeleteSave(FString::Printf(TEXT("%s%d"), AutosavePrefix, CurrentAutosaveSlot));
}

void UHNSaveGameSubsystem::SetCurrentAutosaveSlot(int32 NewSlot)
{
	const int32 Count = FMath::Max(1, UHNUtilitiesSettings::Get()->AutosaveSlotCount);
	CurrentAutosaveSlot = FMath::Clamp(NewSlot, 0, Count - 1);
}

void UHNSaveGameSubsystem::AdvanceAutosaveSlot()
{
	const int32 Count = FMath::Max(1, UHNUtilitiesSettings::Get()->AutosaveSlotCount);
	CurrentAutosaveSlot = (CurrentAutosaveSlot + 1) % Count;
}

bool UHNSaveGameSubsystem::ReadActiveOrLatestSave(TSharedPtr<FJsonObject>& OutJson) const
{
	FString SaveName = ActiveSlot.FileName;
	if (SaveName.IsEmpty())
	{
		const TArray<FSaveSlotData> Saves = GetAllSaves(true, true, true);
		if (Saves.Num() == 0)
		{
			return false;
		}
		SaveName = Saves[0].FileName;
	}
	return ReadSave(SaveName, OutJson);
}

// -------------------------------------------------------------------------------------------------------------
// Settings files (gp.sav / os.sav): Base64 JSON, not encrypted (same as the original)
// -------------------------------------------------------------------------------------------------------------

bool UHNSaveGameSubsystem::ReadSettingsFile(const FString& FileName, UJsonData* Target) const
{
	Target->JsonParsed = MakeShared<FJsonObject>();

	FString Base64String;
	if (!FFileHelper::LoadFileToString(Base64String, *GetSavePath(FileName)))
	{
		return false;
	}

	FString Decoded;
	TSharedPtr<FJsonObject> Parsed;
	if (!FBase64::Decode(Base64String, Decoded) || !StringToJson(Decoded, Parsed))
	{
		return false;
	}

	Target->JsonParsed = Parsed;
	return true;
}

void UHNSaveGameSubsystem::WriteSettingsFile(const FString& FileName, UJsonData* Source) const
{
	FString JsonString;
	if (!Source || !JsonToString(Source->JsonParsed, JsonString))
	{
		return;
	}

	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*FPaths::GetPath(GetSavePath(FileName)));
	FFileHelper::SaveStringToFile(FBase64::Encode(JsonString), *GetSavePath(FileName));
}

void UHNSaveGameSubsystem::SaveSettingsInternal()
{
	if (!OtherSettings || !GameParams)
	{
		return;
	}

	OtherSettings->SetValueAsInteger(TEXT("SlotSave"), CurrentAutosaveSlot);

	UJsonData* Saves = nullptr;
	if (OtherSettings->CreateObjectValue(TEXT("Saves"), Saves))
	{
		const TArray<FSaveSlotData> AllSaves = GetAllSaves(false, false, false);
		for (int32 i = 0; i < AllSaves.Num(); ++i)
		{
			Saves->SetValueAsString(FString::FromInt(i), AllSaves[i].FileName);
		}
	}

	WriteSettingsFile(GameParamsFile, GameParams);
	WriteSettingsFile(OtherSettingsFile, OtherSettings);
}

void UHNSaveGameSubsystem::SaveSettingsGame()
{
	SaveSettingsInternal();
}
