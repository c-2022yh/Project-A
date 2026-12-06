#include "BattleHUDWidget.h"
#include "BattleHUDStyle.h"
#include "BattleHUDDraw.h"
#include "BattleUIData.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ItemManager.h"
#include "../AutoBattleGameMode.h"
#include "../AutoBattlePlayerController.h"
#include "Engine/World.h"

int32 UBattleHUDWidget::PaintInventory(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    FPainter P{G,E,L,DesignScale,*Style};
    const float W=RegionRects[0].Right-RegionRects[0].Left,H=RegionRects[0].Bottom-RegionRects[0].Top;
    P.Box(PanelRect(0,0,W,H),Style->Background,12,Style->Outline);
    const auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();
    const auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    const bool CanStart=Mode&&Mode->bEncounterReady&&Mode->CurrentPhase==EGamePhase::Preparation&&!Mode->bShowingRoundClear&&PC&&!PC->IsUnitDragActive()&&!IsItemDragActive();
    const FSlateRect StartRect=PanelRect(12,12,W-24,56);
    P.Box(StartRect,CanStart?Style->Card:Style->Background,7,CanStart?Style->Accent:Style->Outline);
    P.Text(CanStart?TEXT("전투 시작"):Mode&&Mode->CurrentPhase==EGamePhase::Combat?TEXT("전투 중"):TEXT("준비 중"),22,28,Style->InventoryFonts.StartButton,CanStart?Style->Accent:Muted);
    FBattleHUDHit Start;Start.Region=EBattleHUDRegion::Inventory;Start.Action=EBattleHUDAction::StartCombat;Start.Key=TEXT("StartCombat");Start.Rect=StartRect;Start.bEnabled=CanStart;AddHit(MoveTemp(Start));
    if(Mode&&CanStart&&Mode->RemainingPreparationTime>0)P.Text(FString::Printf(TEXT("준비 %d초"),FMath::CeilToInt(Mode->RemainingPreparationTime)),14,77,Style->InventoryFonts.Body,Muted);
    P.Box(PanelRect(W-62,78,50,28),Style->Card,4,Style->Outline);P.Text(TEXT("설정"),W-54,83,Style->InventoryFonts.SettingsButton);
    FBattleHUDHit Settings;Settings.Region=EBattleHUDRegion::Inventory;Settings.Action=EBattleHUDAction::AudioSettings;Settings.Key=TEXT("Audio.Open");Settings.Rect=PanelRect(W-62,78,50,28);AddHit(Settings);
    P.Text(TEXT("아이템"),14,103,Style->InventoryFonts.Heading);
    auto* Manager=GetTransactions(); if(!Manager || !Manager->Items)return P.Layer;
    TArray<FName> Ids; TMap<FName,int32> Counts;
    for(FName Id:Manager->Items->GetInventory()){if(!Counts.Contains(Id))Ids.Add(Id);++Counts.FindOrAdd(Id);}
    const float IconSize=W-24,Step=IconSize+12;
    const int32 Rows=FMath::Max(1,FMath::FloorToInt((H-174)/Step));
    const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Ids.Num(),Rows));
    const int32 Page=FMath::Clamp(InventoryPage,0,Pages-1);
    for(int32 I=0;I<Rows && Page*Rows+I<Ids.Num();++I)
    {
        const FName Id=Ids[Page*Rows+I]; FItemDefinition Item;
        if(!Manager->Items->GetItem(Id,Item))continue;
        const float Y=142+I*Step; const FString Key=TEXT("Inventory.")+Id.ToString();
        P.Icon(Item.Icon?Item.Icon:Style->DefaultItemIcon,PanelRect(12,Y,IconSize,IconSize),Item.Label.ToString(),HoverKey==Key||DraggingItem==Id?Style->Hover:Style->Outline);
        P.Text(FString::Printf(TEXT("×%d"),Counts[Id]),W-48,Y+IconSize-26,Style->InventoryFonts.Count,Style->Accent);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Inventory;Hit.Action=EBattleHUDAction::Item;
        Hit.Rect=PanelRect(12,Y,IconSize,IconSize);Hit.Key=Key;Hit.Title=Item.Label.IsEmpty()?Id.ToString():Item.Label.ToString();
        Hit.Detail=BattleUIData::ItemText(Item);Hit.Icon=Item.Icon;AddHit(MoveTemp(Hit));
        Hits.Last().ItemId=Id;
    }
    if(Ids.IsEmpty())P.Text(TEXT("비어있음"),12,153,Style->InventoryFonts.Body,Muted);
    P.Text(FString::Printf(TEXT("%d / %d"),Page+1,Pages),21,H-28,Style->InventoryFonts.Body,Muted);
    return P.Layer;
}

