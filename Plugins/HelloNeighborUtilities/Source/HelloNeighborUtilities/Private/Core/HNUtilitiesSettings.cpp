#include "Core/HNUtilitiesSettings.h"

UHNUtilitiesSettings::UHNUtilitiesSettings()
	: EncryptionKey(TEXT("ChangeMeInProjectSettings_32bytes!"))
	, SaveVersion(1)
	, AutosaveSlotRotationSeconds(600.f)
	, AutosaveSlotCount(3)
	, MaxUserSaves(1000)
	, bAutoLoadLatestSaveOnLevelStart(false)
	, bVerboseLogging(false)
{
}
