#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../BenchTile.h"
#include "BattleHUDSubsystem.h"
#include "BattleHUDWidget.h"
#include "../Shop/ShopTransactionManager.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"

bool AAutoBattlePlayerController::InspectUnit(ABattleUnitBase* Unit)
{
    const auto* Mode = Cast<AAutoBattleGameMode>(GetWorld()->GetAuthGameMode());
    if (!IsValid(Unit) || Unit->GetWorld() != GetWorld() || !Unit->bInitialized || !Mode
        || !Mode->BattleUnits.Contains(Unit) || Unit->Placement == EUnitPlacement::Unplaced) return false;
    if (InspectedUnit != Unit) { InspectedUnit = Unit; OnInspectedUnitChanged.Broadcast(Unit); }
    return true;
}
void AAutoBattlePlayerController::ClearInspection()
{ if (InspectedUnit) { InspectedUnit = nullptr; OnInspectedUnitChanged.Broadcast(nullptr); } }
ABattleUnitBase* AAutoBattlePlayerController::GetDraggedUnit() const { return DraggedUnit.Get(); }

bool AAutoBattlePlayerController::TrySellDraggedUnit()
{
    ABattleUnitBase* Unit = DraggedUnit.Get();
    if(IsValid(Unit)&&Unit->bIsPartyHero){CancelUnitDrag();return false;}
    if (!bUnitDragPending || !bIsUnitDragging || !IsUnitInteractionAllowed(Unit) || !IsDraggedUnitPlacementUnchanged())
    { CancelUnitDrag(); return false; }
    auto* UI = GetWorld()->GetSubsystem<UBattleHUDSubsystem>();
    auto* Manager = UI->GetTransactions();
    const FGuid Id = UI->FindRosterId(Unit);
    int32 Price = 0;
    const bool bCanSell = Manager && Manager->GetSellQuote(Id, Price);
    const uint32 Session = DragSessionRevision;
    CancelUnitDrag(); // 원래 위치를 복구한 다음 기존 원자적 거래 API에 위임한다.
    if (!bCanSell || DragSessionRevision != Session + 1 || IsUnitDragActive() || !IsValid(Unit)) return false;
    const bool bSold = Manager->RequestSell(Id) == ETransactionResult::Success;
    if (bSold)
    {
        // 거래 알림에서 새 유닛을 선택했다면 새 선택은 유지한다.
        if(SelectedUnit==Unit)SetSelectedUnitInternal(nullptr);
        if(InspectedUnit==Unit)ClearInspection();
        if (UI->GetHUD()) UI->GetHUD()->SetFeedback(FString::Printf(TEXT("방출 완료  +%d 골드"), Price));
    }
    return bSold;
}

bool AAutoBattlePlayerController::InputKey(const FInputKeyEventArgs& Params)
{
    auto* UI = GetWorld() ? GetWorld()->GetSubsystem<UBattleHUDSubsystem>() : nullptr;
    if (!bUseNativeBattleHUD || !UI || !UI->IsActive()) return Super::InputKey(Params);
    if(UI->GetHUD()->IsItemDragActive())
    {
        if((Params.Key==EKeys::Escape || Params.Key==EKeys::RightMouseButton) && Params.Event==IE_Pressed)
        {UI->GetHUD()->CancelItemDrag();return true;}
        if(Params.Key==EKeys::LeftMouseButton)
        {if(Params.Event==IE_Released)UI->GetHUD()->FinishItemDrag();return true;}
    }
    if (Params.Key == EKeys::Escape && Params.Event == IE_Pressed)
    { if(UI->GetHUD()->IsAudioSettingsOpen()){UI->GetHUD()->SetAudioSettingsOpen(false);return true;}CancelUnitDrag(); ClearSelection(); return true; }
    if (Params.Key != EKeys::LeftMouseButton) return Super::InputKey(Params);
    if (Params.Event == IE_Released && IsUnitDragActive())
    {
        float X, Y;
        if (GetMousePosition(X, Y) && UI->IsOverUI(FVector2D(X, Y))) UI->GetHUD()->FinishDragOverUI();
        else EndUnitDrag();
        return true;
    }
    if (Params.Event != IE_Pressed) return Super::InputKey(Params);
    if (IsPointerOverHUD()) return true;
    FHitResult Hit;
    if (!GetBoardClickHit(Hit)) return true;
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(Hit.GetActor());
    if (const auto* Tile = Cast<ABoardTile>(Hit.GetActor())) Unit = Cast<ABattleUnitBase>(Tile->OccupiedUnit);
    if (const auto* Bench = Cast<ABenchTile>(Hit.GetActor())) Unit = Cast<ABattleUnitBase>(Bench->OccupiedUnit);
    if (!Unit) { ClearSelection(); return true; }
    InspectUnit(Unit);
    if (IsUnitInteractionAllowed(Unit)) BeginUnitDrag(Unit);
    else { CancelUnitDrag(); SetSelectedUnitInternal(nullptr); }
    return true; // 기본 BP 마우스 그래프와 같은 누름을 중복 처리하지 않는다.
}
