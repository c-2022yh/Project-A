#include "BattleHUDWidget.h"
#include "BattleHUDStyle.h"
#include "BattleCursorWidget.h"
#include "BattleHUDSubsystem.h"
#include "BattleHUDDraw.h"
#include "../Audio/BattleAudioSubsystem.h"
#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ShopManager.h"
#include "../Shop/RosterManager.h"
#include "../Shop/ItemManager.h"
#include "../Shop/MainMapShopPlacement.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UBattleHUDWidget::UBattleHUDWidget(const FObjectInitializer& O) : Super(O)
{ SetIsFocusable(false); SetVisibility(ESlateVisibility::SelfHitTestInvisible); }
TSharedRef<SWidget> UBattleHUDWidget::RebuildWidget()
{
    if (!Canvas)
    {
        if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
        Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget = Canvas;
        Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        for (int32 I = 0; I < 8; ++I)
        {
            auto* Panel = CreateWidget<UBattleHUDRegionWidget>(GetOwningPlayer());
            Panel->Owner = this; Panel->Region = static_cast<EBattleHUDRegion>(I);
            Panel->SetIsFocusable(false);
            Panel->SetVisibility(I == 4 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
            Canvas->AddChildToCanvas(Panel)->SetZOrder(I == 4 ? 100 : I==6?90:I);
            Panels.Add(Panel);
        }
    }
    return Super::RebuildWidget();
}
void UBattleHUDWidget::NativeConstruct()
{
    Super::NativeConstruct(); if (!Style) Style = NewObject<UBattleHUDStyle>(this);
    if(Style->CursorIcon)
        if(auto* PC=GetOwningPlayer())
        {
            CursorWidget=CreateWidget<UBattleCursorWidget>(PC);
            CursorWidget->Configure(Style->CursorIcon,Style->CursorSize,Style->CursorHotspot);
            PC->SetMouseCursorWidget(EMouseCursor::Default,CursorWidget);
        }
    Layout();
}
void UBattleHUDWidget::NativeDestruct()
{
    EndVolumeDrag();CancelItemDrag();
    if(CursorWidget)
    {
        if(auto* PC=GetOwningPlayer())PC->SetMouseCursorWidget(EMouseCursor::Default,nullptr);
        CursorWidget=nullptr;
    }
    Super::NativeDestruct();
}
AShopTransactionManager* UBattleHUDWidget::GetTransactions() const
{ return GetWorld()->GetSubsystem<UBattleHUDSubsystem>()->GetTransactions(); }
const FUnitDefinition* UBattleHUDWidget::FindDefinition(FName Id) const
{
    if (auto* Manager = GetTransactions())
        if (auto* Placement = Cast<UMainMapShopPlacement>(Manager->Roster->Placement.GetObject()))
            if (const UDataTable* Table = Placement->GetUnitDefinitions()) return Table->FindRow<FUnitDefinition>(Id,TEXT("Native HUD"),false);
    if (auto* Mode = GetWorld()->GetAuthGameMode<AAutoBattleGameMode>())
        if (const UDataTable* Table = Mode->MainMapUnitDefinitions.LoadSynchronous()) return Table->FindRow<FUnitDefinition>(Id,TEXT("Native HUD"),false);
    return nullptr;
}
FVector2D UBattleHUDWidget::ScreenToDesign(FVector2D P) const
{
    const FVector2D View = UWidgetLayoutLibrary::GetViewportSize(this);
    if (View.X > 0 && View.Y > 0) P = FVector2D(P.X*RootSize.X/View.X,P.Y*RootSize.Y/View.Y);
    return (P-DesignOrigin)/DesignScale;
}
FVector2D UBattleHUDWidget::AbsoluteToDesign(FVector2D P) const
{ return (GetCachedGeometry().AbsoluteToLocal(P)-DesignOrigin)/DesignScale; }
bool UBattleHUDWidget::IsOverUI(FVector2D P) const
{
    P = ScreenToDesign(P);
    for (int32 I=0;I<8;++I) if (I!=2 && RegionVisible[I] && RegionRects[I].ContainsPoint(P)) return true;
    return false;
}
bool UBattleHUDWidget::IsOverSaleArea(FVector2D P) const
{
    const auto* PC = Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    return PC && PC->bIsUnitDragging && RegionVisible[3] && RegionRects[3].ContainsPoint(ScreenToDesign(P));
}
void UBattleHUDWidget::Layout()
{
    if (!Style || Panels.Num()!=8) return;
    const FVector2D Ref = Style->ReferenceSize.ComponentMax(FVector2D(640,480));
    DesignScale = FMath::Max(.1, FMath::Min(RootSize.X/Ref.X,RootSize.Y/Ref.Y));
    DesignOrigin = (RootSize-Ref*DesignScale)*.5f;
    RegionRects[0] = BattleHUDDraw::PanelRect(Style->InventoryPosition.X,Style->InventoryPosition.Y,Style->InventorySize.X,Style->InventorySize.Y);
    RegionRects[7] = BattleHUDDraw::PanelRect(Style->StartCombatPosition.X,Style->StartCombatPosition.Y,Style->StartCombatSize.X,Style->StartCombatSize.Y);
    const BattleHUDDraw::FMeterLayout MeterLayout(*Style);
    RegionRects[1] = BattleHUDDraw::PanelRect(Ref.X-Style->MeterMargin.X-Style->MeterSize.X,Style->MeterMargin.Y,Style->MeterSize.X,MeterLayout.BodyTop+MeterLayout.BodyHeight);
    // 상점은 16:9 기준 영역의 여백까지 포함한 실제 뷰포트 하단에 고정한다.
    const FVector2D ViewMin=-DesignOrigin/DesignScale;
    const FVector2D ViewSize=RootSize/DesignScale;
    const float SideMargin=FMath::Clamp(Style->ShopSideMargin,0.f,static_cast<float>(ViewSize.X*.4));
    const float ShopWidth=Style->bShopFillScreenWidth?ViewSize.X-SideMargin*2:Style->ShopSize.X;
    const float ShopX=Style->bShopFillScreenWidth?ViewMin.X+SideMargin:(Ref.X-ShopWidth)*.5f;
    RegionRects[3] = BattleHUDDraw::PanelRect(ShopX,ViewMin.Y+ViewSize.Y-Style->ShopBottomMargin-Style->ShopSize.Y,ShopWidth,Style->ShopSize.Y);
    if(Style->bInventoryFillHeight)
        RegionRects[0].Bottom=FMath::Max(RegionRects[0].Top+230.f,RegionRects[3].Top-16.f);
    auto* PC = Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    auto* Mode = GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();
    auto* Manager = GetTransactions();
    const bool bResult = Mode && (Mode->bShowingRoundClear||Mode->bManagedDefeated||Mode->bManagedTestFinished
        ||(!Mode->bEnableMainMapRoundTest&&(Mode->CurrentPhase==EGamePhase::RoundClear||Mode->CurrentPhase==EGamePhase::GameOver||Mode->CurrentPhase==EGamePhase::Victory)));
    const bool bFinished = Mode && (Mode->bManagedTestFinished || Mode->CurrentPhase==EGamePhase::Victory);
    const float ResultHeight=bFinished?270.f:190.f;
    RegionRects[5]=BattleHUDDraw::PanelRect((Ref.X-560.f)*.5f,(Ref.Y-ResultHeight)*.5f,560.f,ResultHeight);
    RegionVisible[5]=bResult && !(Mode && Mode->IsHeroEvolutionBlocking());
    RegionRects[6]=BattleHUDDraw::PanelRect((Ref.X-520.f)*.5f,100.f,520.f,380.f);
    RegionVisible[6]=bAudioSettingsOpen;
    const bool bTrading = Manager && Manager->GetMatchState().Phase != EShopPhase::Inactive && Manager->GetMatchState().Phase != EShopPhase::Finished;
    RegionVisible[0] = !bResult&&(bTrading||(Mode&&Mode->bEncounterReady));
    RegionVisible[7] = RegionVisible[0] && !(Mode && Mode->IsHeroEvolutionBlocking());
    RegionVisible[3] = bTrading&&!bResult;
    RegionVisible[1] = Mode && Mode->bEncounterReady;
    ABattleUnitBase* Unit = PC ? PC->InspectedUnit.Get() : nullptr;
    RegionVisible[2] = IsValid(Unit) && !bResult && !PC->bIsUnitDragging;
    LayoutUnitInfo();
    RegionVisible[4] = !TooltipTitle.IsEmpty();
    const int32 Lines = BattleHUDRichText::Wrap(TooltipDetail,Style->TooltipWidth-32,BattleHUDDraw::Font(*Style,Style->TooltipFonts.Body)).Num();
    const float TipHeader=FMath::Max(FMath::Clamp(Style->HoverTooltipIconSize,16.f,96.f)+30.f,Style->TooltipFonts.Title+38.f);
    const float TipHeight=FMath::Min(650.f,TipHeader+19.f+Lines*(Style->TooltipFonts.Body+7.f));
    const bool bReadingTip=RegionVisible[4] && RegionRects[4].ContainsPoint(MouseDesign);
    const float TipX=bReadingTip?RegionRects[4].Left:FMath::Clamp(static_cast<float>(MouseDesign.X+18),12.f,static_cast<float>(Ref.X-Style->TooltipWidth-12));
    const float TipY=bReadingTip?RegionRects[4].Top:FMath::Clamp(static_cast<float>(MouseDesign.Y+18),12.f,FMath::Max(12.f,static_cast<float>(Ref.Y-TipHeight-12)));
    RegionRects[4]=BattleHUDDraw::PanelRect(TipX,TipY,Style->TooltipWidth,TipHeight);
    for (int32 I=0;I<8;++I)
    {
        auto* PanelSlot=Cast<UCanvasPanelSlot>(Panels[I]->Slot);
        const FSlateRect& R=RegionRects[I];
        PanelSlot->SetPosition(DesignOrigin+FVector2D(R.Left,R.Top)*DesignScale);
        PanelSlot->SetSize(FVector2D(R.Right-R.Left,R.Bottom-R.Top)*DesignScale);
        Panels[I]->SetVisibility(!RegionVisible[I] ? ESlateVisibility::Collapsed : I==4||I==2 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
    }
}
void UBattleHUDWidget::NativeTick(const FGeometry& G,float Delta)
{
    Super::NativeTick(G,Delta); RootSize=G.GetLocalSize();
    if (!Style) return;
    RefreshSeconds-=Delta;
    if (RefreshSeconds<=0)
    {
        RefreshSeconds=.15f;
        TArray<FBattleDamageEntry> New=GetWorld()->GetSubsystem<UBattleDamageMeter>()->GetEntries();
        New.StableSort([](const FBattleDamageEntry& A,const FBattleDamageEntry& B){return A.PhysicalAndMagicTotal()>B.PhysicalAndMagicTotal();});
        const bool bFreeze=bHasMouse && RegionRects[1].ContainsPoint(MouseDesign);
        if (bFreeze && !DamageRows.IsEmpty())
        {
            TArray<FBattleDamageEntry> Ordered;
            for (const auto& Old:DamageRows)
                if (const auto* Entry=New.FindByPredicate([&](const auto& E){ return E.EntryId==Old.EntryId && E.Unit==Old.Unit; })) Ordered.Add(*Entry);
            for (const auto& Entry:New) if (!Ordered.ContainsByPredicate([&](const auto& E){return E.EntryId==Entry.EntryId;})) Ordered.Add(Entry);
            DamageRows=MoveTemp(Ordered);
        }
        else DamageRows=MoveTemp(New);
    }
    // UI가 마우스를 캡처하면 GameViewport의 마지막 마우스 위치는 갱신되지 않을 수 있다.
    bHasMouse=GetOwningPlayer() && FSlateApplication::IsInitialized();
    if(bHasMouse)
    {
        const FVector2D Local=G.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
        bHasMouse=Local.X>=0 && Local.Y>=0 && Local.X<RootSize.X && Local.Y<RootSize.Y;
        MouseDesign=(Local-DesignOrigin)/DesignScale;
    }
    UpdateVolumeDrag();UpdateItemDrag();
    UpdateUnitHover(Delta);
    UpdateHover(); Layout(); InvalidateLayoutAndVolatility();
    for (const auto& Panel:Panels) Panel->InvalidateLayoutAndVolatility();
}
void UBattleHUDWidget::AddHit(FBattleHUDHit Hit) const
{
    const auto& R=RegionRects[static_cast<int32>(Hit.Region)]; Hit.Rect=Hit.Rect.OffsetBy(FVector2D(R.Left,R.Top)); Hits.Add(MoveTemp(Hit));
}
void UBattleHUDWidget::UpdateHover()
{
    if(IsItemDragActive()){HoverKey.Reset();TooltipTitle.Reset();TooltipDetail.Reset();TooltipIcon=nullptr;return;}
    // 툴팁 안으로 이동해 읽는 동안에는 원래 항목의 설명을 유지한다.
    if (bHasMouse && RegionVisible[4] && RegionRects[4].ContainsPoint(MouseDesign)) return;
    const FString PreviousHover=HoverKey;
    HoverKey.Reset(); TooltipTitle.Reset(); TooltipDetail.Reset(); TooltipIcon=nullptr;
    if (!bHasMouse) return;
    for (int32 I=Hits.Num()-1;I>=0;--I)
    {
        const auto& Hit=Hits[I];
        if (!RegionVisible[static_cast<int32>(Hit.Region)] || !Hit.Rect.ContainsPoint(MouseDesign)) continue;
        HoverKey=Hit.Key; TooltipTitle=Hit.Title; TooltipDetail=Hit.Detail; TooltipIcon=Hit.Icon;
        if(Hit.bEnabled&&HoverKey!=PreviousHover&&Style)PlayUISound(Style->HoverSound);
        return;
    }
}
void UBattleHUDWidget::PlayUISound(USoundBase* Sound)
{
    if(!Sound||!Style||Style->UISoundVolume<=0.f)return;
    OnUISoundRequested.Broadcast(Sound);
    if(auto* Audio=UBattleAudioSubsystem::Find(this))Audio->PlayUI(Sound,Style->UISoundVolume);
    else UGameplayStatics::PlaySound2D(this,Sound,FMath::Clamp(Style->UISoundVolume,0.f,1.f));
}
void UBattleHUDWidget::SetAudioSettingsOpen(bool bOpen)
{
    if(!bOpen)EndVolumeDrag();
    HoverKey.Reset();TooltipTitle.Reset();TooltipDetail.Reset();TooltipIcon=nullptr;
    bAudioSettingsOpen=bOpen;Layout();
}
void UBattleHUDWidget::UpdateVolumeDrag()
{
    if(!VolumeDragHit.IsSet())return;
    if(auto* Audio=UBattleAudioSubsystem::Find(this))
    {
        const auto& Hit=VolumeDragHit.GetValue();
        const float Value=FMath::Clamp(static_cast<float>((MouseDesign.X-Hit.Rect.Left)/FMath::Max(1.f,Hit.Rect.Right-Hit.Rect.Left)),0.f,1.f);
        auto Volumes=Audio->GetVolumes();
        switch(Hit.Index){case 0:Volumes.Master=Value;break;case 1:Volumes.Music=Value;break;case 2:Volumes.Effects=Value;break;case 3:Volumes.UI=Value;break;default:return;}
        Audio->SetVolumes(Volumes,false);
    }
}
void UBattleHUDWidget::EndVolumeDrag()
{
    if(!VolumeDragHit.IsSet())return;
    VolumeDragHit.Reset();if(auto* Audio=UBattleAudioSubsystem::Find(this))Audio->SavePreferences();
}
void UBattleHUDWidget::SetFeedback(const FString& Message)
{
    if (auto* UI = GetWorld()->GetSubsystem<UBattleHUDSubsystem>()) UI->ShowNotice(Message);
}
bool UBattleHUDWidget::FinishDragOverUI()
{
    auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    if (!PC || !PC->IsUnitDragActive()) return false;
    float X=0.f,Y=0.f;
    if (PC->GetMousePosition(X,Y) && IsOverSaleArea(FVector2D(X,Y)))
    {
        if(const auto* Unit=PC->GetDraggedUnit();IsValid(Unit)&&Unit->bIsPartyHero){PC->CancelUnitDrag();return false;}
        const bool Sold=PC->TrySellDraggedUnit(); if (!Sold) SetFeedback(TEXT("지금은 이 유닛을 방출할 수 없습니다.")); return Sold;
    }
    PC->CancelUnitDrag(); return false;
}
FReply UBattleHUDWidget::PointerMove(EBattleHUDRegion Region,const FPointerEvent& E)
{ MouseDesign=AbsoluteToDesign(E.GetScreenSpacePosition()); bHasMouse=true; UpdateVolumeDrag();UpdateItemDrag(); UpdateHover(); return FReply::Handled(); }
void UBattleHUDWidget::PointerLeave(EBattleHUDRegion Region)
{ /* 다음 Tick에서 전체 화면 좌표로 호버를 갱신한다. */ }
FReply UBattleHUDWidget::PointerDown(EBattleHUDRegion Region,const FPointerEvent& E)
{
    if (E.GetEffectingButton()!=EKeys::LeftMouseButton) return FReply::Unhandled();
    MouseDesign=AbsoluteToDesign(E.GetScreenSpacePosition()); PressedKey.Reset(); PressedHit.Reset();
    for (int32 I=Hits.Num()-1;I>=0;--I) if (Hits[I].Region==Region && Hits[I].Rect.ContainsPoint(MouseDesign)) { PressedKey=Hits[I].Key; PressedHit=Hits[I]; break; }
    if(PressedHit.IsSet()&&PressedHit->bEnabled&&Style)PlayUISound(Style->ClickSound);
    if(PressedHit.IsSet()&&PressedHit->Action==EBattleHUDAction::AudioVolume&&PressedHit->bEnabled)
    {VolumeDragHit=PressedHit;UpdateVolumeDrag();return FReply::Handled().CaptureMouse(Panels[6]->TakeWidget());}
    if(Region==EBattleHUDRegion::Inventory && PressedHit.IsSet() && !PressedHit->ItemId.IsNone() && BeginItemDrag(PressedHit->ItemId))
        return FReply::Handled().CaptureMouse(Panels[0]->TakeWidget());
    return FReply::Handled();
}
FReply UBattleHUDWidget::PointerUp(EBattleHUDRegion Region,const FPointerEvent& E)
{
    if (E.GetEffectingButton()!=EKeys::LeftMouseButton) return FReply::Unhandled();
    if(VolumeDragHit.IsSet())
    {MouseDesign=AbsoluteToDesign(E.GetScreenSpacePosition());UpdateVolumeDrag();EndVolumeDrag();PressedKey.Reset();PressedHit.Reset();return FReply::Handled().ReleaseMouseCapture();}
    if(IsItemDragActive())
    {
        MouseDesign=AbsoluteToDesign(E.GetScreenSpacePosition());UpdateItemDrag();FinishItemDrag();
        PressedKey.Reset();PressedHit.Reset();return FReply::Handled().ReleaseMouseCapture();
    }
    if (auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer()); PC && PC->IsUnitDragActive())
    { FinishDragOverUI(); PressedKey.Reset(); PressedHit.Reset(); return FReply::Handled(); }
    MouseDesign=AbsoluteToDesign(E.GetScreenSpacePosition());
    for (int32 I=Hits.Num()-1;I>=0;--I)
        if (PressedHit.IsSet() && Hits[I].Region==Region && Hits[I].Rect.ContainsPoint(MouseDesign) && Hits[I].Key==PressedKey)
        { const FBattleHUDHit Copy=PressedHit.GetValue(); PressedKey.Reset(); PressedHit.Reset(); Execute(Copy); return FReply::Handled(); }
    PressedKey.Reset(); PressedHit.Reset(); return FReply::Handled();
}
FReply UBattleHUDWidget::Wheel(EBattleHUDRegion Region,const FPointerEvent& E)
{
    const int32 Step=E.GetWheelDelta()>0 ? -1:1;
    if (Region==EBattleHUDRegion::Inventory)
    {
        TSet<FName> Unique;
        if (const auto* Manager=GetTransactions();Manager && Manager->Items)
            for (FName Id:Manager->Items->GetInventory()) Unique.Add(Id);
        const float InventoryHeight=RegionRects[0].Bottom-RegionRects[0].Top;
        const int32 Rows=FMath::Max(1,FMath::FloorToInt((InventoryHeight-96.f)/(Style->InventorySize.X-12.f)));
        const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Unique.Num(),Rows));
        InventoryPage=FMath::Clamp(InventoryPage+Step,0,Pages-1);
    }
    if (Region==EBattleHUDRegion::Meter) MeterScroll=FMath::Clamp(MeterScroll+Step,0,FMath::Max(0,DamageRows.Num()-BattleHUDDraw::FMeterLayout(*Style).VisibleRows()));
    return FReply::Handled();
}
void UBattleHUDWidget::Execute(const FBattleHUDHit& Hit)
{
    if (!Hit.bEnabled) return;
    if(Hit.Action==EBattleHUDAction::PauseMenu){GetWorld()->GetSubsystem<UBattleHUDSubsystem>()->TogglePauseMenu();return;}
    if(Hit.Action==EBattleHUDAction::AudioSettings){SetAudioSettingsOpen(!bAudioSettingsOpen);return;}
    if(Hit.Action==EBattleHUDAction::CloseAudioSettings){SetAudioSettingsOpen(false);return;}
    if(Hit.Action==EBattleHUDAction::ResetAudio){if(auto* Audio=UBattleAudioSubsystem::Find(this))Audio->ResetVolumes();return;}
    if(Hit.Action==EBattleHUDAction::ReturnToTitle){UGameplayStatics::OpenLevel(this,TEXT("/Game/UITestMap/TitleLineupPreview"));return;}
    if(Hit.Action==EBattleHUDAction::StartCombat||Hit.Action==EBattleHUDAction::Restart)
    {
        if(auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer()))
        { if(Hit.Action==EBattleHUDAction::StartCombat)PC->RequestStartCombat();else PC->RequestRestart(); }
        return;
    }
    if (Hit.Action==EBattleHUDAction::CloseInfo) { if (auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer())) PC->ClearSelection(); return; }
    auto* Manager=GetTransactions(); if (!Manager) return;
    ETransactionResult Result=ETransactionResult::Unavailable;
    switch(Hit.Action)
    {
        case EBattleHUDAction::Buy: Result=Manager->RequestBuy(Hit.Index,Hit.Revision); break;
        case EBattleHUDAction::Reroll: Result=Manager->RequestReroll(); break;
        case EBattleHUDAction::Lock: Result=Manager->RequestShopLock(!Manager->Shop->IsShopLocked()); break;
        case EBattleHUDAction::Reward: Result=Manager->RequestReward(Hit.Index,Hit.Revision); break;
        default:return;
    }
    switch(Result)
    {
        case ETransactionResult::Success: break;
        case ETransactionResult::InsufficientGold: SetFeedback(TEXT("골드가 부족합니다.")); break;
        case ETransactionResult::NoSpace: SetFeedback(TEXT("대기석 공간이 부족합니다.")); break;
        case ETransactionResult::WrongPhase: SetFeedback(TEXT("현재 단계에서는 사용할 수 없습니다.")); break;
        case ETransactionResult::InvalidSelection: SetFeedback(TEXT("목록이 변경됐습니다. 다시 선택해주세요.")); break;
        default: SetFeedback(TEXT("처리할 수 없습니다. 배치와 현재 상태를 확인해주세요.")); break;
    }
}
int32 UBattleHUDWidget::PaintRegion(EBattleHUDRegion R,const FGeometry& G,FSlateWindowElementList& E,int32 Layer) const
{
    Hits.RemoveAll([R](const auto& Hit){return Hit.Region==R;});
    if (!Style) return Layer;
    switch(R)
    {
        case EBattleHUDRegion::StartCombat:return PaintStartCombat(G,E,Layer);
        case EBattleHUDRegion::Inventory:return PaintInventory(G,E,Layer);
        case EBattleHUDRegion::Meter:return PaintMeter(G,E,Layer);
        case EBattleHUDRegion::Info:return PaintInfo(G,E,Layer);
        case EBattleHUDRegion::Shop:return PaintShop(G,E,Layer);
        case EBattleHUDRegion::Tooltip:return PaintTooltip(G,E,Layer);
        case EBattleHUDRegion::Result:return PaintResult(G,E,Layer);
        case EBattleHUDRegion::Settings:return PaintAudioSettings(G,E,Layer);
    }
    return Layer;
}
int32 UBattleHUDWidget::NativePaint(const FPaintArgs& A,const FGeometry& G,const FSlateRect& C,FSlateWindowElementList& E,int32 Layer,const FWidgetStyle& W,bool Enabled) const
{
    if(IsItemDragActive() && bItemDragMoved && Style)
    {
        auto* Manager=GetTransactions();FItemDefinition Item;
        if(Manager && Manager->Items && Manager->Items->GetItem(DraggingItem,Item))
        {
            BattleHUDDraw::FPainter P{G,E,Layer,DesignScale,*Style};const FVector2D At=MouseDesign+DesignOrigin/DesignScale;
            P.Icon(Item.Icon?Item.Icon:Style->DefaultItemIcon,BattleHUDDraw::PanelRect(At.X+14,At.Y+14,64,64),Item.Label.ToString(),Style->Hover);
            Layer=P.Layer;
        }
    }
    const auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    const ABattleUnitBase* Unit=PC ? PC->InspectedUnit.Get():nullptr;
    if (IsValid(Unit) && Unit->IsAlive() && !PC->bIsUnitDragging)
    {
        TArray<FVector2D> Points;
        const float Radius=FMath::Max(35.f,Unit->GetSelectionRadius()*1.2f);
        for(int32 I=0;I<=6;++I)
        {
            const float Angle=I*PI/3.f; FVector2D P;
            if(PC->ProjectWorldLocationToScreen(Unit->GetActorLocation()+FVector(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius,4),P,true))
                Points.Add(DesignOrigin+ScreenToDesign(P)*DesignScale);
        }
        if(Points.Num()==7) FSlateDrawElement::MakeLines(E,Layer++,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.15f,.8f,1.f,1.f),true,3.f);
    }
    return Super::NativePaint(A,G,C,E,Layer,W,Enabled);
}

