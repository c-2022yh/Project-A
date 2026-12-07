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

int32 UBattleHUDWidget::PaintResult(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    const auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();if(!Mode)return L;
    FPainter P{G,E,L,DesignScale,*Style};const float W=RegionRects[5].Right-RegionRects[5].Left;
    const bool Finished=Mode->bManagedTestFinished||(!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::Victory);
    P.Box(PanelRect(0,0,W,Finished?270.f:190.f),Style->Background,12,Style->Accent);
    const bool Defeated=Mode->bManagedDefeated||(!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::GameOver);
    const bool NextRound=!Mode->bEnableMainMapRoundTest&&Mode->CurrentPhase==EGamePhase::RoundClear;
    const FString Title=Finished?TEXT("승리!"):FString::Printf(TEXT("%d라운드 %s"),Mode->CurrentRound,Defeated?TEXT("패배"):TEXT("클리어!"));
    P.Text(Title,32,32,Style->ResultFonts.Title,Style->Accent);
    if(Finished) P.Text(TEXT("모든 적을 토벌했습니다!"),32,78,Style->ResultFonts.Body);
    if(Defeated||Finished||NextRound)
    {
        const FSlateRect R=PanelRect(32,112,W-64,50);P.Box(R,Style->Card,7,Style->Outline);P.Text(NextRound?TEXT("다음 라운드"):TEXT("다시하기"),W*.5f-55,124,Style->ResultFonts.Button);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Result;Hit.Action=NextRound?EBattleHUDAction::StartCombat:EBattleHUDAction::Restart;Hit.Key=NextRound?TEXT("NextRound"):TEXT("Restart");Hit.Rect=R;AddHit(MoveTemp(Hit));
    }
    else P.Text(TEXT("다음 보상을 준비하고 있습니다."),32,112,Style->ResultFonts.Body,Muted);
    if(Finished)
    {
        const FSlateRect R=PanelRect(32,182,W-64,50);
        P.Box(R,Style->Card,7,Style->Outline);
        P.Text(TEXT("타이틀 화면으로"),W*.5f-90,194,Style->ResultFonts.Button);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Result;Hit.Action=EBattleHUDAction::ReturnToTitle;
        Hit.Key=TEXT("ReturnToTitle");Hit.Rect=R;AddHit(MoveTemp(Hit));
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
        if(IsValid(Unit)&&Unit->bIsPartyHero)
        {
            P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Style->Outline);
            return P.Layer;
        }
        const FGuid Id=GetWorld()->GetSubsystem<UBattleHUDSubsystem>()->FindRosterId(Unit);
        const bool Allowed=Manager->GetSellQuote(Id,Price);
        const FLinearColor Color=Allowed?Style->Accent:Red;
        P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Color);
        P.Text(Allowed?TEXT("여기에 놓아 방출"):TEXT("지금은 방출할 수 없습니다"),W*.35f,H*.25f,Style->ShopFonts.SaleHeading,Color);
        if(Allowed)
        {
            P.Text(TEXT("방출 반환 골드"),W*.3f,H*.55f,Style->ShopFonts.SalePrice);
            P.Gold(Price,W*.3f+170,H*.55f,Style->ShopFonts.SalePrice);
            P.Text(TEXT("장착 아이템은 보관함으로 반환"),W*.3f,H*.55f+34,Style->ShopFonts.SaleBody,Muted);
        }
        else P.Text(TEXT("전투 중에는 대기석의 아군만 방출할 수 있습니다."),W*.3f,H*.55f,Style->ShopFonts.SaleDenied,Muted);
        return P.Layer;
    }
    P.Box(PanelRect(0,0,W,H),Style->Background,CornerRadius,Style->Outline);
    auto* Shop=Manager->Shop.Get();
    const auto* Mode=GetWorld()->GetAuthGameMode<AAutoBattleGameMode>();
    const bool Evolution=Mode&&Mode->IsHeroEvolutionBlocking();
    const bool Reward=Manager->GetMatchState().Phase==EShopPhase::RewardSelection||(Evolution&&!Shop->GetRewards().IsEmpty());
    P.Text(Reward?TEXT("보상 선택 · 하나를 선택하세요"):TEXT("파티 모집"),22,13,Style->ShopFonts.Heading,Style->Accent);
    P.Gold(Shop->GetGold(),W-175,15,Style->ShopFonts.Gold);
    const auto Button=[&](const TCHAR* Label,FVector2D Position,FVector2D Size,EBattleHUDAction Action,const TCHAR* Key,int32 Cost=-1)
    {
        const auto ButtonRect=PanelRect(Position.X,Position.Y,Size.X,Size.Y);
        const bool Locked=Action==EBattleHUDAction::Lock&&Shop->IsShopLocked();
        UTexture2D* LockIcon=Action==EBattleHUDAction::Lock?(Locked?Style->ShopLockIcon:Style->ShopUnlockIcon):nullptr;
        P.Box(ButtonRect,HoverKey==Key?Style->Card:Style->Background,6,Locked?Style->Accent:Style->Outline);
        const float IconSize=FMath::Min(32.f,static_cast<float>(Size.Y-12.f));
        if(LockIcon)P.Icon(LockIcon,PanelRect(Position.X+Size.X-IconSize-8.f,Position.Y+(Size.Y-IconSize)*.5f,IconSize,IconSize),TEXT(""),Locked?Style->Accent:Style->Outline);
        const auto Lines=Wrap(Label,Size.X-20-(LockIcon?IconSize+8.f:0.f),Font(*Style,Style->ShopFonts.Button));
        float Y=Position.Y+FMath::Max(6.f,static_cast<float>((Size.Y-(Cost>=0?26.f:0.f)-Lines.Num()*(Style->ShopFonts.Button+6.f))*.5));
        for(const auto& Line:Lines){P.Text(Line,Position.X+10,Y,Style->ShopFonts.Button);Y+=Style->ShopFonts.Button+6.f;}
        if(Cost>=0)P.Gold(Cost,Position.X+10,Position.Y+Size.Y-28,Style->ShopFonts.Button);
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
        FLinearColor CardBorder=HoverKey==Key?Style->Accent:Style->Outline;
        float BorderWidth=1.5f;
        // 가격 할인 여부와 무관하게 유닛 정의의 코스트로 카드 색을 정한다.
        if(!Reward&&Valid)
        {
            const auto* Def=FindDefinition(Offers[I].UnitId);
            const int32 UnitCost=Def?Def->Cost:Offers[I].Cost;
            switch(UnitCost)
            {
            case 1:CardBorder=Style->Cost1Border;break;
            case 2:CardBorder=Style->Cost2Border;break;
            case 3:CardBorder=Style->Cost3Border;break;
            case 4:CardBorder=Style->Cost4Border;break;
            case 5:CardBorder=Style->Cost5Border;break;
            default:break;
            }
            if(HoverKey==Key)CardBorder=FMath::Lerp(CardBorder,FLinearColor::White,FMath::Clamp(Style->ShopCostHoverHighlight,0.f,1.f));
            BorderWidth=FMath::Clamp(Style->ShopCostBorderWidth,1.f,8.f);
        }
        P.Box(PanelRect(X,Y,CW,CH),Style->Card,8,CardBorder,BorderWidth);
        if(!Valid){P.Text(TEXT("비어 있음"),X+CW*.3f,Y+CH*.45f,Style->ShopFonts.Empty,Muted);continue;}
        const float Pic=FMath::Min(CH-22,CW*.46f);
        P.Icon(Icon?Icon:(ItemCard?Style->DefaultItemIcon.Get():Style->DefaultUnitPortrait.Get()),PanelRect(X+10,Y+11,Pic,Pic),Label,Style->Outline);
        const auto LabelLines=Wrap(Label,CW-Pic-30,Font(*Style,Style->ShopFonts.CardTitle));
        for(int32 Line=0;Line<FMath::Min(2,LabelLines.Num());++Line)P.Text(LabelLines[Line],X+Pic+20,Y+19+Line*(Style->ShopFonts.CardTitle+6.f),Style->ShopFonts.CardTitle);
        const float SubY=FMath::Max(Y+85.f,Y+19.f+(FMath::Min(2,LabelLines.Num())-1)*(Style->ShopFonts.CardTitle+6.f)+Style->ShopFonts.CardTitle+12.f);
        if(!Reward&&Valid)P.Gold(Offers[I].Cost,X+Pic+20,SubY,Style->ShopFonts.CardBody);
        else P.Text(Sub,X+Pic+20,SubY,Style->ShopFonts.CardBody,Style->Accent);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Shop;Hit.Action=Reward?EBattleHUDAction::Reward:EBattleHUDAction::Buy;
        Hit.Key=Key;Hit.Rect=PanelRect(X,Y,CW,CH);Hit.Index=I;Hit.Revision=Reward?Shop->GetRewardRevision():Shop->GetShopRevision();
        if(!Detail.IsEmpty()){Hit.Title=Label;Hit.Detail=Detail;Hit.Icon=Icon;}if(!Evolution)AddHit(MoveTemp(Hit));
    }
    P.Text(TEXT("유닛을 드래그하면 이 패널이 방출 영역으로 바뀝니다."),22,H-29,Style->ShopFonts.Footer,Muted);
    return P.Layer;
}

