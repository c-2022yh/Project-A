#include "UnitPreviewInfo.h"

#include "ProjectUITheme.h"
#include "BattleUIData.h"
#include "BattleHUDStyle.h"
#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "UnitPreviewInfo"

namespace
{
USizeBox* Sized(UWidgetTree& Tree, UWidget& Child, float Width, float Height)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    if (Width > 0.f) Box->SetWidthOverride(Width);
    if (Height > 0.f) Box->SetHeightOverride(Height);
    Box->SetContent(&Child);
    return Box;
}

}

void UUnitPreviewInfo::Configure(FDataTableRowHandle Row, int32 Stars)
{
    if (UnitData == Row && SelectedStars == Stars && Details) return;
    UnitData = Row;
    SelectedStars = FMath::Clamp(Stars, 1, 2);
    if (Details) RefreshDetails();
}

TSharedRef<SWidget> UUnitPreviewInfo::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        DetailsScroll = WidgetTree->ConstructWidget<UScrollBox>();
        WidgetTree->RootWidget = DetailsScroll;
        Details = WidgetTree->ConstructWidget<UVerticalBox>();
        DetailsScroll->AddChild(Details);
        SkillTextStyles = NewObject<UDataTable>(this);
        SkillTextStyles->RowStruct = FRichTextStyleRow::StaticStruct();
        const auto& Style = *GetDefault<UBattleHUDStyle>();
        const auto AddTextStyle = [this](FName Name, FLinearColor Color)
        {
            FRichTextStyleRow Row;
            Row.TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 16));
            Row.TextStyle.SetColorAndOpacity(Color);
            SkillTextStyles->AddRow(Name, Row);
        };
        AddTextStyle(TEXT("Default"), UProjectUITheme::Text);
        AddTextStyle(TEXT("physical"), Style.TooltipPhysicalColor);
        AddTextStyle(TEXT("magic"), Style.TooltipMagicColor);
        AddTextStyle(TEXT("heal"), Style.TooltipHealColor);
        AddTextStyle(TEXT("shield"), Style.TooltipShieldColor);
        AddTextStyle(TEXT("highlight"), Style.TooltipHighlightColor);
        RefreshDetails();
    }
    return Super::RebuildWidget();
}

