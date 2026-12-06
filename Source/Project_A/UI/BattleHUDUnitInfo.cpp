#include "BattleHUDWidget.h"
#include "BattleHUDStyle.h"
#include "BattleHUDDraw.h"
#include "BattleUIData.h"
#include "../AutoBattlePlayerController.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../BenchTile.h"
#include "../Skills/UnitSkill.h"
#include "../Shop/ShopTransactionManager.h"
#include "../Shop/ItemManager.h"

namespace
{
    float DescriptionHeight(const FBattleUnitDetailCard& Card)
    {
        const float TextHeight=Card.Lines.IsEmpty()?0.f:Card.Lines.Num()*(Card.BodyFontSize+5.f)-5.f;
        return Card.HeaderHeight+8.f+TextHeight+Card.Padding.Bottom;
    }
    struct FUnitInfoTextLayout
    {
        float BarY,BarHeight,BarStep,BarX,MetadataY,SeparatorY,StatsY,StatStep,SkillsSeparatorY,SkillsY,SkillStep;
        explicit FUnitInfoTextLayout(const FBattleUnitInfoFontSizes& F,float IconSize)
        {
            BarY=FMath::Max(51.f,FMath::Max(F.Name,F.Stars)+29.f);
            BarHeight=FMath::Max(19.f,FMath::Max(F.BarLabel,F.BarValue)+5.f);
            BarStep=BarHeight+9.f;BarX=FMath::Max(60.f,F.BarLabel*2.f+32.f);
            MetadataY=BarY+BarStep*2.f+1.f;SeparatorY=MetadataY+F.Metadata+11.f;
            StatsY=SeparatorY+13.f;StatStep=FMath::Max(27.f,FMath::Max(F.StatLabel,F.StatValue)+13.f);
            SkillsSeparatorY=StatsY+StatStep*4.f+7.f;SkillsY=SkillsSeparatorY+14.f;
            SkillStep=FMath::Max(IconSize+12.f,F.SkillName+F.SkillType+20.f);
        }
    };
}

void UBattleHUDWidget::SetUnitHoverCandidate(ABattleUnitBase* Unit,float Delta)
{
    auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());if(!PC)return;
    if(InfoHoverCandidate.Get()!=Unit){InfoHoverCandidate=Unit;InfoHoverSeconds=0;PC->ClearInspection();}
    if(!IsValid(Unit)){InfoHoverSeconds=0;PC->ClearInspection();return;}
    InfoHoverSeconds+=FMath::Max(0.f,Delta);
    if(InfoHoverSeconds>=Style->UnitHoverDelay)PC->InspectUnit(Unit);
    else PC->ClearInspection();
}
void UBattleHUDWidget::UpdateUnitHover(float Delta)
{
    if(!Style->bHoverUnitInfo)return;
    auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    ABattleUnitBase* Unit=nullptr;
    if(PC&&bHasMouse&&!PC->IsUnitDragActive()&&!IsItemDragActive()&&!bAudioSettingsOpen)
    {
        FHitResult Hit;
        if(PC->GetBoardClickHit(Hit))
        {
            Unit=Cast<ABattleUnitBase>(Hit.GetActor());
            if(const auto* Tile=Cast<ABoardTile>(Hit.GetActor()))Unit=Cast<ABattleUnitBase>(Tile->OccupiedUnit);
            if(const auto* Bench=Cast<ABenchTile>(Hit.GetActor()))Unit=Cast<ABattleUnitBase>(Bench->OccupiedUnit);
        }
    }
    SetUnitHoverCandidate(Unit,Delta);
}

