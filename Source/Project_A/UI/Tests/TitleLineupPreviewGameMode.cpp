#include "TitleLineupPreviewGameMode.h"

#include "../ProjectTitleScreen.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

ATitleLineupPreviewGameMode::ATitleLineupPreviewGameMode()
{
    DefaultPawnClass = nullptr;
}

void ATitleLineupPreviewGameMode::PostLogin(APlayerController* Player)
{
    Super::PostLogin(Player);
    if (!Player || !Player->IsLocalController() || !FApp::CanEverRender()) return;

    static const FName CameraTag(TEXT("TitleLineupCamera"));
    for (ACameraActor* Camera : TActorRange<ACameraActor>(GetWorld()))
    {
        if (Camera->ActorHasTag(CameraTag))
        {
            Player->SetViewTarget(Camera);
            break;
        }
    }

    UProjectTitleScreen* Title = CreateWidget<UProjectTitleScreen>(Player);
    if (!Title) return;

    Title->SetIsFocusable(true);
    Title->AddToPlayerScreen();
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Title->TakeWidget());
    Player->SetInputMode(Input);
    Player->bShowMouseCursor = true;

#if !UE_BUILD_SHIPPING
    FString ScreenshotPath;
    if (FParse::Value(FCommandLine::Get(), TEXT("TitleLineupCapture="), ScreenshotPath))
    {
        FTimerHandle CaptureTimer;
        GetWorldTimerManager().SetTimer(CaptureTimer, [ScreenshotPath]
        {
            FScreenshotRequest::RequestScreenshot(ScreenshotPath, true, false);
        }, 2.0f, false);
    }
#endif
}