void UUnitPreviewInfo::RefreshDetails()
{
    if (!Details || !GetWorld()) return;
    const auto* Definition = UnitData.GetRow<FUnitDefinition>(TEXT("Unit info preview"));
    if (!Definition) return;
    auto& Tree = *WidgetTree;
    Details->ClearChildren();
    DetailsScroll->ScrollToStart();
    const FText Name = Definition->DisplayName.IsEmpty() ? FText::FromName(UnitData.RowName) : Definition->DisplayName;
    Details->AddChildToVerticalBox(UProjectUITheme::Label(Tree, Name, 24, UProjectUITheme::Gold, true));
    auto* Tier = UProjectUITheme::Label(Tree, FText::Format(LOCTEXT("PreviewTier", "{0}성 · 기본 능력치"), SelectedStars), 16, UProjectUITheme::Muted);
    Details->AddChildToVerticalBox(Tier)->SetPadding(FMargin(0.f, 4.f, 0.f, 12.f));

    // 진화 선택창과 같은 임시 유닛 경로로 BP 스킬 설정/성급 계산을 재사용한다.
    // 로스터에는 등록하지 않으며, 텍스트를 읽은 즉시 파괴한다.
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Preview = GetWorld()->SpawnActor<ABattleUnitBase>(ABattleUnitBase::StaticClass(), FVector(0, 0, -100000), FRotator::ZeroRotator, Params);
    FDataTableRowHandle Row;
    Row.DataTable = UnitData.DataTable;
    Row.RowName = UnitData.RowName;
    FString Error;
    if (!Preview || !Preview->InitializeUnit(Row, EBattleTeam::Player, SelectedStars, Error))
    {
        if (Preview) Preview->Destroy();
        auto* Failure = UProjectUITheme::Label(Tree, LOCTEXT("DetailsUnavailable", "유닛 정보를 불러오지 못했습니다."), 16, UProjectUITheme::Muted);
        Failure->SetAutoWrapText(true);
        Details->AddChildToVerticalBox(Failure);
        return;
    }
    Preview->SetActorHiddenInGame(true);
    Preview->SetActorEnableCollision(false);
    Preview->SetActorTickEnabled(false);
    const FUnitStats& Stats = Preview->FinalStats;
    const FString StatsText = FString::Printf(TEXT("체력 %.0f\n공격력 %.0f · 주문력 %.0f\n방어력 %.0f · 마법 저항력 %.0f\n공격 속도 %.2f · 사거리 %d칸\n치명타 확률 %.0f%% · 치명타 피해 %.0f%%"),
        Stats.MaxHealth, Stats.AttackDamage, Stats.AbilityPower, Stats.Armor, Stats.MagicResistance,
        Stats.AttackSpeed, Stats.AttackRange, Stats.CriticalChance * 100.f, Stats.CriticalMultiplier * 100.f);
    auto* StatsLabel = UProjectUITheme::Label(Tree, FText::FromString(StatsText), 16);
    StatsLabel->SetAutoWrapText(true);
    Details->AddChildToVerticalBox(StatsLabel)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    const FText Mana = Preview->UsesMana()
        ? FText::Format(LOCTEXT("Mana", "시작 마나 {0} / 최대 마나 {1}"), FMath::RoundToInt(Stats.StartMana), FMath::RoundToInt(Stats.MaxMana))
        : LOCTEXT("PassiveUnit", "패시브 유닛");
    auto* ManaLabel = UProjectUITheme::Label(Tree, Mana, 16, UProjectUITheme::Accent);
    ManaLabel->SetAutoWrapText(true);
    Details->AddChildToVerticalBox(ManaLabel)->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
    for (const auto* Skill : Preview->GetEquippedSkills())
    {
        if (!Skill) continue;
        auto* Card = Tree.ConstructWidget<UVerticalBox>();
        auto* Header = Tree.ConstructWidget<UHorizontalBox>();
        Card->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
        if (Skill->Icon)
        {
            auto* Icon = Tree.ConstructWidget<UImage>();
            Icon->SetBrushFromTexture(Skill->Icon);
            auto* IconSlot = Header->AddChildToHorizontalBox(Sized(Tree, *Icon, 40.f, 40.f));
            IconSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
            IconSlot->SetVerticalAlignment(VAlign_Center);
        }
        auto* SkillHeading = Tree.ConstructWidget<UVerticalBox>();
        Header->AddChildToHorizontalBox(SkillHeading)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* SkillName = UProjectUITheme::Label(Tree, FText::FromString(BattleUIData::SkillName(Skill)), 18, UProjectUITheme::Accent, true);
        SkillName->SetAutoWrapText(true);
        SkillHeading->AddChildToVerticalBox(SkillName);
        SkillHeading->AddChildToVerticalBox(UProjectUITheme::Label(Tree,
            Skill->IsA<UUnitActiveSkill>() ? LOCTEXT("Active", "액티브") : LOCTEXT("Passive", "패시브"), 14, UProjectUITheme::Muted));
        auto* Body = Tree.ConstructWidget<URichTextBlock>();
        Body->SetTextStyleSet(SkillTextStyles);
        Body->SetText(FText::FromString(BattleUIData::SkillText(Preview, Skill)));
        Body->SetAutoWrapText(true);
        Body->SetVisibility(ESlateVisibility::HitTestInvisible);
        Card->AddChildToVerticalBox(Body);
        Details->AddChildToVerticalBox(UProjectUITheme::Frame(Tree, Card, FMargin(10.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    }
    Preview->Destroy();
}

#undef LOCTEXT_NAMESPACE
