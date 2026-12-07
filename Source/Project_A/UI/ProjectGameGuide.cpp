#include "ProjectGameGuide.h"
#include "UnitPreviewInfo.h"

#include "BasicButton.h"
#include "ProjectUITheme.h"
#include "../UnitTypes.h"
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
constexpr int32 CodexColumns = 4;
const FName HeroIds[] = {TEXT("ApprenticeHero"), TEXT("Hero"), TEXT("BlackKnight"), TEXT("SpellBlade")};

bool IsHero(FName Id)
{
    for (const FName Hero : HeroIds) if (Hero == Id) return true;
    return false;
}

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
    Text->SetWrapTextAt(268.f);
    Column.AddChildToVerticalBox(Text);
}

struct FGuideUnit
{
    FName Id;
    const FUnitDefinition* Definition;
};

void AddCodex(UWidgetTree& Tree, UUserWidget& Owner, UProjectUITheme& Theme, UScrollBox& List,
    const FText& Heading, const TArray<FGuideUnit>& Units, bool bShowCost, const TFunction<void(FName)>& Select)
{
    auto* Title = UProjectUITheme::Label(Tree, Heading, 25, UProjectUITheme::Gold, true);
    List.AddChild(Title);
    if (Units.IsEmpty())
    {
        List.AddChild(UProjectUITheme::Label(Tree, LOCTEXT("EmptyCodex", "등록된 기물이 없습니다."), 18, UProjectUITheme::Muted));
        return;
    }

    auto* Grid = Tree.ConstructWidget<UUniformGridPanel>();
    Grid->SetSlotPadding(FMargin(0.f, 10.f, 8.f, 12.f));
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
                bShowCost ? UProjectUITheme::CostColor(Definition.Cost) : UProjectUITheme::Gold, true);
            Abbreviation->SetJustification(ETextJustify::Center);
            auto* Placeholder = Tree.ConstructWidget<UBorder>();
            Placeholder->SetBrushColor(UProjectUITheme::Ink);
            Placeholder->SetVerticalAlignment(VAlign_Center);
            Placeholder->SetContent(Abbreviation);
            Portrait = Placeholder;
        }
        Card->AddChildToVerticalBox(Sized(Tree, *Portrait, 96.f, 96.f))->SetHorizontalAlignment(HAlign_Center);
        auto* Label = UProjectUITheme::Label(Tree, Name, 15, UProjectUITheme::Text, true);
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
        auto* Button = CreateWidget<UBasicButton>(&Owner);
        Button->SetTheme(Theme);
        Button->SetBody(Sized(Tree, *Card, 96.f, 0.f));
        Button->HoverAction = [Select, Id = Unit.Id] { Select(Id); };
        Button->Action = Button->HoverAction;
        Grid->AddChildToUniformGrid(Button, Index / CodexColumns, Index % CodexColumns);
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
    auto* Fit = Tree.ConstructWidget<UScaleBox>();
    Fit->SetStretch(EStretch::ScaleToFit);
    Fit->SetStretchDirection(EStretchDirection::DownOnly);
    Fit->SetContent(Frame);
    auto* PanelSlot = Overlay->AddChildToOverlay(Fit);
    PanelSlot->SetHorizontalAlignment(HAlign_Fill);
    PanelSlot->SetVerticalAlignment(VAlign_Fill);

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
    Body->AddChildToHorizontalBox(Sized(Tree, *UProjectUITheme::Frame(Tree, Rules), 320.f, 0.f))
        ->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
    auto* Concept = UProjectUITheme::Label(Tree, LOCTEXT("Concept", "당신은 용사가 되어 파티원을 모집하고, 몰려오는 적들을 토벌해야 합니다."), 20, UProjectUITheme::Gold, true);
    Concept->SetWrapTextAt(268.f);
    Left->AddChildToVerticalBox(Concept)->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
    Left->AddChildToVerticalBox(UProjectUITheme::Label(Tree, LOCTEXT("Rules", "게임 규칙"), 25, UProjectUITheme::Gold, true));
    AddRule(Tree, *Left, LOCTEXT("Shop", "모집과 합성"),
        LOCTEXT("ShopBody", "파티 모집 카드를 클릭하면 모집한 기물이 대기석에 들어갑니다. 같은 1성 기물 3개는 2성으로 합쳐집니다. 모집 목록 새로고침은 2골드입니다."));
    AddRule(Tree, *Left, LOCTEXT("Deploy", "배치와 전투"),
        LOCTEXT("DeployBody", "대기석 기물을 아군 타일로 끌어 놓으세요. 배치 인원을 확인하고 전투 시작을 누르면 기물들이 자동으로 싸웁니다."));
    AddRule(Tree, *Left, LOCTEXT("Equip", "아이템과 방출"),
        LOCTEXT("EquipBody", "준비 중 왼쪽 보관함의 아이템을 배치된 아군에게 끌어 놓으세요. 유닛을 대기석으로 옮기면 장착한 아이템이 회수되어 보관함으로 돌아갑니다. 기물은 하단 방출 영역에 끌어 놓아 방출할 수 있습니다."));
    AddRule(Tree, *Left, LOCTEXT("Reward", "보상과 승리"),
        LOCTEXT("RewardBody", "승리 후 보상 카드가 나오면 하나를 고르세요. 마지막 5라운드를 클리어하면 승리합니다."));

    auto* Codex = Tree.ConstructWidget<UScrollBox>();
    Body->AddChildToHorizontalBox(Sized(Tree, *UProjectUITheme::Frame(Tree, Codex, FMargin(12.f)), 560.f, 0.f))
        ->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
    Units = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units"));
    TArray<FGuideUnit> Heroes, Allies;
    if (Units)
    {
        for (const FName Id : HeroIds)
            if (const auto* Definition = Units->FindRow<FUnitDefinition>(Id, TEXT("Guide heroes"), false))
                Heroes.Add({Id, Definition});
        for (const FName Id : Units->GetRowNames())
        {
            const auto* Definition = Units->FindRow<FUnitDefinition>(Id, TEXT("Guide party"), false);
            if (Definition && !Definition->bExcludeFromShop && !IsHero(Id)) Allies.Add({Id, Definition});
        }
    }
    Allies.Sort([](const FGuideUnit& A, const FGuideUnit& B)
    {
        if (A.Definition->Cost != B.Definition->Cost) return A.Definition->Cost < B.Definition->Cost;
        return A.Id.LexicalLess(B.Id);
    });
    const TFunction<void(FName)> Select = [this](FName Id) { SelectUnit(Id); };
    AddCodex(Tree, *this, *Theme, *Codex, LOCTEXT("Heroes", "용사"), Heroes, false, Select);
    auto* Evolution = UProjectUITheme::Label(Tree, LOCTEXT("Evolution", "견습용사 → 용사 → 흑기사 / 룬 검사"), 16, UProjectUITheme::Gold);
    Evolution->SetAutoWrapText(true);
    Codex->AddChild(Evolution);
    AddCodex(Tree, *this, *Theme, *Codex, LOCTEXT("Party", "파티원 목록"), Allies, true, Select);

    auto* DetailPanel = Tree.ConstructWidget<UVerticalBox>();
    Body->AddChildToHorizontalBox(UProjectUITheme::Frame(Tree, DetailPanel, FMargin(12.f)))
        ->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    DetailPanel->AddChildToVerticalBox(UProjectUITheme::Label(Tree, LOCTEXT("UnitDetails", "유닛 정보"), 25, UProjectUITheme::Gold, true));
    auto* StarTabs = Tree.ConstructWidget<UHorizontalBox>();
    DetailPanel->AddChildToVerticalBox(StarTabs)->SetPadding(FMargin(0.f, 10.f));
    for (int32 Stars = 1; Stars <= 2; ++Stars)
    {
        auto* Button = AddButton(FText::Format(LOCTEXT("Stars", "{0}성"), Stars), [this, Stars] { SelectStars(Stars); });
        StarButtons.Add(Button);
        StarTabs->AddChildToHorizontalBox(Sized(Tree, *Button, 80.f, 38.f))->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
    }
    UnitInfo = CreateWidget<UUnitPreviewInfo>(this);
    DetailPanel->AddChildToVerticalBox(UnitInfo)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    if (!Heroes.IsEmpty()) SelectUnit(Heroes[0].Id);
    else if (!Allies.IsEmpty()) SelectUnit(Allies[0].Id);

    auto* CloseButton = AddButton(LOCTEXT("Close", "닫기"), [this] { Close.ExecuteIfBound(); });
    Layout->AddChildToVerticalBox(Sized(Tree, *CloseButton, 200.f, 48.f))->SetHorizontalAlignment(HAlign_Center);
    return Super::RebuildWidget();
}

