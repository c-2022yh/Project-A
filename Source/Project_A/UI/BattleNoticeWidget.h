#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleNoticeWidget.generated.h"

class UBattleHUDStyle;

// 기존 패널과 독립된 안내 전용 레이어. 입력을 가로채지 않고 최신 안내 하나만 표시한다.
UCLASS()
class PROJECT_A_API UBattleNoticeWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UBattleNoticeWidget(const FObjectInitializer& Initializer);
    UPROPERTY(Transient) TObjectPtr<UBattleHUDStyle> Style;
    void ShowNotice(const FString& Text);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&,
        int32, const FWidgetStyle&, bool) const override;
private:
    friend class FBattleNoticeTest;
    FString Message;
    float RemainingSeconds = 0.f;
    void AdvanceNotice(float DeltaTime);
};