int32 UBattleHUDWidget::PaintTooltip(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    FPainter P{G,E,L,DesignScale,*Style};const auto& R=RegionRects[4];
    P.Box(PanelRect(0,0,R.Right-R.Left,R.Bottom-R.Top),Style->Background,10,Style->Outline);
    const float IconSize=FMath::Clamp(Style->HoverTooltipIconSize,16.f,96.f);
    P.Icon(TooltipIcon,PanelRect(15,15,IconSize,IconSize),TooltipTitle,Style->Hover);P.Text(TooltipTitle,27+IconSize,15+FMath::Max(0.f,(IconSize-Style->TooltipFonts.Title)*.5f),Style->TooltipFonts.Title,Style->Accent);
    const float Header=FMath::Max(IconSize+30.f,Style->TooltipFonts.Title+38.f);
    P.Box(PanelRect(16,Header,Style->TooltipWidth-32,1),Style->Outline,0);
    const auto Lines=BattleHUDRichText::Wrap(TooltipDetail,Style->TooltipWidth-32,Font(*Style,Style->TooltipFonts.Body));
    float Y=Header+12.f;for(const auto& Line:Lines){if(Y+Style->TooltipFonts.Body+4.f>R.Bottom-R.Top)break;P.RichLine(Line,16,Y,Style->TooltipFonts.Body);Y+=Style->TooltipFonts.Body+7.f;}
    return P.Layer;
}
