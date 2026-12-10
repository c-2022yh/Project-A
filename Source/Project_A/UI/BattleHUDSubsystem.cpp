#include "BattleHUDSubsystem.h"
#include "BattleHUDWidget.h"
#include "BattleNoticeWidget.h"
#include "BattleHUDStyle.h"
#include "../Audio/BattleAudioSubsystem.h"
#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/RosterManager.h"
#include "../Shop/ShopPanel.h"
#include "../Shop/UnitPlacement.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"

bool UBattleHUDSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{ return Type == EWorldType::Game || Type == EWorldType::PIE || Type == EWorldType::GamePreview; }
TStatId UBattleHUDSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UBattleHUDSubsystem, STATGROUP_Tickables); }
void UBattleHUDSubsystem::Tick(float DeltaTime)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    if(auto* Audio=UBattleAudioSubsystem::Find(GetWorld()))Audio->EnsureWorld(GetWorld());
    auto* PC = Cast<AAutoBattlePlayerController>(GetWorld()->GetFirstPlayerController());
    auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();
    // 테스트 맵은 팀원 UI를 사용하고 기존 맵의 HUD는 유지한다.
    const auto* ShopPanel = GetWorld()->GetSubsystem<UShopPanel>();
    if ((ShopPanel && ShopPanel->UsesWidgetScreen()) || !PC || !PC->IsLocalController() || !PC->GetLocalPlayer() || !PC->bUseNativeBattleHUD)
    { ResetPauseMenu(); if(Mode)Mode->SetUnifiedBattleHUDActive(false); if (HUD) { HUD->RemoveFromParent(); HUD = nullptr; } return; }
    if (!Cast<AAutoBattleGameMode>(GetWorld()->GetAuthGameMode())) return;
    if (HUD && HUD->GetOwningPlayer() != PC) { ResetPauseMenu(); HUD->RemoveFromParent(); HUD = nullptr; }
    if (!HUD)
    {
        HUD = CreateWidget<UBattleHUDWidget>(PC, UBattleHUDWidget::StaticClass());
        HUD->Style = PC->BattleHUDStyle ? PC->BattleHUDStyle.Get() : NewObject<UBattleHUDStyle>(HUD);
        HUD->AddToViewport(20);
        FInputModeGameAndUI Input;
        Input.SetHideCursorDuringCapture(false);
        Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Input);
    }
    RegisterPauseInput();
    Mode->SetUnifiedBattleHUDActive(true);
}
void UBattleHUDSubsystem::Deinitialize()
{ ResetPauseMenu(); if (Notice) Notice->RemoveFromParent(); Notice = nullptr; if (HUD) HUD->RemoveFromParent(); HUD = nullptr; Transactions.Reset(); Super::Deinitialize(); }
void UBattleHUDSubsystem::ShowNotice(const FString& Message)
{
    if (!GetWorld() || !GetWorld()->GetGameViewport() || GetWorld()->GetNetMode() == NM_DedicatedServer || Message.IsEmpty()) return;
    auto* PC = Cast<AAutoBattlePlayerController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !PC->IsLocalController() || !PC->GetLocalPlayer()) return;
    if (Notice && Notice->GetOwningPlayer() != PC) { Notice->RemoveFromParent(); Notice = nullptr; }
    if (!Notice)
    {
        Notice = CreateWidget<UBattleNoticeWidget>(PC);
        Notice->AddToViewport(80);
    }
    Notice->Style = PC->BattleHUDStyle ? PC->BattleHUDStyle.Get() : HUD ? HUD->Style.Get() : NewObject<UBattleHUDStyle>(Notice);
    Notice->ShowNotice(Message);
}
bool UBattleHUDSubsystem::IsActive() const { return HUD && HUD->IsInViewport(); }
bool UBattleHUDSubsystem::IsOverUI(FVector2D Point) const { return IsActive() && (bPausedByMenu || HUD->IsOverUI(Point)); }
AShopTransactionManager* UBattleHUDSubsystem::GetTransactions()
{
    if (Transactions.IsValid() && Transactions->IsConfigured()) return Transactions.Get();
    Transactions.Reset();
    for (TActorIterator<AShopTransactionManager> It(GetWorld()); It; ++It)
        if (It->IsConfigured()) { Transactions = *It; break; }
    return Transactions.Get();
}
FGuid UBattleHUDSubsystem::FindRosterId(const ABattleUnitBase* Unit)
{
    auto* Manager = GetTransactions();
    if (!Unit || !Manager || !Manager->Roster || !Manager->Roster->Placement.GetObject()) return {};
    for (const FRosterUnit& Entry : Manager->Roster->GetUnits())
        if (IUnitPlacement::Execute_GetBattleUnit(Manager->Roster->Placement.GetObject(), Entry.Id) == Unit) return Entry.Id;
    return {};
}
