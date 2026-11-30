#include "BattleHUDWidget.h"
#include "BattleHUDDraw.h"
#include "BattleUIData.h"
#include "BattleHUDSubsystem.h"
#include "../AutoBattlePlayerController.h"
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
    const FString Left[]={FString::Printf(TEXT("공격력     %.0f"),Stats.AttackDamage),FString::Printf(TEXT("방어력     %.0f"),Stats.Armor),FString::Printf(TEXT("공격 속도  %.2f"),Stats.AttackSpeed),FString::Printf(TEXT("사거리     %d칸"),Stats.AttackRange)};
    const FString Right[]={FString::Printf(TEXT("주문력  %.0f"),Stats.AbilityPower),FString::Printf(TEXT("마저    %.0f"),Stats.MagicResistance),FString::Printf(TEXT("치명타  %.0f%%"),Stats.CriticalChance*100),FString::Printf(TEXT("배율    %.0f%%"),Stats.CriticalMultiplier*100)};
    for(int32 I=0;I<4;++I){P.Text(Left[I],18,167+I*27,16);P.Text(Right[I],W*.53f,167+I*27,16);}
    P.Box(PanelRect(18,282,W-36,1),Style->Outline,0);
    float Y=297;
    for(const auto* Skill:Unit->GetEquippedSkills())
    {
        if(!Skill || Y+56>H-90)continue;
        const FString Key=TEXT("Skill.")+Skill->GetPathName();
        const FString Label=BattleUIData::SkillName(Skill);
        P.Icon(Skill->Icon?Skill->Icon:Style->DefaultSkillIcon,PanelRect(18,Y,50,50),Label,HoverKey==Key?Style->Hover:Style->Outline);
        P.Text(Label,80,Y+3,18);
        P.Text(Skill->IsA<UUnitActiveSkill>()?TEXT("액티브 · 효과 보기"):TEXT("패시브 · 효과 보기"),80,Y+29,14,Muted);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Info;Hit.Action=EBattleHUDAction::Skill;Hit.Key=Key;Hit.Rect=PanelRect(18,Y,W-36,53);
        Hit.Title=Label;Hit.Detail=BattleUIData::SkillText(Unit,Skill);Hit.Icon=Skill->Icon;AddHit(MoveTemp(Hit));Y+=65;
    }
    const auto Equipment=Unit->GetEquippedItems();auto* Manager=GetTransactions();
    Y=H-80;
    for(int32 I=0;I<3;++I)
    {
        const float X=18+I*76;FItemDefinition Item;
        const bool Valid=Equipment.IsValidIndex(I)&&Manager&&Manager->Items&&Manager->Items->GetItem(Equipment[I],Item);
        const FString Key=FString::Printf(TEXT("Equipped.%d"),I);
        P.Icon(Valid?(Item.Icon?Item.Icon:Style->DefaultItemIcon):nullptr,PanelRect(X,Y,64,64),Valid?Item.Label.ToString():TEXT(""),HoverKey==Key?Style->Hover:Style->Outline);
        if(Valid){FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Info;Hit.Action=EBattleHUDAction::Item;Hit.Key=Key;Hit.Rect=PanelRect(X,Y,64,64);Hit.Title=Item.Label.ToString();Hit.Detail=BattleUIData::ItemText(Item);Hit.Icon=Item.Icon;AddHit(MoveTemp(Hit));}
    }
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
        if(Allowed)P.Text(FString::Printf(TEXT("판매 가격  %d 골드 · 장착 아이템은 보관함으로 반환"),Price),W*.3f,H*.55f,21);
        else P.Text(TEXT("전투 중에는 대기석의 아군만 판매할 수 있습니다."),W*.3f,H*.55f,19,Muted);
        return P.Layer;
    }
    P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Style->Outline);
    auto* Shop=Manager->Shop.Get();const bool Reward=Manager->GetMatchState().Phase==EShopPhase::RewardSelection;
    P.Text(Reward?TEXT("보상 선택 · 하나를 선택하세요"):TEXT("유닛 상점"),22,13,24,Style->Accent);
    P.Text(FString::Printf(TEXT("골드  %d"),Shop->GetGold()),W-175,15,22,Style->Accent);
    const auto Button=[&](const TCHAR* Label,FVector2D Position,FVector2D Size,EBattleHUDAction Action,const TCHAR* Key)
    {
        const auto ButtonRect=PanelRect(Position.X,Position.Y,Size.X,Size.Y);
        P.Box(ButtonRect,HoverKey==Key?Style->Card:Style->Background,6,Style->Outline);
        const auto Lines=Wrap(Label,Size.X-20,Font(*Style,16));
        float Y=Position.Y+FMath::Max(6.f,static_cast<float>((Size.Y-Lines.Num()*22)*.5));
        for(const auto& Line:Lines){P.Text(Line,Position.X+10,Y,16);Y+=22;}
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Shop;Hit.Action=Action;Hit.Key=Key;Hit.Rect=ButtonRect;AddHit(MoveTemp(Hit));
    };
    if(!Reward)
    {
        Button(TEXT("새로고침\n2 골드"),Style->ShopRerollPosition,Style->ShopRerollSize,EBattleHUDAction::Reroll,TEXT("Reroll"));
        Button(Shop->IsShopLocked()?TEXT("잠금 해제"):TEXT("상점 잠금"),Style->ShopLockPosition,Style->ShopLockSize,EBattleHUDAction::Lock,TEXT("Lock"));
    }
    const auto Offers=Shop->GetOffers();const auto Rewards=Shop->GetRewards();
    const int32 Count=Reward?AShopManager::RewardSlots:AShopManager::ShopSlots;
    const float CardsLeft=Reward?22.f:FMath::Clamp(Style->ShopCardsLeft,22.f,W*.4f);
    const float CW=(W-CardsLeft-22-(Count-1)*12)/Count,CH=H-96;
    for(int32 I=0;I<Count;++I)
    {
        const float X=CardsLeft+I*(CW+12),Y=58;FString Label,Sub,Detail;UTexture2D* Icon=nullptr;bool Valid=false;
        if(Reward&&Rewards.IsValidIndex(I))
        {
            const auto& Offer=Rewards[I];Valid=true;
            if(Offer.Kind==ERewardKind::Unit){const auto* Def=FindDefinition(Offer.DefinitionId);Label=Def?Def->DisplayName.ToString():Offer.DefinitionId.ToString();Icon=Def?Def->Portrait.Get():nullptr;Sub=FString::ChrN(Offer.Stars,TCHAR(0x2605))+TEXT(" 유닛");}
            else if(Offer.Kind==ERewardKind::Item){FItemDefinition Item;if(Manager->Items&&Manager->Items->GetItem(Offer.DefinitionId,Item)){Label=Item.Label.ToString();Icon=Item.Icon;Detail=BattleUIData::ItemText(Item);Sub=TEXT("아이템");}}
            else if(Offer.Kind==ERewardKind::Gold){Label=FString::Printf(TEXT("%d 골드"),Offer.GoldAmount);Sub=TEXT("골드 보상");}
            else if(Offer.Kind==ERewardKind::RandomUnit){Label=TEXT("무작위 유닛");Sub=FString::Printf(TEXT("%d코스트 · %d성"),Offer.UnitCost,Offer.Stars);}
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
        P.Icon(Icon?Icon:(Sub==TEXT("아이템")?Style->DefaultItemIcon.Get():Style->DefaultUnitPortrait.Get()),PanelRect(X+10,Y+11,Pic,Pic),Label,Style->Outline);
        const auto LabelLines=Wrap(Label,CW-Pic-30,Font(*Style,19));
        for(int32 Line=0;Line<FMath::Min(2,LabelLines.Num());++Line)P.Text(LabelLines[Line],X+Pic+20,Y+19+Line*25,19);
        P.Text(Sub,X+Pic+20,Y+85,17,Style->Accent);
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
