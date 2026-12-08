#include "HeroEvolutionChoiceWidget.h"
#include "ProjectUITheme.h"
#include "BasicButton.h"
#include "UnitPreviewInfo.h"
#include "../BattleUnitBase.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"

#define LOCTEXT_NAMESPACE "HeroProfessionChoice"

TSharedRef<SWidget> UHeroEvolutionChoiceWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto& Tree = *WidgetTree;
        auto* Overlay = Tree.ConstructWidget<UOverlay>();
        Tree.RootWidget = Overlay;
        auto* Shade = Tree.ConstructWidget<UBorder>();
        Shade->SetBrushColor(FLinearColor(0, 0, 0, .7f));
        auto* ShadeSlot = Overlay->AddChildToOverlay(Shade);
        ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
        ShadeSlot->SetVerticalAlignment(VAlign_Fill);
        Theme = NewObject<UProjectUITheme>(this);
        Theme->Initialize();
        auto* Main = Tree.ConstructWidget<UVerticalBox>();
        auto* Title = UProjectUITheme::Label(Tree, LOCTEXT("Title", "용사의 전직을 선택하세요"), 28, UProjectUITheme::Gold, true);
        Title->SetJustification(ETextJustify::Center);
        Main->AddChildToVerticalBox(Title)->SetPadding(FMargin(0, 0, 0, 12));
        auto* Hint = UProjectUITheme::Label(Tree, LOCTEXT("ClickHint", "카드를 클릭해 직업과 정보를 선택한 뒤 전직을 확정하세요."), 16, UProjectUITheme::Muted);
        Hint->SetAutoWrapText(true);
        Main->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0, 0, 0, 20));
        const auto Options = Source.IsValid() ? Source->GetEvolutionOptions() : TArray<FDataTableRowHandle>();
        const auto* Hero = Source.IsValid() ? Cast<ABattleUnitBase>(Source->GetOwner()) : nullptr;
        const int32 Stars = Hero ? Hero->StarLevel : 2;
        auto* Body = Tree.ConstructWidget<UHorizontalBox>();
        Main->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Cards = Tree.ConstructWidget<UHorizontalBox>();
        Body->AddChildToHorizontalBox(Cards)->SetPadding(FMargin(0, 0, 20, 0));
        UnitInfo = CreateWidget<UUnitPreviewInfo>(this);
        Body->AddChildToHorizontalBox(UProjectUITheme::Frame(Tree, UnitInfo, FMargin(12)))
            ->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

        ConfirmButton = CreateWidget<UBasicButton>(this);
        ConfirmButton->SetTheme(*Theme);
        ConfirmButton->SetLabel(LOCTEXT("SelectFirst", "전직할 직업을 선택하세요"));
        ConfirmButton->SetIsEnabled(false);
        ConfirmButton->Action = [this]
        {
            if (bCommitted || SelectedIndex == INDEX_NONE || !Choose) return;
            bCommitted = true;
            if (!Choose(SelectedIndex)) bCommitted = false;
        };
        for (int32 Index = 0; Index < Options.Num(); ++Index)
        {
            const auto* Row = Options[Index].GetRow<FUnitDefinition>(TEXT("Profession choice"));
            if (!Row) continue;
            auto* Button = CreateWidget<UBasicButton>(this);
            Button->SetTheme(*Theme);
            const FText Name = Row->DisplayName.IsEmpty() ? FText::FromName(Options[Index].RowName) : Row->DisplayName;
            auto* Content = Tree.ConstructWidget<UVerticalBox>();
            auto* Portrait = Tree.ConstructWidget<USizeBox>();
            Portrait->SetWidthOverride(128);
            Portrait->SetHeightOverride(128);
            if (Row->Portrait)
            {
                auto* Image = Tree.ConstructWidget<UImage>();
                Image->SetBrushFromTexture(Row->Portrait);
                auto* Fit = Tree.ConstructWidget<UScaleBox>();
                Fit->SetStretch(EStretch::ScaleToFit);
                Fit->SetContent(Image);
                Portrait->SetContent(Fit);
            }
            else
            {
                auto* Initial = UProjectUITheme::Label(Tree, FText::FromString(Name.ToString().Left(2)), 32, UProjectUITheme::Gold, true);
                Initial->SetJustification(ETextJustify::Center);
                auto* Background = Tree.ConstructWidget<UBorder>();
                Background->SetBrushColor(UProjectUITheme::Ink);
                Background->SetVerticalAlignment(VAlign_Center);
                Background->SetContent(Initial);
                Portrait->SetContent(Background);
            }
            Content->AddChildToVerticalBox(Portrait)->SetHorizontalAlignment(HAlign_Center);
            auto* Label = UProjectUITheme::Label(Tree, Name, 22, UProjectUITheme::Gold, true);
            Label->SetJustification(ETextJustify::Center);
            Content->AddChildToVerticalBox(Label)->SetPadding(FMargin(0, 12, 0, 4));
            Button->SetBody(Content);
            Button->Action = [this, Index, Name, RowHandle = Options[Index], Stars]
            {
                SelectedIndex = Index;
                UnitInfo->Configure(RowHandle, Stars);
                ConfirmButton->SetLabel(FText::Format(LOCTEXT("Confirm", "{0}로 전직"), Name));
                ConfirmButton->SetIsEnabled(true);
                for (const auto& Candidate : CandidateButtons) Candidate->SetRenderOpacity(.65f);
                if (CandidateButtons.IsValidIndex(Index)) CandidateButtons[Index]->SetRenderOpacity(1.f);
            };
            CandidateButtons.Add(Button);
            auto* CardSlot = Cards->AddChildToHorizontalBox(Button);
            CardSlot->SetVerticalAlignment(VAlign_Top);
            CardSlot->SetPadding(FMargin(0, 0, 10, 0));
        }
        int32 DefaultIndex = INDEX_NONE;
        for (int32 Index = 0; Index < Options.Num(); ++Index)
            if (Options[Index].RowName == TEXT("BlackKnight")) DefaultIndex = Index;
        if (DefaultIndex == INDEX_NONE && !CandidateButtons.IsEmpty()) DefaultIndex = 0;
        if (CandidateButtons.IsValidIndex(DefaultIndex)) CandidateButtons[DefaultIndex]->Action();
        auto* ConfirmSize = Tree.ConstructWidget<USizeBox>();
        ConfirmSize->SetWidthOverride(360);
        ConfirmSize->SetHeightOverride(48);
        ConfirmSize->SetContent(ConfirmButton);
        auto* ConfirmSlot = Main->AddChildToVerticalBox(ConfirmSize);
        ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
        ConfirmSlot->SetPadding(FMargin(0, 18, 0, 0));
        auto* Size = Tree.ConstructWidget<USizeBox>();
        Size->SetWidthOverride(1040);
        Size->SetHeightOverride(700);
        Size->SetContent(Main);
        auto* Fit = Tree.ConstructWidget<UScaleBox>();
        Fit->SetStretch(EStretch::ScaleToFit);
        Fit->SetStretchDirection(EStretchDirection::DownOnly);
        Fit->SetContent(UProjectUITheme::Frame(Tree, Size, FMargin(24)));
        auto* FitSlot = Overlay->AddChildToOverlay(Fit);
        FitSlot->SetHorizontalAlignment(HAlign_Fill);
        FitSlot->SetVerticalAlignment(VAlign_Fill);
    }
    return Super::RebuildWidget();
}

FReply UHeroEvolutionChoiceWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape) return FReply::Handled();
    return Super::NativeOnKeyDown(Geometry, Event);
}

#undef LOCTEXT_NAMESPACE
