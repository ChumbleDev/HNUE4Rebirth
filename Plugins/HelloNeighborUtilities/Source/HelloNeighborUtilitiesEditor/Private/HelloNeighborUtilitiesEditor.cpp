#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

#include "Core/HNLog.h"
#include "Core/HNUtilitiesSettings.h"
#include "Save/HNSaveGameSubsystem.h"

#include "Framework/Notifications/NotificationManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "ToolMenus.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "HelloNeighborUtilitiesEditor"

class FHelloNeighborUtilitiesEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		RegisterStyle();
		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FHelloNeighborUtilitiesEditorModule::RegisterMenus));
	}

	virtual void ShutdownModule() override
	{
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);

		if (Style.IsValid())
		{
			FSlateStyleRegistry::UnRegisterSlateStyle(*Style);
			Style.Reset();
		}
	}

private:
	static FName StyleName() { return TEXT("HelloNeighborUtilitiesStyle"); }

	void RegisterStyle()
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("HelloNeighborUtilities"));
		if (!Plugin.IsValid())
		{
			return;
		}

		Style = MakeShared<FSlateStyleSet>(StyleName());
		Style->SetContentRoot(Plugin->GetBaseDir() / TEXT("Resources"));

		// Prefer the engine's own bin-with-red-X editor icon (loaded from the engine install, not redistributed);
		// fall back to the plugin's own drawn version.
		const FString EngineIcon = FPaths::EngineContentDir() / TEXT("Editor/Slate/Icons/icon_Delete_40x.png");
		const bool bUseEngineIcon = FPaths::FileExists(EngineIcon);
		const FString Icon40 = bUseEngineIcon ? EngineIcon : Style->RootToContentDir(TEXT("ClearSaves40"), TEXT(".png"));
		const FString Icon20 = bUseEngineIcon ? EngineIcon : Style->RootToContentDir(TEXT("ClearSaves20"), TEXT(".png"));
		const FString Icon16 = bUseEngineIcon ? EngineIcon : Style->RootToContentDir(TEXT("ClearSaves16"), TEXT(".png"));

		// Toolbar uses ".Small" for the compact layout; menu entries use the 16px image.
		Style->Set("HelloNeighbor.ClearSaves", new FSlateImageBrush(Icon40, FVector2D(40.f, 40.f)));
		Style->Set("HelloNeighbor.ClearSaves.Small", new FSlateImageBrush(Icon20, FVector2D(20.f, 20.f)));
		Style->Set("HelloNeighbor.ClearSaves.Menu", new FSlateImageBrush(Icon16, FVector2D(16.f, 16.f)));

		FSlateStyleRegistry::RegisterSlateStyle(*Style);
	}

	void RegisterMenus()
	{
		FToolMenuOwnerScoped OwnerScoped(this);

		UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar");
		FToolMenuSection& Section = Toolbar->FindOrAddSection("Settings");

		Section.AddEntry(FToolMenuEntry::InitComboButton(
			"HNClearSaves",
			FUIAction(),
			FNewToolMenuDelegate::CreateRaw(this, &FHelloNeighborUtilitiesEditorModule::FillClearSavesMenu),
			LOCTEXT("ClearSavesLabel", "Clear Saves"),
			LOCTEXT("ClearSavesTooltip", "Delete save files of this project (Hello Neighbor Utilities)"),
			FSlateIcon(StyleName(), "HelloNeighbor.ClearSaves")));
	}

	void FillClearSavesMenu(UToolMenu* Menu)
	{
		FToolMenuSection& Section = Menu->AddSection("HNClearSavesSection", LOCTEXT("ClearSavesSection", "Hello Neighbor Saves"));

		Section.AddMenuEntry(
			"HNClearSavesKeepTagged",
			LOCTEXT("ClearSaves", "Clear Saves"),
			LOCTEXT("ClearSavesDesc", "Delete saves, except those with a protected tag (Project Settings > Plugins > Hello Neighbor Utilities)."),
			FSlateIcon(StyleName(), "HelloNeighbor.ClearSaves.Menu"),
			FExecuteAction::CreateRaw(this, &FHelloNeighborUtilitiesEditorModule::ClearSaves, false));

		Section.AddMenuEntry(
			"HNClearAllSaves",
			LOCTEXT("ClearAllSaves", "Clear All Saves"),
			LOCTEXT("ClearAllSavesDesc", "Delete every save file, ignoring tags."),
			FSlateIcon(StyleName(), "HelloNeighbor.ClearSaves.Menu"),
			FExecuteAction::CreateRaw(this, &FHelloNeighborUtilitiesEditorModule::ClearSaves, true));
	}

	void ClearSaves(bool bAll)
	{
		const int32 Total = UHNSaveGameSubsystem::FindSaveFileNames().Num();

		FText Question;
		if (bAll)
		{
			Question = FText::Format(LOCTEXT("ConfirmAll", "Delete ALL {0} save file(s), including protected ones? This cannot be undone."), Total);
		}
		else
		{
			FString Protected;
			for (const FName& Tag : UHNUtilitiesSettings::Get()->ProtectedSaveTags)
			{
				Protected += (Protected.IsEmpty() ? TEXT("") : TEXT(", ")) + Tag.ToString();
			}
			Question = FText::Format(LOCTEXT("ConfirmSome", "Delete saves of this project, keeping those tagged: {0}? This cannot be undone."),
			                         FText::FromString(Protected.IsEmpty() ? TEXT("(no protected tags set)") : Protected));
		}

		if (Total == 0)
		{
			Notify(LOCTEXT("NoSaves", "No save files found."), false);
			return;
		}
		if (FMessageDialog::Open(EAppMsgType::YesNo, Question) != EAppReturnType::Yes)
		{
			return;
		}

		int32 Kept = 0, Unreadable = 0;
		const int32 Deleted = UHNSaveGameSubsystem::ClearSavesOnDisk(bAll, &Kept, &Unreadable);

		FText Result = FText::Format(LOCTEXT("Result", "Deleted {0} save(s), kept {1}."), Deleted, Kept);
		if (Unreadable > 0)
		{
			Result = FText::Format(LOCTEXT("ResultUnreadable", "{0} {1} could not be read (wrong key?) and were skipped. Use Clear All Saves to remove them."),
			                       Result, Unreadable);
		}
		UE_LOG(LogHNUtilities, Log, TEXT("%s"), *Result.ToString());
		Notify(Result, true);
	}

	static void Notify(const FText& Text, bool bSuccess)
	{
		FNotificationInfo Info(Text);
		Info.ExpireDuration = 5.f;
		Info.bUseSuccessFailIcons = true;
		if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
	}

	TSharedPtr<FSlateStyleSet> Style;
};

IMPLEMENT_MODULE(FHelloNeighborUtilitiesEditorModule, HelloNeighborUtilitiesEditor)

#undef LOCTEXT_NAMESPACE
