#include "HeroEvolutionChoiceWidget.h"
#include "ProjectUITheme.h"
#include "BasicButton.h"
#include "BattleUIData.h"
#include "BattleHUDRichText.h"
#include "../BattleUnitBase.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "../Skills/UnitSkill.h"
#include "../UnitTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Engine/World.h"

TSharedRef<SWidget> UHeroEvolutionChoiceWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget = Canvas;
        auto* Shade = WidgetTree->ConstructWidget<UBorder>(); Shade->SetBrushColor(FLinearColor(0,0,0,.7f));
        auto* Background = Canvas->AddChildToCanvas(Shade); Background->SetAnchors(FAnchors(0,0,1,1)); Background->SetOffsets(FMargin(0));
        Theme = NewObject<UProjectUITheme>(this); Theme->Initialize();
        auto* Main = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Title = UProjectUITheme::Label(*WidgetTree, FText::FromString(TEXT("용사의 최종 진화를 선택하세요")), 28, UProjectUITheme::Gold, true);
        Title->SetJustification(ETextJustify::Center); Main->AddChildToVerticalBox(Title)->SetPadding(FMargin(0,0,0,12));
        auto* Hint = UProjectUITheme::Label(*WidgetTree, FText::FromString(TEXT("이 선택은 이번 모험 동안 유지됩니다. 선택 후 보상을 받을 수 있습니다.")), 16, UProjectUITheme::Muted);
        Hint->SetJustification(ETextJustify::Center); Main->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0,0,0,20));
        auto* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(); Main->AddChildToVerticalBox(Cards);
        const auto Options = Source.IsValid() ? Source->GetEvolutionOptions() : TArray<FDataTableRowHandle>();
        for (int32 I=0; I<Options.Num(); ++I)
        {
            const auto* Row = Options[I].GetRow<FUnitDefinition>(TEXT("Evolution choice")); if (!Row) continue;
            auto* Button = CreateWidget<UBasicButton>(this); Button->SetTheme(*Theme);
            Button->Action = [this,I] { if (!bCommitted && Choose) { bCommitted=true; if (!Choose(I)) bCommitted=false; } };
            auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
            if (Row->Portrait)
            {
                auto* Image = WidgetTree->ConstructWidget<UImage>(); Image->SetBrushFromTexture(Row->Portrait);
                auto* ImageSize = WidgetTree->ConstructWidget<USizeBox>(); ImageSize->SetWidthOverride(96); ImageSize->SetHeightOverride(96); ImageSize->SetContent(Image);
                auto* ImageSlot = Content->AddChildToVerticalBox(ImageSize); ImageSlot->SetHorizontalAlignment(HAlign_Center); ImageSlot->SetPadding(FMargin(0,0,0,16));
            }
            const FText Name = Row->DisplayName.IsEmpty() ? FText::FromName(Options[I].RowName) : Row->DisplayName;
            auto* Label = UProjectUITheme::Label(*WidgetTree, Name, 27, UProjectUITheme::Gold, true);
            Label->SetJustification(ETextJustify::Center); Content->AddChildToVerticalBox(Label)->SetPadding(FMargin(0,0,0,16));
            const FString Stats = FString::Printf(TEXT("2성 · 체력 %.0f\n공격력 %.0f · 주문력 %.0f"), Row->BaseStats.MaxHealth * 1.8f, Row->BaseStats.AttackDamage * 1.8f, Row->BaseStats.AbilityPower);
            auto* StatsLabel = UProjectUITheme::Label(*WidgetTree, FText::FromString(Stats), 16, UProjectUITheme::Muted);
            StatsLabel->SetJustification(ETextJustify::Center); Content->AddChildToVerticalBox(StatsLabel)->SetPadding(FMargin(0,0,0,12));
            auto* Skills = WidgetTree->ConstructWidget<UVerticalBox>();
            // 후보의 실제 2성 수치로 기존 툴팁 포맷을 해석한다. 미리보기는 로스터에 등록하지 않는다.
            FActorSpawnParameters Params; Params.ObjectFlags |= RF_Transient;
            auto* Preview = GetWorld()->SpawnActor<ABattleUnitBase>(ABattleUnitBase::StaticClass(), FVector(0,0,-100000), FRotator::ZeroRotator, Params);
            FString Error;
            if (Preview && Preview->InitializeUnit(Options[I], EBattleTeam::Player, 2, Error))
            {
                Preview->SetActorHiddenInGame(true); Preview->SetActorEnableCollision(false); Preview->SetActorTickEnabled(false);
                for (const auto* Skill : Preview->GetEquippedSkills())
                {
                    FString Plain;
                    for (const auto& Run : BattleHUDRichText::Parse(BattleUIData::SkillText(Preview, Skill))) Plain += Run.Text;
                    auto* Body = UProjectUITheme::Label(*WidgetTree, FText::FromString(BattleUIData::SkillName(Skill)+TEXT("\n")+Plain), 16);
                    Body->SetWrapTextAt(330.f); Skills->AddChildToVerticalBox(Body)->SetPadding(FMargin(0,0,0,12));
                }
            }
            if (Preview) Preview->Destroy();
            auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(); Scroll->AddChild(Skills);
            auto* SkillSize = WidgetTree->ConstructWidget<USizeBox>(); SkillSize->SetHeightOverride(280); SkillSize->SetContent(Scroll);
            Content->AddChildToVerticalBox(SkillSize);
            auto* Select = UProjectUITheme::Label(*WidgetTree, FText::FromString(TEXT("이 형태로 진화")), 18, UProjectUITheme::Gold, true);
            Select->SetJustification(ETextJustify::Center); Content->AddChildToVerticalBox(Select)->SetPadding(FMargin(0,16,0,0));
            Button->SetBody(Content);
            auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(400); Size->SetMinDesiredHeight(400); Size->SetContent(Button);
            Cards->AddChildToHorizontalBox(Size)->SetPadding(FMargin(10,0));
        }
        UProjectUITheme::Pin(*Canvas, *UProjectUITheme::Frame(*WidgetTree, Main, FMargin(24)), FVector2D(.5,.5), FVector2D(.5,.5), FVector2D::ZeroVector);
    }
    return Super::RebuildWidget();
}
FReply UHeroEvolutionChoiceWidget::NativeOnKeyDown(const FGeometry& G, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape) return FReply::Handled();
    return Super::NativeOnKeyDown(G, Event);
}
