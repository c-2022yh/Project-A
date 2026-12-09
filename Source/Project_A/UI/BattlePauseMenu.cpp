#include "BattleHUDSubsystem.h"
#include "BattleHUDWidget.h"
#include "ProjectMenus.h"
#include "ProjectUITheme.h"
#include "../AutoBattlePlayerController.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SViewport.h"

namespace
{
class FNativeBattlePauseInput final : public IInputProcessor
{
public:
    FNativeBattlePauseInput(UBattleHUDSubsystem& InUI, const TSharedRef<SViewport>& InViewport)
        : UI(&InUI), Viewport(InViewport) {}
    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        const auto GameViewport = Viewport.Pin();
        if (Event.GetKey() != EKeys::Escape || !UI.IsValid() || !UI->IsActive() || !GameViewport) return false;
        if (!GameViewport->HasKeyboardFocus() && !GameViewport->HasFocusedDescendants() && !UI->HasPauseMenuFocus()) return false;
        if (!Event.IsRepeat()) UI->HandleEscape();
        return true;
    }
private:
    TWeakObjectPtr<UBattleHUDSubsystem> UI;
    TWeakPtr<SViewport> Viewport;
};
}

void UBattleHUDSubsystem::RegisterPauseInput()
{
    if (PauseInput || !FSlateApplication::IsInitialized()) return;
    if (auto* Viewport = GetWorld()->GetGameViewport())
        if (const auto Widget = Viewport->GetGameViewportWidget())
        {
            PauseInput = MakeShared<FNativeBattlePauseInput>(*this, Widget.ToSharedRef());
            FSlateApplication::Get().RegisterInputPreProcessor(PauseInput, EInputPreProcessorType::PreEditor);
        }
}

bool UBattleHUDSubsystem::HasPauseMenuFocus() const
{
    const auto Widget = PauseMenu ? PauseMenu->GetCachedWidget() : TSharedPtr<SWidget>();
    return bPausedByMenu && Widget && (Widget->HasKeyboardFocus() || Widget->HasFocusedDescendants());
}

void UBattleHUDSubsystem::HandleEscape()
{
    if (bPausedByMenu && PauseMenu) PauseMenu->GoBack();
    else TogglePauseMenu();
}

void UBattleHUDSubsystem::TogglePauseMenu()
{
    if (bPausedByMenu) { ResumeGame(); return; }
    auto* Player = Cast<AAutoBattlePlayerController>(GetWorld()->GetFirstPlayerController());
    if (!IsActive() || !Player || !Player->IsLocalController() || Player->IsPaused()) return;
    if (!PauseMenu)
    {
        PauseTheme = NewObject<UProjectUITheme>(this);
        PauseTheme->Initialize();
        PauseMenu = CreateWidget<UPauseMenu>(Player);
        if (!PauseMenu) return;
        FProjectMenuActions Actions;
        Actions.Restart = FSimpleDelegate::CreateUObject(this, &UBattleHUDSubsystem::RestartMatch);
        Actions.ReturnToTitle = FSimpleDelegate::CreateUObject(this, &UBattleHUDSubsystem::ReturnToTitle);
        Actions.Quit = FSimpleDelegate::CreateUObject(this, &UBattleHUDSubsystem::QuitGame);
        PauseMenu->Configure(*PauseTheme, Actions, FSimpleDelegate::CreateWeakLambda(this, [this] { ResumeGame(); }));
    }
    if (!PauseMenu->IsInViewport()) PauseMenu->AddToViewport(120);
    if (!PauseMenu->IsInViewport() || !Player->SetPause(true))
    {
        PauseMenu->RemoveFromParent();
        return;
    }
    bPausedByMenu = true;
    bCursorBeforePause = Player->bShowMouseCursor;
    Player->CancelUnitDrag();
    HUD->CancelItemDrag();
    HUD->EndVolumeDrag();
    HUD->SetAudioSettingsOpen(false);
    UWidgetBlueprintLibrary::CancelDragDrop();
    HUD->SetIsEnabled(false);
    PauseMenu->ResetMenu();
    PauseMenu->SetVisibility(ESlateVisibility::Visible);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(PauseMenu->TakeWidget());
    Player->SetInputMode(Input);
    Player->bShowMouseCursor = true;
}

bool UBattleHUDSubsystem::ResumeGame()
{
    if (!bPausedByMenu) return true;
    auto* Player = PauseMenu ? PauseMenu->GetOwningPlayer() : nullptr;
    if (!Player || (Player->IsPaused() && !Player->SetPause(false))) return false;
    bPausedByMenu = false;
    if (PauseMenu)
    {
        PauseMenu->ResetMenu();
        PauseMenu->RemoveFromParent();
    }
    if (HUD) HUD->SetIsEnabled(true);
    FInputModeGameAndUI Input;
    Input.SetHideCursorDuringCapture(false);
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Player->SetInputMode(Input);
    Player->bShowMouseCursor = bCursorBeforePause;
    UWidgetBlueprintLibrary::SetFocusToGameViewport();
    return true;
}

void UBattleHUDSubsystem::ResetPauseMenu()
{
    if (bPausedByMenu && GetWorld() && !GetWorld()->bIsTearingDown) ResumeGame();
    if (PauseInput && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(PauseInput);
    PauseInput.Reset();
    if (PauseMenu) PauseMenu->RemoveFromParent();
    PauseMenu = nullptr;
    PauseTheme = nullptr;
    bPausedByMenu = false;
}

void UBattleHUDSubsystem::RestartMatch()
{
    if (ResumeGame()) UGameplayStatics::OpenLevel(this, FName(*UWorld::RemovePIEPrefix(GetWorld()->GetPackage()->GetName())));
}

void UBattleHUDSubsystem::ReturnToTitle()
{
    if (ResumeGame()) UGameplayStatics::OpenLevel(this, TEXT("/Game/UITestMap/TitleLineupPreview"));
}

void UBattleHUDSubsystem::QuitGame()
{
    auto* Player = GetWorld()->GetFirstPlayerController();
    if (ResumeGame()) UKismetSystemLibrary::QuitGame(this, Player, EQuitPreference::Quit, false);
}
