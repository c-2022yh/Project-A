#include "BattleHUDWidget.h"
#include "BattleHUDSubsystem.h"
#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ItemManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/World.h"

bool UBattleHUDWidget::BeginItemDrag(FName Id)
{
    auto* Manager=GetTransactions();auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());FItemDefinition Item;
    if(!PC || !Manager || !Manager->Items || !Manager->GetMatchState().CanManageBoard()
        || !Manager->Items->GetInventory().Contains(Id) || !Manager->Items->GetItem(Id,Item))
    {SetFeedback(TEXT("준비 또는 보상 선택 중, 보드의 아군에게 장착할 수 있습니다."));return false;}
    CancelItemDrag();PC->CancelUnitDrag();
    if(!Manager->GetMatchState().CanManageBoard())return false;
    DraggingItem=Id;ItemDragStart=MouseDesign;bItemDragMoved=false;
    ItemDragRound=Manager->GetMatchState().Round;ItemDragManager=Manager;
    TooltipTitle.Reset();TooltipDetail.Reset();
    if(auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>())Mode->SetManagedDragState(false,true);
    return true;
}
void UBattleHUDWidget::CancelItemDrag()
{
    if(!IsItemDragActive())return;
    DraggingItem=NAME_None;bItemDragMoved=false;ItemDragManager.Reset();
    if(Panels.Num()>0)
        if(const auto Widget=Panels[0]->GetCachedWidget();Widget.IsValid() && Widget->HasMouseCapture() && FSlateApplication::IsInitialized())
            FSlateApplication::Get().ReleaseAllPointerCapture();
    if(GetWorld() && !GetWorld()->bIsTearingDown)
        if(auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>())Mode->SetManagedDragState(false,false);
}
void UBattleHUDWidget::UpdateItemDrag()
{
    if(!IsItemDragActive())return;
    auto* Manager=ItemDragManager.Get();
    if(!bHasMouse || !Manager || !Manager->GetMatchState().CanManageBoard() || Manager->GetMatchState().Round!=ItemDragRound
        || !Manager->Items || !Manager->Items->GetInventory().Contains(DraggingItem))
    {CancelItemDrag();return;}
    if((MouseDesign-ItemDragStart).Size()*DesignScale>=8.f)bItemDragMoved=true;
}
bool UBattleHUDWidget::ApplyItemDrop(ABattleUnitBase* Target)
{
    auto* Manager=ItemDragManager.Get();const FName Item=DraggingItem;const int32 Round=ItemDragRound;
    const bool ValidSession=IsItemDragActive() && bItemDragMoved && Manager && Manager==GetTransactions()
        && Manager->GetMatchState().CanManageBoard() && Manager->GetMatchState().Round==ItemDragRound;
    const FGuid Id=ValidSession?GetWorld()->GetSubsystem<UBattleHUDSubsystem>()->FindRosterId(Target):FGuid();
    CancelItemDrag(); // 보관함은 여기서 빼지 않는다. 실제 장착 성공 시에만 거래 코드가 소모한다.
    if(!ValidSession || !Id.IsValid() || !IsValid(Manager) || Manager!=GetTransactions() || Manager->GetMatchState().Round!=Round)
    {SetFeedback(TEXT("보드에 배치된 아군에게 아이템을 끌어 놓아주세요."));return false;}
    const auto Result=Manager->RequestEquip(Id,Item);
    if(Result==ETransactionResult::Success)
    {
        SetFeedback(TEXT("아이템 장착 완료"));
        if(auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer()))PC->InspectUnit(Target);
        return true;
    }
    SetFeedback(Result==ETransactionResult::NoSpace?TEXT("장착 슬롯이 가득 찼습니다. 최대 3개까지 장착할 수 있습니다.")
        :Result==ETransactionResult::WrongPhase?TEXT("지금은 아이템을 장착할 수 없습니다."):TEXT("보드에 배치된 아군에게 놓아주세요. 아이템은 보관함에 유지됩니다."));
    return false;
}
bool UBattleHUDWidget::FinishItemDrag()
{
    if(!IsItemDragActive())return false;
    auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());FHitResult Hit;ABattleUnitBase* Target=nullptr;
    // 캡처 중에는 Viewport 마우스 캐시 대신 Slate의 실제 커서를 화면 좌표로 바꿔 추적한다.
    const FVector2D Local=GetCachedGeometry().AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
    const FVector2D View=UWidgetLayoutLibrary::GetViewportSize(this);
    const FVector2D Screen(Local.X*View.X/FMath::Max(1.0,RootSize.X),Local.Y*View.Y/FMath::Max(1.0,RootSize.Y));
    if(PC && View.X>0 && View.Y>0 && Local.X>=0 && Local.Y>=0 && Local.X<RootSize.X && Local.Y<RootSize.Y && !IsOverUI(Screen))
    {
        Target=PC->FindUnitAtScreenPosition(Screen);
        if(!Target&&(PC->GetHitResultAtScreenPosition(Screen,ECC_Visibility,false,Hit)||PC->GetHitResultAtScreenPosition(Screen,ECC_Visibility,true,Hit)))
        {
            Target=Cast<ABattleUnitBase>(Hit.GetActor());
            if(const auto* Tile=Cast<ABoardTile>(Hit.GetActor()))Target=Cast<ABattleUnitBase>(Tile->OccupiedUnit);
        }
    }
    return ApplyItemDrop(Target);
}
