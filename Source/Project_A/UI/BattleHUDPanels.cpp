#include "BattleHUDWidget.h"
#include "BattleHUDDraw.h"
#include "BattleUIData.h"
#include "BattleHUDSubsystem.h"
#include "../AutoBattlePlayerController.h"
#include "../AutoBattleGameMode.h"
#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ShopManager.h"
#include "../Shop/ItemManager.h"
#include "Engine/World.h"

int32 UBattleHUDWidget::PaintInfo(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    const auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    const auto* Unit=PC?PC->InspectedUnit.Get():nullptr;
    if(!IsValid(Unit))return L;
    FPainter P{G,E,L,DesignScale,*Style};
    const auto& R=RegionRects[2]; const float W=R.Right-R.Left,H=R.Bottom-R.Top;
    P.Box(PanelRect(0,0,W,H),Style->Background,12,Style->Outline);
    const FString Name=Unit->Definition.DisplayName.IsEmpty()?Unit->UnitID.ToString():Unit->Definition.DisplayName.ToString();
    P.Text(Name,18,15,24); P.Text(FString::ChrN(Unit->StarLevel,TCHAR(0x2605)),W-105,18,20,Style->Accent);
    P.Text(TEXT("×"),W-35,14,25,Muted);
    FBattleHUDHit Close;Close.Region=EBattleHUDRegion::Info;Close.Action=EBattleHUDAction::CloseInfo;Close.Rect=PanelRect(W-44,4,40,40);Close.Key=TEXT("CloseInfo");AddHit(Close);
    const auto& Stats=Unit->FinalStats;
    const auto Base=BattleUIData::BaseStatsForDisplay(Unit);
    const auto Bar=[&](const TCHAR* Label,float Value,float Max,float Y,FLinearColor Color)
    {
        P.Text(Label,18,Y,15,Muted); P.Box(PanelRect(67,Y+3,W-85,22),Style->Card,4);
        const float Fill=(W-85)*FMath::Clamp(Value/FMath::Max(1.f,Max),0.f,1.f);
        if(Fill>0)P.Box(PanelRect(67,Y+3,Fill,22),Color,4);
        P.Text(FString::Printf(TEXT("%.0f / %.0f"),Value,Max),91,Y+1,15);
    };
    Bar(TEXT("체력"),Unit->CurrentHP,Stats.MaxHealth,61,Green);
    if(Unit->UsesMana())Bar(TEXT("마나"),Unit->CurrentMana,Stats.MaxMana,94,Style->Magical);
    else P.Text(TEXT("패시브 유닛"),18,97,14,Muted);
    P.Text(FString::Printf(TEXT("보호막 %.0f"),Unit->CurrentShield),18,127,14,Style->Hover);
    P.Text(FString::Printf(TEXT("%d코스트 · %s"),Unit->Definition.Cost,Unit->TeamType==EBattleTeam::Player?TEXT("아군"):TEXT("적")),W-147,127,14,Style->Accent);
    P.Box(PanelRect(18,153,W-36,1),Style->Outline,0);
    const TCHAR* LeftLabels[]={TEXT("공격력"),TEXT("방어력"),TEXT("공격 속도"),TEXT("사거리")};
    const TCHAR* RightLabels[]={TEXT("주문력"),TEXT("마법 저항력"),TEXT("치명타 확률"),TEXT("치명타 데미지")};
    const float LeftValues[]={Stats.AttackDamage,Stats.Armor,Stats.AttackSpeed,float(Stats.AttackRange)};
    const float LeftBase[]={Base.AttackDamage,Base.Armor,Base.AttackSpeed,float(Base.AttackRange)};
    const float RightValues[]={Stats.AbilityPower,Stats.MagicResistance,Stats.CriticalChance,Stats.CriticalMultiplier};
    const float RightBase[]={Base.AbilityPower,Base.MagicResistance,Base.CriticalChance,Base.CriticalMultiplier};
    for(int32 I=0;I<4;++I)
    {
        const float RowY=167+I*27;
        const FString Left=I==2?FString::Printf(TEXT("%.2f"),LeftValues[I]):I==3?FString::Printf(TEXT("%d칸"),Stats.AttackRange):FString::Printf(TEXT("%.0f"),LeftValues[I]);
        const FString Right=I>=2?FString::Printf(TEXT("%.0f%%"),RightValues[I]*100):FString::Printf(TEXT("%.0f"),RightValues[I]);
        P.Text(LeftLabels[I],18,RowY,16);P.Text(Left,151,RowY,17,LeftValues[I]>LeftBase[I]+.0001f?Style->IncreasedStat:FLinearColor::White);
        P.Text(RightLabels[I],W*.51f,RowY,16);P.Text(Right,W-68,RowY,17,RightValues[I]>RightBase[I]+.0001f?Style->IncreasedStat:FLinearColor::White);
    }
    P.Box(PanelRect(18,282,W-36,1),Style->Outline,0);
    const float EquipmentSize=FMath::Min(Style->EquippedItemSize,(W-60.f)/3.f);
    const float EquipmentY=H-EquipmentSize-16.f;
    float Y=297;
    for(const auto* Skill:Unit->GetEquippedSkills())
    {
        if(!Skill || Y+56>EquipmentY-12.f)continue;
        const FString Key=TEXT("Skill.")+Skill->GetPathName();
        const FString Label=BattleUIData::SkillName(Skill);
        P.Icon(Skill->Icon?Skill->Icon:Style->DefaultSkillIcon,PanelRect(18,Y,50,50),Label,HoverKey==Key?Style->Hover:Style->Outline);
        P.Text(Label,80,Y+3,18);
        P.Text(Skill->IsA<UUnitActiveSkill>()?TEXT("액티브 · 효과 보기"):TEXT("패시브 · 효과 보기"),80,Y+29,14,Muted);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Info;Hit.Action=EBattleHUDAction::Skill;Hit.Key=Key;Hit.Rect=PanelRect(18,Y,W-36,53);
        Hit.Title=Label;Hit.Detail=BattleUIData::SkillText(Unit,Skill);Hit.Icon=Skill->Icon;AddHit(MoveTemp(Hit));Y+=65;
    }
    const auto Equipment=Unit->GetEquippedItems();auto* Manager=GetTransactions();
    Y=EquipmentY;
    for(int32 I=0;I<3;++I)
    {
        const float X=18+I*(EquipmentSize+12.f);FItemDefinition Item;
        const bool Valid=Equipment.IsValidIndex(I)&&Manager&&Manager->Items&&Manager->Items->GetItem(Equipment[I],Item);
        const FString Key=FString::Printf(TEXT("Equipped.%d"),I);
        P.Icon(Valid?(Item.Icon?Item.Icon:Style->DefaultItemIcon):nullptr,PanelRect(X,Y,EquipmentSize,EquipmentSize),Valid?Item.Label.ToString():TEXT(""),HoverKey==Key?Style->Hover:Style->Outline);
        if(Valid){FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Info;Hit.Action=EBattleHUDAction::Item;Hit.Key=Key;Hit.Rect=PanelRect(X,Y,EquipmentSize,EquipmentSize);Hit.Title=Item.Label.ToString();Hit.Detail=BattleUIData::ItemText(Item);Hit.Icon=Item.Icon;AddHit(MoveTemp(Hit));}
    }
    return P.Layer;
}

