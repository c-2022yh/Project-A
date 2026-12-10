#include "BattleCursorWidget.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

void UBattleCursorWidget::Configure(UTexture2D* Texture,FVector2D InSize,FVector2D InHotspot)
{
    CursorSize=FVector2D(FMath::Clamp(InSize.X,8.,256.),FMath::Clamp(InSize.Y,8.,256.));
    CursorHotspot=FVector2D(FMath::Clamp(InHotspot.X,0.,1.),FMath::Clamp(InHotspot.Y,0.,1.));
    CursorBrush.SetResourceObject(Texture);CursorBrush.ImageSize=CursorSize;
    CursorBrush.DrawAs=ESlateBrushDrawType::Image;
    SetIsFocusable(false);SetVisibility(ESlateVisibility::HitTestInvisible);
}
TSharedRef<SWidget> UBattleCursorWidget::RebuildWidget()
{
    // Slate는 소프트웨어 커서를 중심 정렬하므로 지정한 클릭 기준점으로 보정한다.
    const FVector2D Translation=(FVector2D(.5,.5)-CursorHotspot)*CursorSize;
    return SNew(SBox).WidthOverride(CursorSize.X).HeightOverride(CursorSize.Y)
        .Visibility(EVisibility::HitTestInvisible)
        [SNew(SImage).Image(&CursorBrush).RenderTransform(FSlateRenderTransform(Translation))];
}