void UProjectGameGuide::SelectUnit(FName Id)
{
    if (SelectedUnit == Id) return;
    SelectedUnit = Id;
    // 실제 시작 용사와 진화 형태는 모두 2성이며, 파티원 성급 선택은 별도로 유지한다.
    SelectedStars = IsHero(Id) ? 2 : PartyStars;
    RefreshDetails();
}

void UProjectGameGuide::SelectStars(int32 Stars)
{
    if (IsHero(SelectedUnit) || Stars < 1 || Stars > 2 || SelectedStars == Stars) return;
    PartyStars = SelectedStars = Stars;
    RefreshDetails();
}

void UProjectGameGuide::RefreshDetails()
{
    if (!UnitInfo || !Units) return;
    for (int32 Index = 0; Index < StarButtons.Num(); ++Index)
    {
        StarButtons[Index]->SetVisibility(IsHero(SelectedUnit) ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        StarButtons[Index]->SetRenderOpacity(SelectedStars == Index + 1 ? 1.f : 0.55f);
    }
    FDataTableRowHandle Row;
    Row.DataTable = Units;
    Row.RowName = SelectedUnit;
    UnitInfo->Configure(Row, SelectedStars);
}

FReply UProjectGameGuide::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() != EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry, Event);
    if (!Event.IsRepeat()) Close.ExecuteIfBound();
    return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