void UBattleHUDWidget::LayoutUnitInfo()
{
    using namespace BattleHUDDraw;
    auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    const auto* Unit=PC?PC->InspectedUnit.Get():nullptr;
    UnitDetailCards.Reset();if(!IsValid(Unit))return;
    for(const auto* Skill:Unit->GetEquippedSkills())if(Skill)
    {
        auto& Card=UnitDetailCards.AddDefaulted_GetRef();Card.Title=BattleUIData::SkillName(Skill);
        Card.bSkill=true;
        Card.Body=BattleUIData::SkillText(Unit,Skill);Card.Icon=Skill->Icon?Skill->Icon:Style->DefaultSkillIcon;
    }
    auto* Manager=GetTransactions();
    int32 Items=0;
    for(const FName Id:Unit->GetEquippedItems())
    {
        FItemDefinition Item;
        if(!Manager||!Manager->Items||!Manager->Items->GetItem(Id,Item))continue;
        auto& Card=UnitDetailCards.AddDefaulted_GetRef();Card.Title=Item.Label.ToString();
        Card.Body=BattleUIData::ItemText(Item);Card.Icon=Item.Icon?Item.Icon:Style->DefaultItemIcon;++Items;
    }
    const auto& UF=Style->UnitInfoFonts;const FUnitInfoTextLayout MainLayout(UF,FMath::Clamp(Style->UnitInfoSkillIconSize,16.f,96.f));
    const float MainW=FMath::Max(FMath::Clamp(Style->HoverInfoWidth,340.f,500.f),72.f+2.f*(7.f*UF.StatLabel+3.25f*UF.StatValue+12.f));
    const float MainH=MainLayout.SkillsY+26.f+Unit->GetEquippedSkills().Num()*MainLayout.SkillStep+(Items?70.f:0.f);
    const float DetailW=FMath::Clamp(Style->UnitDetailWidth,260.f,500.f),Gap=10.f;
    const float Spacing=FMath::Clamp(Style->DescriptionCardSpacing,0.f,64.f);
    const auto Pad=[](float Value){return FMath::IsFinite(Value)?FMath::Clamp(Value,0.f,64.f):0.f;};
    const FMargin CardPadding(Pad(Style->DescriptionPadding.Left),Pad(Style->DescriptionPadding.Top),Pad(Style->DescriptionPadding.Right),Pad(Style->DescriptionPadding.Bottom));
    const float Bottom=FMath::Max(400.f,static_cast<float>(RegionRects[3].Top)-12.f),Top=16.f;
    const float Available=Bottom-Top;
    float StackH=0.f,Reduction=0.f;
    for(;;)
    {
        StackH=0;bool CanShrink=false;
        for(auto& Card:UnitDetailCards)
        {
            const auto& F=Card.bSkill?Style->SkillDescriptionFonts:Style->ItemDescriptionFonts;
            const float Minimum=FMath::Min(F.Body,Style->MinimumDescriptionFontSize);
            Card.TitleFontSize=F.Title;Card.BodyFontSize=FMath::Max(Minimum,F.Body-Reduction);
            Card.Padding=CardPadding;
            Card.IconSize=Card.bSkill?FMath::Clamp(Style->SkillDescriptionIconSize,16.f,96.f):32.f;
            CanShrink|=Card.BodyFontSize>Minimum;
            const float InnerWidth=FMath::Max(40.f,DetailW-CardPadding.Left-CardPadding.Right);
            const int32 TitleLines=FMath::Min(2,Wrap(Card.Title,InnerWidth-Card.IconSize-10.f,Font(*Style,Card.TitleFontSize)).Num());
            Card.HeaderHeight=CardPadding.Top+FMath::Max(Card.IconSize,TitleLines*(Card.TitleFontSize+2.f))+8.f;
            Card.Lines=BattleHUDRichText::Wrap(Card.Body,InnerWidth,Font(*Style,Card.BodyFontSize));
            StackH+=DescriptionHeight(Card)+Spacing;
        }
        StackH=FMath::Max(0.f,StackH-Spacing);
        if(StackH<=Available||!CanShrink||!Style->bAutoShrinkDescriptionFonts)break;
        Reduction+=1.f;
    }
    // 긴 설명은 글자를 줄이고, 그래도 넘치면 마지막 줄을 생략해 화면 안에 유지한다.
    if(StackH>Available&&!UnitDetailCards.IsEmpty())
    {
        const float Each=(Available-Spacing*(UnitDetailCards.Num()-1))/UnitDetailCards.Num();
        StackH=0;
        for(auto& Card:UnitDetailCards)
        {
            const int32 MaxLines=FMath::Max(1,FMath::FloorToInt((Each-Card.HeaderHeight-8.f-Card.Padding.Bottom+5.f)/(Card.BodyFontSize+5.f)));
            if(Card.Lines.Num()>MaxLines){Card.Lines.SetNum(MaxLines);Card.Lines.Last().Append(TEXT("…"),BattleHUDRichText::ETone::Normal);}
            StackH+=DescriptionHeight(Card)+Spacing;
        }
        StackH=FMath::Max(0.f,StackH-Spacing);
    }
    FVector2D At(Style->ReferenceSize.X*.5f,Style->ReferenceSize.Y*.4f),Screen;
    if(PC->ProjectWorldLocationToScreen(Unit->GetActorLocation()+FVector(0,0,100),Screen,true))At=ScreenToDesign(Screen);
    const float BundleW=MainW+(UnitDetailCards.IsEmpty()?0.f:Gap+DetailW);
    float LeftBound=RegionVisible[0]?RegionRects[0].Right+12.f:16.f;
    float RightBound=RegionVisible[1]?RegionRects[1].Left-12.f:Style->ReferenceSize.X-16.f;
    if(RightBound-LeftBound<BundleW){LeftBound=16.f;RightBound=Style->ReferenceSize.X-16.f;}
    const float RightSpace=RightBound-At.X-60.f,LeftSpace=At.X-60.f-LeftBound;
    const bool ToRight=RightSpace>=BundleW||(LeftSpace<BundleW&&RightSpace>=LeftSpace);
    const float BundleX=FMath::Clamp(static_cast<float>(ToRight?At.X+60.f:At.X-60.f-BundleW),LeftBound,FMath::Max(LeftBound,RightBound-BundleW));
    const float MainY=FMath::Clamp(static_cast<float>(At.Y-MainH*.5f),Top,FMath::Max(Top,Bottom-MainH));
    const float DetailY=FMath::Clamp(MainY+90.f,Top,FMath::Max(Top,Bottom-StackH));
    const float BundleY=FMath::Min(MainY,DetailY);
    const float BundleH=FMath::Max(MainY+MainH,DetailY+StackH)-BundleY;
    RegionRects[2]=PanelRect(BundleX,BundleY,BundleW,BundleH);
    InfoMainRect=PanelRect(ToRight||UnitDetailCards.IsEmpty()?0.f:DetailW+Gap,MainY-BundleY,MainW,MainH);
    float Y=DetailY-BundleY;
    for(auto& Card:UnitDetailCards)
    {
        const float Height=DescriptionHeight(Card);
        Card.Rect=PanelRect(ToRight?MainW+Gap:0.f,Y,DetailW,Height);Y+=Height+Spacing;
    }
}