int32 UBattleHUDWidget::PaintMeter(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    FPainter P{G,E,L,DesignScale,*Style}; const float W=Style->MeterSize.X,H=Style->MeterSize.Y;
    P.Box(PanelRect(0,0,W,H),Style->Background,12,Style->Outline);
    const auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();
    if(Mode)
    {
        P.Text(FString::Printf(TEXT("라운드 %d / %d"),Mode->GetDisplayedRound(),Mode->bEnableMainMapRoundTest?5:FMath::Max(1,Mode->MaxRound)),18,14,Style->DamageFonts.Round,Style->Accent);
        const int32 Deployed=Mode->GetDeployedPlayerCount();
        P.Text(FString::Printf(TEXT("배치 인원  %d / %d"),Deployed,Mode->MaxBoardUnits),18,53,Style->DamageFonts.Deployment,Deployed>Mode->MaxBoardUnits?Red:Style->Accent);
    }
    P.Box(PanelRect(16,86,W-32,1),Style->Outline,0);
    P.Text(TEXT("피해량"),18,100,Style->DamageFonts.Heading);
    const FLinearColor Colors[]={Style->Physical,Style->Magical,Style->TrueDamage};
    const TCHAR* Names[]={TEXT("물리"),TEXT("마법"),TEXT("고정")};
    for(int32 I=0;I<3;++I){P.Box(PanelRect(18+I*100,139,12,12),Colors[I],2);P.Text(Names[I],36+I*100,135,Style->DamageFonts.Legend,Muted);}
    const int32 Rows=FMath::Max(1,FMath::FloorToInt((H-216)/65));
    const int32 Start=FMath::Clamp(MeterScroll,0,FMath::Max(0,DamageRows.Num()-Rows));
    float Max=1.f,Total=0.f;
    for(const auto& Row:DamageRows){Max=FMath::Max(Max,Row.Total());Total+=Row.Total();}
    for(int32 I=0;I<Rows && Start+I<DamageRows.Num();++I)
    {
        const auto& Row=DamageRows[Start+I]; const float Y=169+I*65;
        const FString Key=FString::Printf(TEXT("Damage.%d"),Row.EntryId);
        if(HoverKey==Key)P.Box(PanelRect(10,Y-4,W-20,61),Style->Card,6);
        P.Icon(Row.Portrait?Row.Portrait:Style->DefaultUnitPortrait,PanelRect(16,Y,47,47),Row.Label.ToString(),Style->Outline);
        P.Text(FString::ChrN(Row.Stars,TEXT('★'))+TEXT(" ")+Row.Label.ToString(),73,Y,Style->DamageFonts.UnitName);
        P.Text(Number(Row.Total()),W-96,Y,Style->DamageFonts.DamageValue,Style->Accent);
        const float BarW=W-91; P.Box(PanelRect(73,Y+29,BarW,13),FLinearColor(.13f,.16f,.21f,1),2);
        float X=73; const float Values[]={Row.Physical,Row.Magical,Row.TrueDamage};
        for(int32 J=0;J<3;++J){const float Seg=BarW*Values[J]/Max;if(Seg>0)P.Box(PanelRect(X,Y+29,Seg,13),Colors[J],0);X+=Seg;}
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Meter;Hit.Action=EBattleHUDAction::Damage;Hit.Rect=PanelRect(10,Y-4,W-20,61);Hit.Key=Key;
        Hit.Title=Row.Label.ToString()+TEXT(" · 피해 상세");Hit.Icon=Row.Portrait;
        const float Den=FMath::Max(1.f,Row.Total());
        Hit.Detail=FString::Printf(TEXT("물리 피해  %s  (%.1f%%)\n마법 피해  %s  (%.1f%%)\n고정 피해  %s  (%.1f%%)\n\n총 피해량  %s"),
            *Number(Row.Physical),Row.Physical/Den*100,*Number(Row.Magical),Row.Magical/Den*100,*Number(Row.TrueDamage),Row.TrueDamage/Den*100,*Number(Row.Total()));
        AddHit(MoveTemp(Hit));
    }
    if(DamageRows.IsEmpty())P.Text(TEXT("전투 시작 후 집계됩니다."),24,191,Style->DamageFonts.Empty,Muted);
    P.Box(PanelRect(16,H-57,W-32,1),Style->Outline,0);
    P.Text(TEXT("총 피해량"),18,H-43,Style->DamageFonts.TotalLabel);P.Text(Number(Total),W-120,H-45,Style->DamageFonts.TotalValue,Style->Accent);
    return P.Layer;
}