int32 UBattleHUDWidget::PaintResult(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    const auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();if(!Mode)return L;
    FPainter P{G,E,L,DesignScale,*Style};const float W=RegionRects[5].Right-RegionRects[5].Left;
    P.Box(PanelRect(0,0,W,190),Style->Background,12,Style->Accent);
    const bool Finished=Mode->bManagedTestFinished||(!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::Victory);
    const bool Defeated=Mode->bManagedDefeated||(!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::GameOver);
    const bool NextRound=!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::RoundClear;
    const FString Title=Finished?TEXT("전체 라운드 클리어!"):FString::Printf(TEXT("%d라운드 %s"),Mode->CurrentRound,Defeated?TEXT("패배"):TEXT("클리어!"));
    P.Text(Title,32,32,30,Style->Accent);
    if(Defeated||Finished||NextRound)
    {
        const FSlateRect R=PanelRect(32,112,W-64,50);P.Box(R,Style->Card,7,Style->Outline);P.Text(NextRound?TEXT("다음 라운드"):TEXT("다시하기"),W*.5f-55,124,20);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Result;Hit.Action=NextRound?EBattleHUDAction::StartCombat:EBattleHUDAction::Restart;Hit.Key=NextRound?TEXT("NextRound"):TEXT("Restart");Hit.Rect=R;AddHit(MoveTemp(Hit));
    }
    else P.Text(TEXT("다음 보상을 준비하고 있습니다."),32,112,19,Muted);
    return P.Layer;
}

