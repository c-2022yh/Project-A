#include "ProjectGameGuide.h"

#include "BasicButton.h"
#include "ProjectUITheme.h"
#include "../AutoBattleGameMode.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"

#define LOCTEXT_NAMESPACE "ProjectGameGuide"

namespace
{
constexpr int32 RoundCount = 5;
constexpr int32 CodexColumns = 4;

USizeBox* Sized(UWidgetTree& Tree, UWidget& Child, float Width, float Height)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    if (Width > 0.f) Box->SetWidthOverride(Width);
    if (Height > 0.f) Box->SetHeightOverride(Height);
    Box->SetContent(&Child);
    return Box;
}

void AddRule(UWidgetTree& Tree, UVerticalBox& Column, const FText& Heading, const FText& Body)
{
    auto* Title = UProjectUITheme::Label(Tree, Heading, 20, UProjectUITheme::Accent, true);
    Column.AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 16.f, 0.f, 4.f));
    auto* Text = UProjectUITheme::Label(Tree, Body, 18);
    Text->SetAutoWrapText(true);
    Column.AddChildToVerticalBox(Text);
}

struct FGuideUnit
{
    FName Id;
    const FUnitDefinition* Definition;
};

void AddCodex(UWidgetTree& Tree, UScrollBox& List, const FText& Heading, const TArray<FGuideUnit>& Units, bool bShowCost)
{
    auto* Title = UProjectUITheme::Label(Tree, Heading, 25, UProjectUITheme::Gold, true);
    List.AddChild(Title);
    if (Units.IsEmpty())
    {
        List.AddChild(UProjectUITheme::Label(Tree, LOCTEXT("EmptyCodex", "등록된 기물이 없습니다."), 18, UProjectUITheme::Muted));
        return;
    }

    auto* Grid = Tree.ConstructWidget<UUniformGridPanel>();
    Grid->SetSlotPadding(FMargin(0.f, 10.f, 12.f, 12.f));
    List.AddChild(Grid);
    for (int32 Index = 0; Index < Units.Num(); ++Index)
    {
        const FGuideUnit& Unit = Units[Index];
        const FUnitDefinition& Definition = *Unit.Definition;
        const FText Name = Definition.DisplayName.IsEmpty() ? FText::FromName(Unit.Id) : Definition.DisplayName;
        auto* Card = Tree.ConstructWidget<UVerticalBox>();
        UWidget* Portrait;
        if (UTexture2D* Texture = Definition.Portrait)
        {
            auto* Image = Tree.ConstructWidget<UImage>();
            Image->SetBrushFromTexture(Texture);
            auto* Scale = Tree.ConstructWidget<UScaleBox>();
            Scale->SetStretch(EStretch::ScaleToFit);
            Scale->SetContent(Image);
            Portrait = Scale;
        }
        else
        {
            auto* Abbreviation = UProjectUITheme::Label(Tree, FText::FromString(Name.ToString().Left(2)), 26,
                bShowCost ? UProjectUITheme::CostColor(Definition.Cost) : UProjectUITheme::Muted, true);
            Abbreviation->SetJustification(ETextJustify::Center);
            auto* Placeholder = Tree.ConstructWidget<UBorder>();
            Placeholder->SetBrushColor(UProjectUITheme::Ink);
            Placeholder->SetVerticalAlignment(VAlign_Center);
            Placeholder->SetContent(Abbreviation);
            Portrait = Placeholder;
        }
        Card->AddChildToVerticalBox(Sized(Tree, *Portrait, 96.f, 82.f));
        auto* Label = UProjectUITheme::Label(Tree, Name, 17, UProjectUITheme::Text, true);
        Label->SetJustification(ETextJustify::Center);
        Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Card->AddChildToVerticalBox(Label)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
        if (bShowCost)
        {
            auto* Cost = UProjectUITheme::Label(Tree, FText::Format(LOCTEXT("Cost", "{0}코스트"), Definition.Cost), 14,
                UProjectUITheme::CostColor(Definition.Cost));
            Cost->SetJustification(ETextJustify::Center);
            Card->AddChildToVerticalBox(Cost);
        }
        auto* Frame = UProjectUITheme::Frame(Tree, Sized(Tree, *Card, 138.f, 0.f), FMargin(7.f));
        Frame->SetToolTipText(Name);
        Grid->AddChildToUniformGrid(Frame, Index / CodexColumns, Index % CodexColumns);
    }
}
}

