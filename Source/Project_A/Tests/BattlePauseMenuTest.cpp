#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../UI/ProjectMenus.h"
#include "../UI/ProjectUITheme.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Slider.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattlePauseMenuTest, "ProjectA.UI.Pause.NavigationAndQuitConfirmation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattlePauseMenuTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Instance);
    Context.OwningGameInstance = Instance;

    int32 Resumes = 0, Quits = 0;
    auto* Theme = NewObject<UProjectUITheme>(World);
    Theme->Initialize();
    auto* Menu = CreateWidget<UPauseMenu>(World);
    if (!Menu)
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
        AddError(TEXT("Pause menu could not be created"));
        return false;
    }
    FProjectMenuActions Actions;
    Actions.Quit = FSimpleDelegate::CreateLambda([&Quits] { ++Quits; });
    Menu->Configure(*Theme, Actions, FSimpleDelegate::CreateLambda([&Resumes] { ++Resumes; }));
    Menu->TakeWidget();
    Menu->ConfirmQuit();
    TestEqual(TEXT("Exit requires opening the confirmation first"), Quits, 0);
    Menu->RequestQuit();
    TestTrue(TEXT("First exit request opens confirmation"), Menu->IsConfirmingQuit());
    TestEqual(TEXT("Opening confirmation does not exit"), Quits, 0);
    Menu->GoBack();
    TestFalse(TEXT("Escape cancels confirmation"), Menu->IsConfirmingQuit());
    TestEqual(TEXT("Cancelling confirmation keeps game paused"), Resumes, 0);
    Menu->ShowAudioSettings();
    TestTrue(TEXT("Sound settings stay inside the pause menu"), Menu->IsShowingAudioSettings());
    int32 Sliders = 0;
    Menu->WidgetTree->ForEachWidget([&Sliders](UWidget* Widget) { if (Cast<USlider>(Widget)) ++Sliders; });
    TestEqual(TEXT("All four audio channels can be adjusted"), Sliders, 4);
    Menu->GoBack();
    TestFalse(TEXT("Escape returns from audio settings to the menu"), Menu->IsShowingAudioSettings());
    TestEqual(TEXT("Returning from audio does not resume combat"), Resumes, 0);
    Menu->GoBack();
    TestEqual(TEXT("Escape on the root menu resumes once"), Resumes, 1);
    Menu->RequestQuit();
    Menu->ConfirmQuit();
    TestEqual(TEXT("Confirmed exit invokes the exit action once"), Quits, 1);

    World->BeginTearingDown();
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