int32 UBattleHUDWidget::PaintInfo(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    const auto* PC=Cast<AAutoBattlePlayerController>(GetOwningPlayer());
    const auto* Unit=PC?PC->InspectedUnit.Get():nullptr;if(!IsValid(Unit))return L;
    const float W=InfoMainRect.Right-InfoMainRect.Left,H=InfoMainRect.Bottom-InfoMainRect.Top;
    const FGeometry MainG=G.MakeChild(FVector2D(W,H)*DesignScale,
        FSlateLayoutTransform(FVector2D(InfoMainRect.Left,InfoMainRect.Top)*DesignScale));
    FPainter P{MainG,E,L,DesignScale,*Style};
    const float SkillIcon=FMath::Clamp(Style->UnitInfoSkillIconSize,16.f,96.f);
    const auto& UF=Style->UnitInfoFonts;const FUnitInfoTextLayout M(UF,SkillIcon);
    P.Box(PanelRect(0,0,W,H),Style->Background,10,Style->Outline);
    const FString Name=Unit->Definition.DisplayName.IsEmpty()?Unit->UnitID.ToString():Unit->Definition.DisplayName.ToString();
    P.Text(Name,16,13,UF.Name);P.Text(FString::ChrN(Unit->StarLevel,TCHAR(0x2605)),W-70,15,UF.Stars,Style->Accent);
    const auto& S=Unit->FinalStats;const auto Base=BattleUIData::BaseStatsForDisplay(Unit);
    const auto Bar=[&](const TCHAR* Label,float Value,float Max,float Y,FLinearColor Color)
    {
        P.Text(Label,16,Y,UF.BarLabel,Muted);P.Box(PanelRect(M.BarX,Y+2,W-M.BarX-16,M.BarHeight),Style->Card,3);
        const float Fill=(W-M.BarX-16)*FMath::Clamp(Value/FMath::Max(1.f,Max),0.f,1.f);
        if(Fill>0)P.Box(PanelRect(M.BarX,Y+2,Fill,M.BarHeight),Color,3);
        P.Text(FString::Printf(TEXT("%.0f / %.0f"),Value,Max),M.BarX+16,Y,UF.BarValue);
    };
    Bar(TEXT("체력"),Unit->CurrentHP,S.MaxHealth,M.BarY,Green);
    if(Unit->UsesMana())Bar(TEXT("마나"),Unit->CurrentMana,S.MaxMana,M.BarY+M.BarStep,Style->Magical);
    else P.Text(TEXT("패시브 유닛"),16,M.BarY+M.BarStep+2,UF.Metadata,Muted);
    P.Text(FString::Printf(TEXT("보호막 %.0f"),Unit->CurrentShield),16,M.MetadataY,UF.Metadata,Style->Hover);
    P.Text(FString::Printf(TEXT("%d코스트 · %s"),Unit->Definition.Cost,Unit->TeamType==EBattleTeam::Player?TEXT("아군"):TEXT("적")),W-135,M.MetadataY,UF.Metadata,Style->Accent);
    P.Box(PanelRect(16,M.SeparatorY,W-32,1),Style->Outline,0);
    const TCHAR* Labels[8]={TEXT("공격력"),TEXT("주문력"),TEXT("방어력"),TEXT("마법 저항력"),TEXT("공격 속도"),TEXT("치명타 확률"),TEXT("사거리"),TEXT("치명타 데미지")};
    const float Values[8]={S.AttackDamage,S.AbilityPower,S.Armor,S.MagicResistance,S.AttackSpeed,S.CriticalChance,float(S.AttackRange),S.CriticalMultiplier};
    const float Original[8]={Base.AttackDamage,Base.AbilityPower,Base.Armor,Base.MagicResistance,Base.AttackSpeed,Base.CriticalChance,float(Base.AttackRange),Base.CriticalMultiplier};
    for(int32 I=0;I<8;++I)
    {
        const float X=I%2==0?16.f:W*.5f+8.f,Right=I%2==0?W*.5f-12.f:W-16.f,Y=M.StatsY+(I/2)*M.StatStep;
        const FString Value=I==4?FString::Printf(TEXT("%.2f"),Values[I]):I==5||I==7?FString::Printf(TEXT("%.0f%%"),Values[I]*100.f):I==6?FString::Printf(TEXT("%d칸"),S.AttackRange):FString::Printf(TEXT("%.0f"),Values[I]);
        const auto Width=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value,Font(*Style,UF.StatValue));
        P.Text(Labels[I],X,Y,UF.StatLabel);P.Text(Value,Right-Width.X,Y,UF.StatValue,Values[I]>Original[I]+.0001f?Style->IncreasedStat:FLinearColor::White);
    }
    P.Box(PanelRect(16,M.SkillsSeparatorY,W-32,1),Style->Outline,0);float Y=M.SkillsY;
    for(const auto* Skill:Unit->GetEquippedSkills())if(Skill)
    {
        P.Icon(Skill->Icon?Skill->Icon:Style->DefaultSkillIcon,PanelRect(16,Y,SkillIcon,SkillIcon),BattleUIData::SkillName(Skill),Style->Outline);
        const float TextY=Y+FMath::Max(3.f,(SkillIcon-UF.SkillName-UF.SkillType-10.f)*.5f);
        P.Text(BattleUIData::SkillName(Skill),26+SkillIcon,TextY,UF.SkillName);P.Text(Skill->IsA<UUnitActiveSkill>()?TEXT("액티브"):TEXT("패시브"),26+SkillIcon,TextY+UF.SkillName+10.f,UF.SkillType,Muted);Y+=M.SkillStep;
    }
    auto* Manager=GetTransactions();int32 ItemIndex=0;
    for(const FName Id:Unit->GetEquippedItems())
    {
        FItemDefinition Item;if(!Manager||!Manager->Items||!Manager->Items->GetItem(Id,Item))continue;
        P.Icon(Item.Icon?Item.Icon:Style->DefaultItemIcon,PanelRect(16+ItemIndex*64,Y+8,54,54),Item.Label.ToString(),Style->Outline);++ItemIndex;
    }
    FPainter Cards{G,E,P.Layer,DesignScale,*Style};
    for(const auto& Card:UnitDetailCards)
    {
        const auto& R=Card.Rect;Cards.Box(R,Style->Background,9,Style->Outline);
        const auto& Pad=Card.Padding;
        Cards.Icon(Card.Icon,PanelRect(R.Left+Pad.Left,R.Top+Pad.Top,Card.IconSize,Card.IconSize),Card.Title,Style->Outline);
        const auto Titles=Wrap(Card.Title,R.Right-R.Left-Pad.Left-Pad.Right-Card.IconSize-10.f,Font(*Style,Card.TitleFontSize));
        const float TitleY=R.Top+Pad.Top+FMath::Max(0.f,(Card.IconSize-FMath::Min(2,Titles.Num())*(Card.TitleFontSize+2.f))*.5f);
        for(int32 I=0;I<FMath::Min(2,Titles.Num());++I)Cards.Text(Titles[I],R.Left+Pad.Left+Card.IconSize+10.f,TitleY+I*(Card.TitleFontSize+2.f),Card.TitleFontSize,Style->Accent);
        Cards.Box(PanelRect(R.Left+Pad.Left,R.Top+Card.HeaderHeight,R.Right-R.Left-Pad.Left-Pad.Right,1),Style->Outline,0);
        float LineY=R.Top+Card.HeaderHeight+8.f;
        for(const auto& Line:Card.Lines){Cards.RichLine(Line,R.Left+Pad.Left,LineY,Card.BodyFontSize);LineY+=Card.BodyFontSize+5.f;}
    }
    return Cards.Layer;
}