void UProjectGameGuide::Configure(UProjectUITheme& InTheme, FSimpleDelegate InClose)
{
    Theme = &InTheme;
    Close = MoveTemp(InClose);
    SetIsFocusable(true);
}

TSharedRef<SWidget> UProjectGameGuide::RebuildWidget()
{
    if (!WidgetTree || WidgetTree->RootWidget || !Theme) return Super::RebuildWidget();
    auto& Tree = *WidgetTree;
    const auto AddButton = [this](const FText& Label, TFunction<void()> Action)
    {
        auto* Button = CreateWidget<UBasicButton>(this);
        Button->SetTheme(*Theme);
        Button->SetLabel(Label);
        Button->Action = MoveTemp(Action);
        return Button;
    };

    auto* Overlay = Tree.ConstructWidget<UOverlay>();
    Tree.RootWidget = Overlay;
    auto* Shade = Tree.ConstructWidget<UBorder>();
    Shade->SetBrushColor(FLinearColor(0.004f, 0.008f, 0.014f, 0.82f));
    auto* ShadeSlot = Overlay->AddChildToOverlay(Shade);
    ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
    ShadeSlot->SetVerticalAlignment(VAlign_Fill);
    auto* Layout = Tree.ConstructWidget<UVerticalBox>();
    auto* Frame = UProjectUITheme::Frame(Tree, Sized(Tree, *Layout, 1320.f, 780.f), FMargin(24.f));
    auto* PanelSlot = Overlay->AddChildToOverlay(Frame);
    PanelSlot->SetHorizontalAlignment(HAlign_Center);
    PanelSlot->SetVerticalAlignment(VAlign_Center);

    auto* Header = Tree.ConstructWidget<UOverlay>();
    auto* Heading = UProjectUITheme::Label(Tree, LOCTEXT("GuideHeading", "게임 가이드"), 31, UProjectUITheme::Gold, true);
    Header->AddChildToOverlay(Heading)->SetHorizontalAlignment(HAlign_Center);
    auto* CloseIcon = AddButton(FText::FromString(TEXT("×")), [this] { Close.ExecuteIfBound(); });
    CloseIcon->SetToolTipText(LOCTEXT("Close", "닫기"));
    Header->AddChildToOverlay(Sized(Tree, *CloseIcon, 48.f, 42.f))->SetHorizontalAlignment(HAlign_Right);
    Layout->AddChildToVerticalBox(Header);

    auto* Body = Tree.ConstructWidget<UHorizontalBox>();
    auto* BodySlot = Layout->AddChildToVerticalBox(Body);
    BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    BodySlot->SetPadding(FMargin(0.f, 16.f));

    auto* Left = Tree.ConstructWidget<UVerticalBox>();
    auto* Rules = Tree.ConstructWidget<UScrollBox>();
    Rules->AddChild(Left);
    Body->AddChildToHorizontalBox(Sized(Tree, *UProjectUITheme::Frame(Tree, Rules), 455.f, 0.f))
        ->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
    Left->AddChildToVerticalBox(UProjectUITheme::Label(Tree, LOCTEXT("Rules", "게임 규칙"), 25, UProjectUITheme::Gold, true));
    AddRule(Tree, *Left, LOCTEXT("Shop", "모집과 합성"),
        LOCTEXT("ShopBody", "파티 모집 카드를 클릭하면 모집한 기물이 대기석에 들어갑니다. 같은 1성 기물 3개는 2성으로 합쳐집니다. 모집 목록 새로고침은 2골드입니다."));
    AddRule(Tree, *Left, LOCTEXT("Deploy", "배치와 전투"),
        LOCTEXT("DeployBody", "대기석 기물을 아군 타일로 끌어 놓으세요. 배치 인원을 확인하고 전투 시작을 누르면 기물들이 자동으로 싸웁니다."));
    AddRule(Tree, *Left, LOCTEXT("Equip", "아이템과 방출"),
        LOCTEXT("EquipBody", "준비 중 왼쪽 보관함의 아이템을 배치된 아군에게 끌어 놓으세요. 기물은 하단 방출 영역에 끌어 놓아 방출할 수 있습니다."));
    AddRule(Tree, *Left, LOCTEXT("Reward", "보상과 승리"),
        LOCTEXT("RewardBody", "승리 후 보상 카드가 나오면 하나를 고르세요. 마지막 5라운드를 클리어하면 승리합니다."));

    auto* RoundHeading = UProjectUITheme::Label(Tree, LOCTEXT("RoundGuide", "라운드 안내"), 25, UProjectUITheme::Gold, true);
    Left->AddChildToVerticalBox(RoundHeading)->SetPadding(FMargin(0.f, 20.f, 0.f, 8.f));
    auto* Tabs = Tree.ConstructWidget<UHorizontalBox>();
    Left->AddChildToVerticalBox(Tabs);
    RoundDetails = UProjectUITheme::Label(Tree, {}, 18);
    RoundDetails->SetAutoWrapText(true);
    Left->AddChildToVerticalBox(RoundDetails)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

    const auto* Rounds = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Rounds.DT_Rounds"));
    TSet<FName> EnemyIds;
    for (int32 Round = 1; Round <= RoundCount; ++Round)
    {
        const FString Key = FString::Printf(TEXT("R%d"), Round);
        const auto* Row = Rounds ? Rounds->FindRow<FAutoBattleRoundDefinition>(FName(*Key), TEXT("Title guide"), false) : nullptr;
        if (Row)
        {
            for (const FRoundEnemySpawn& Enemy : Row->Enemies) EnemyIds.Add(Enemy.UnitRow);
        }
        RoundDescriptions.Add(Row
            ? FText::Format(LOCTEXT("RoundDetails", "출전 한도 {0}명 · 적 {1}명\n제한 시간 {2}초 · 클리어 {3}골드"),
                Row->MaxDeployedUnits, Row->Enemies.Num(), FMath::RoundToInt(Row->CombatDurationSeconds), Row->ClearGold)
            : LOCTEXT("UnavailableRound", "라운드 정보를 불러오지 못했습니다."));
        auto* Tab = AddButton(FText::FromString(Key), [this, Index = Round - 1] { SelectRound(Index); });
        RoundButtons.Add(Tab);
        Tabs->AddChildToHorizontalBox(Sized(Tree, *Tab, 64.f, 42.f))->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
    }
    SelectRound(0);

    auto* Codex = Tree.ConstructWidget<UScrollBox>();
    Body->AddChildToHorizontalBox(UProjectUITheme::Frame(Tree, Codex))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    TArray<FGuideUnit> Allies, Enemies;
    if (const auto* Units = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units")))
    {
        for (const FName Id : Units->GetRowNames())
        {
            const auto* Definition = Units->FindRow<FUnitDefinition>(Id, TEXT("Title codex"), false);
            if (!Definition) continue;
            if (!Definition->bExcludeFromShop) Allies.Add({Id, Definition});
            if (EnemyIds.Contains(Id)) Enemies.Add({Id, Definition});
        }
    }
    Allies.Sort([](const FGuideUnit& A, const FGuideUnit& B)
    {
        if (A.Definition->Cost != B.Definition->Cost) return A.Definition->Cost < B.Definition->Cost;
        return A.Id.LexicalLess(B.Id);
    });
    Enemies.Sort([](const FGuideUnit& A, const FGuideUnit& B) { return A.Id.LexicalLess(B.Id); });
    AddCodex(Tree, *Codex, LOCTEXT("Units", "유닛 도감"), Allies, true);
    AddCodex(Tree, *Codex, LOCTEXT("Enemies", "몬스터 도감"), Enemies, false);

    auto* CloseButton = AddButton(LOCTEXT("Close", "닫기"), [this] { Close.ExecuteIfBound(); });
    Layout->AddChildToVerticalBox(Sized(Tree, *CloseButton, 200.f, 48.f))->SetHorizontalAlignment(HAlign_Center);
    return Super::RebuildWidget();
}

void UProjectGameGuide::SelectRound(int32 Index)
{
    if (!RoundDescriptions.IsValidIndex(Index)) return;
    RoundDetails->SetText(RoundDescriptions[Index]);
    for (int32 Tab = 0; Tab < RoundButtons.Num(); ++Tab)
        RoundButtons[Tab]->SetRenderOpacity(Tab == Index ? 1.f : 0.60f);
}

FReply UProjectGameGuide::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() != EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry, Event);
    if (!Event.IsRepeat()) Close.ExecuteIfBound();
    return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
