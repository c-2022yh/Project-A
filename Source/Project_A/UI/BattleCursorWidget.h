#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "BattleCursorWidget.generated.h"

class UTexture2D;

// 뷰포트 소프트웨어 커서. 입력 판정은 엔진 커서 위치를 그대로 사용한다.
UCLASS()
class PROJECT_A_API UBattleCursorWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UTexture2D* Texture, FVector2D InSize, FVector2D InHotspot);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) FSlateBrush CursorBrush;
    FVector2D CursorSize = FVector2D(48,48);
    FVector2D CursorHotspot = FVector2D::ZeroVector;
};
