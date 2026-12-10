#include "BattleNoticeWidget.h"
#include "BattleHUDDraw.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"

UBattleNoticeWidget::UBattleNoticeWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetIsFocusable(false);
    SetVisibility(ESlateVisibility::HitTestInvisible);
}
TSharedRef<SWidget> UBattleNoticeWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
    if (!WidgetTree->RootWidget)
        WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Super::RebuildWidget();
}
void UBattleNoticeWidget::ShowNotice(const FString& Text)
{
    Message = Text;
    // 같은 안내도 시간을 갱신한다. 이전 안내의 만료가 새 안내를 지우지 않도록 단일 시간만 관리한다.
    RemainingSeconds = Message.IsEmpty() ? 0.f : FMath::Max(.1f, Style ? Style->NoticeDuration : 3.f);
    InvalidateLayoutAndVolatility();
}
void UBattleNoticeWidget::AdvanceNotice(float DeltaTime)
{
    if (RemainingSeconds <= 0.f) return;
    RemainingSeconds = FMath::Max(0.f, RemainingSeconds - DeltaTime);
    if (RemainingSeconds <= 0.f) Message.Reset();
    InvalidateLayoutAndVolatility();
}
void UBattleNoticeWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    AdvanceNotice(DeltaTime);
}
int32 UBattleNoticeWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& Culling, FSlateWindowElementList& Elements, int32 Layer,
    const FWidgetStyle& WidgetStyle, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, Culling, Elements, Layer, WidgetStyle, bEnabled);
    if (!Style || Message.IsEmpty() || RemainingSeconds <= 0.f) return Layer;
    using namespace BattleHUDDraw;
    const FVector2D Size = Geometry.GetLocalSize();
    const FVector2D Reference = Style->ReferenceSize.ComponentMax(FVector2D(640, 480));
    const float Scale = FMath::Max(.1f, static_cast<float>(FMath::Min(Size.X / Reference.X, Size.Y / Reference.Y)));
    const FVector2D View = Size / Scale;
    const float Width = FMath::Max(100.f, FMath::Min(Style->NoticeWidth, static_cast<float>(View.X - 32.f)));
    const float FontSize = FMath::Clamp(Style->NoticeFontSize, 12.f, 48.f);
    const auto Lines = Wrap(Message, (Width - 40.f) * Scale, Font(*Style, FontSize * Scale));
    const float Height = 28.f + Lines.Num() * (FontSize + 8.f);
    const float X = (View.X - Width) * .5f;
    const float Y = FMath::Clamp(static_cast<float>(View.Y * Style->NoticeScreenY - Height * .5f), 8.f,
        FMath::Max(8.f, static_cast<float>(View.Y - Height - 8.f)));
    const float Fade = Style->NoticeFadeSeconds > 0.f
        ? FMath::Clamp(RemainingSeconds / Style->NoticeFadeSeconds, 0.f, 1.f) : 1.f;
    FPainter Painter{Geometry, Elements, Layer, Scale, *Style};
    Painter.Box(PanelRect(X, Y, Width, Height), Style->Background.CopyWithNewOpacity(Style->Background.A * Fade),
        10.f, Style->Accent.CopyWithNewOpacity(Style->Accent.A * Fade));
    float TextY = Y + 14.f;
    for (const FString& Line : Lines)
    {
        const FVector2D Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Line, Font(*Style, FontSize * Scale));
        Painter.Text(Line, X + (Width - Extent.X / Scale) * .5f, TextY, FontSize, FLinearColor(1, 1, 1, Fade));
        TextY += FontSize + 8.f;
    }
    return Painter.Layer;
}