int32 UBattleHUDWidget::PaintShop(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    const auto& ShopRect=RegionRects[3];
    FPainter P{G,E,L,DesignScale,*Style};const float W=ShopRect.Right-ShopRect.Left,H=ShopRect.Bottom-ShopRect.Top;
    const float CornerRadius=Style->bShopFillScreenWidth?0.f:14.f;
    auto* Manager=GetTransactions();if(!Manager||!Manager->Shop)return L;
    const auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    if(PC&&PC->bIsUnitDragging)
    {
        int32 Price=0;auto* Unit=PC->GetDraggedUnit();
        const FGuid Id=GetWorld()->GetSubsystem<UBattleHUDSubsystem>()->FindRosterId(Unit);
        const bool Allowed=Manager->GetSellQuote(Id,Price);
        const FLinearColor Color=Allowed?Style->Accent:Red;
        P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Color);
        P.Text(Allowed?TEXT("여기에 놓아 판매"):TEXT("지금은 판매할 수 없습니다"),W*.35f,H*.25f,32,Color);
        if(Allowed)
        {
            P.Text(TEXT("판매 가격"),W*.3f,H*.55f,21);
            P.Gold(Price,W*.3f+110,H*.55f,21);
            P.Text(TEXT("장착 아이템은 보관함으로 반환"),W*.3f,H*.55f+34,17,Muted);
        }
        else P.Text(TEXT("전투 중에는 대기석의 아군만 판매할 수 있습니다."),W*.3f,H*.55f,19,Muted);
        return P.Layer;
    }
    P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Style->Outline);
    auto* Shop=Manager->Shop.Get();const bool Reward=Manager->GetMatchState().Phase==EShopPhase::RewardSelection;
    P.Text(Reward?TEXT("보상 선택 · 하나를 선택하세요"):TEXT("유닛 상점"),22,13,24,Style->Accent);
    P.Gold(Shop->GetGold(),W-175,15,22);
    const auto Button=[&](const TCHAR* Label,FVector2D Position,FVector2D Size,EBattleHUDAction Action,const TCHAR* Key,int32 Cost=-1)
    {
        const auto ButtonRect=PanelRect(Position.X,Position.Y,Size.X,Size.Y);
        P.Box(ButtonRect,HoverKey==Key?Style->Card:Style->Background,6,Style->Outline);
        const auto Lines=Wrap(Label,Size.X-20,Font(*Style,16));
        float Y=Position.Y+FMath::Max(6.f,static_cast<float>((Size.Y-(Cost>=0?26.f:0.f)-Lines.Num()*22)*.5));
        for(const auto& Line:Lines){P.Text(Line,Position.X+10,Y,16);Y+=22;}
        if(Cost>=0)P.Gold(Cost,Position.X+10,Position.Y+Size.Y-28,16);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Shop;Hit.Action=Action;Hit.Key=Key;Hit.Rect=ButtonRect;AddHit(MoveTemp(Hit));
    };
    if(!Reward)
    {
        Button(TEXT("새로고침"),Style->ShopRerollPosition,Style->ShopRerollSize,EBattleHUDAction::Reroll,TEXT("Reroll"),2);
        Button(Shop->IsShopLocked()?TEXT("잠금 해제"):TEXT("상점 잠금"),Style->ShopLockPosition,Style->ShopLockSize,EBattleHUDAction::Lock,TEXT("Lock"));
    }
    const auto Offers=Shop->GetOffers();const auto Rewards=Shop->GetRewards();
    const int32 Count=Reward?AShopManager::RewardSlots:AShopManager::ShopSlots;
    const float CardsLeft=Reward?22.f:FMath::Clamp(Style->ShopCardsLeft,22.f,W*.4f);
    const float CW=(W-CardsLeft-22-(Count-1)*12)/Count,CH=H-96;
    for(int32 I=0;I<Count;++I)
    {
        const float X=CardsLeft+I*(CW+12),Y=58;FString Label,Sub,Detail;UTexture2D* Icon=nullptr;bool Valid=false,ItemCard=false;
        if(Reward&&Rewards.IsValidIndex(I))
        {
            const auto& Offer=Rewards[I];Valid=true;
            if(Offer.Kind==ERewardKind::Unit){const auto* Def=FindDefinition(Offer.DefinitionId);Label=Def?Def->DisplayName.ToString():Offer.DefinitionId.ToString();Icon=Def?Def->Portrait.Get():nullptr;Sub=FString::ChrN(Offer.Stars,TCHAR(0x2605))+TEXT(" 유닛");}
            else if(Offer.Kind==ERewardKind::Item){FItemDefinition Item;ItemCard=true;if(Manager->Items&&Manager->Items->GetItem(Offer.DefinitionId,Item)){Label=Item.Label.ToString();Icon=Item.Icon;Detail=BattleUIData::ItemText(Item);Sub=Item.Rarity==EItemRarity::Rare?TEXT("희귀 아이템"):TEXT("일반 아이템");}}
            else if(Offer.Kind==ERewardKind::Gold){Icon=Style->GoldIcon;Label=FString::Printf(TEXT("%d 골드"),Offer.GoldAmount);Sub=TEXT("골드 보상");}
            else if(Offer.Kind==ERewardKind::RandomUnit){Label=TEXT("무작위 유닛");Sub=FString::Printf(TEXT("%d코스트 · %d성"),Offer.UnitCost,Offer.Stars);}
            else if(Offer.Kind==ERewardKind::RandomItem)
            {
                ItemCard=true;Label=Offer.ItemRarity==EItemRarity::Rare?TEXT("랜덤 희귀 아이템"):TEXT("랜덤 일반 아이템");
                Sub=TEXT("선택 후 공개 · 1개");Detail=TEXT("선택하면 해당 등급의 아이템 1개를 받습니다.");
            }
            else if(Offer.Kind==ERewardKind::RandomItemPair)
            {
                ItemCard=true;const TCHAR* Rarity=Offer.ItemRarity==EItemRarity::Rare?TEXT("희귀"):TEXT("일반");
                Label=FString::Printf(TEXT("%s 랜덤 아이템 ×2"),Rarity);Sub=TEXT("선택 후 공개");
                Detail=FString::Printf(TEXT("선택하면 %s 아이템 2개를 받습니다.\n같은 아이템이 중복될 수 있습니다."),Rarity);
            }
            else{Label=TEXT("무작위 아이템");Sub=TEXT("아이템 보상");}
        }
        else if(!Reward&&Offers.IsValidIndex(I)&&!Offers[I].UnitId.IsNone())
        {
            const auto& Offer=Offers[I];const auto* Def=FindDefinition(Offer.UnitId);Valid=true;
            Label=Offer.Label.IsEmpty()?(Def?Def->DisplayName.ToString():Offer.UnitId.ToString()):Offer.Label.ToString();
            Icon=Def?Def->Portrait.Get():nullptr;Sub=FString::Printf(TEXT("%d 골드"),Offer.Cost);
        }
        const FString Key=(Reward?TEXT("Reward."):TEXT("Buy."))+FString::FromInt(I);
        P.Box(PanelRect(X,Y,CW,CH),Style->Card,8,HoverKey==Key?Style->Accent:Style->Outline);
        if(!Valid){P.Text(TEXT("비어 있음"),X+CW*.3f,Y+CH*.45f,18,Muted);continue;}
        const float Pic=FMath::Min(CH-22,CW*.46f);
        P.Icon(Icon?Icon:(ItemCard?Style->DefaultItemIcon.Get():Style->DefaultUnitPortrait.Get()),PanelRect(X+10,Y+11,Pic,Pic),Label,Style->Outline);
        const auto LabelLines=Wrap(Label,CW-Pic-30,Font(*Style,19));
        for(int32 Line=0;Line<FMath::Min(2,LabelLines.Num());++Line)P.Text(LabelLines[Line],X+Pic+20,Y+19+Line*25,19);
        if(!Reward&&Valid)P.Gold(Offers[I].Cost,X+Pic+20,Y+85,17);
        else P.Text(Sub,X+Pic+20,Y+85,17,Style->Accent);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Shop;Hit.Action=Reward?EBattleHUDAction::Reward:EBattleHUDAction::Buy;
        Hit.Key=Key;Hit.Rect=PanelRect(X,Y,CW,CH);Hit.Index=I;Hit.Revision=Reward?Shop->GetRewardRevision():Shop->GetShopRevision();
        if(!Detail.IsEmpty()){Hit.Title=Label;Hit.Detail=Detail;Hit.Icon=Icon;}AddHit(MoveTemp(Hit));
    }
    P.Text(Feedback.IsEmpty()?TEXT("유닛을 드래그하면 이 패널이 판매 영역으로 바뀝니다."):Feedback,22,H-29,15,Feedback.IsEmpty()?Muted:Style->Accent);
    return P.Layer;
}

int32 UBattleHUDWidget::PaintTooltip(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    FPainter P{G,E,L,DesignScale,*Style};const auto& R=RegionRects[4];
    P.Box(PanelRect(0,0,R.Right-R.Left,R.Bottom-R.Top),Style->Background,10,Style->Outline);
    P.Icon(TooltipIcon,PanelRect(15,15,45,45),TooltipTitle,Style->Hover);P.Text(TooltipTitle,72,23,20,Style->Accent);
    P.Box(PanelRect(16,73,Style->TooltipWidth-32,1),Style->Outline,0);
    const auto Lines=Wrap(TooltipDetail,Style->TooltipWidth-32,Font(*Style,16));
    float Y=85;for(const auto& Line:Lines){if(Y+20>R.Bottom-R.Top)break;P.Text(Line,16,Y,16);Y+=23;}
    return P.Layer;
}