int32 UBattleHUDRegionWidget::NativePaint(const FPaintArgs& A,const FGeometry& G,const FSlateRect& C,FSlateWindowElementList& E,int32 L,const FWidgetStyle& W,bool Enabled) const
{ return Owner.IsValid() ? Owner->PaintRegion(Region,G,E,L) : L; }
FReply UBattleHUDRegionWidget::NativeOnMouseMove(const FGeometry& G,const FPointerEvent& E) { return Owner.IsValid()?Owner->PointerMove(Region,E):FReply::Unhandled(); }
void UBattleHUDRegionWidget::NativeOnMouseLeave(const FPointerEvent& E) { Super::NativeOnMouseLeave(E); if(Owner.IsValid())Owner->PointerLeave(Region); }
FReply UBattleHUDRegionWidget::NativeOnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) { return Owner.IsValid()?Owner->PointerDown(Region,E):FReply::Unhandled(); }
FReply UBattleHUDRegionWidget::NativeOnMouseButtonUp(const FGeometry& G,const FPointerEvent& E) { return Owner.IsValid()?Owner->PointerUp(Region,E):FReply::Unhandled(); }
FReply UBattleHUDRegionWidget::NativeOnMouseWheel(const FGeometry& G,const FPointerEvent& E) { return Owner.IsValid()?Owner->Wheel(Region,E):FReply::Unhandled(); }
void UBattleHUDRegionWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& E)
{ Super::NativeOnMouseCaptureLost(E);if(Owner.IsValid()){Owner->EndVolumeDrag();Owner->CancelItemDrag();} }
