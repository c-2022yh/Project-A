#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "BattleHUDStyle.generated.h"

class UTexture2D;

// Data Asset을 만들고 컨트롤러의 Battle HUD Style에 지정하면 재빌드 없이 외형을 조절한다.
UCLASS(BlueprintType)
class PROJECT_A_API UBattleHUDStyle : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D ReferenceSize = FVector2D(1920, 1080);
    // 기존 WBP_BattleHUD의 왼쪽 위 준비 시간/전투 시작 버튼 아래에 둔다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventoryPosition = FVector2D(24, 440);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventorySize = FVector2D(100, 340);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterSize = FVector2D(350, 530);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterMargin = FVector2D(24, 90);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="켜면 상점이 실제 화면 좌우를 채운다. 해제하면 Shop Size X를 사용한다.")) bool bShopFillScreenWidth = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="화면 전체 너비 모드에서 상점 좌우 여백.")) float ShopSideMargin = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="상점 크기. 전체 너비 모드에서는 Y(높이)만 사용한다.")) FVector2D ShopSize = FVector2D(1920, 240);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="실제 화면 아래쪽과의 간격. 0이면 하단에 붙는다.")) float ShopBottomMargin = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ToolTip="상점 왼쪽 위를 기준으로 한 리롤 버튼 위치.")) FVector2D ShopRerollPosition = FVector2D(16, 58);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopRerollSize = FVector2D(172, 64);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopLockPosition = FVector2D(16, 134);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop") FVector2D ShopLockSize = FVector2D(172, 48);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout|Shop", meta=(ClampMin="0", ToolTip="유닛 카드가 시작되는 X 위치. 왼쪽 버튼 자리만큼 확보한다. 보상 카드는 전체 너비를 쓴다.")) float ShopCardsLeft = 204.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InfoSize = FVector2D(340, 520);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") float TooltipWidth = 350.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FSlateFontInfo Font;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Background = FLinearColor(0.018f, 0.026f, 0.048f, 0.97f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Card = FLinearColor(0.08f, 0.105f, 0.16f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Outline = FLinearColor(0.38f, 0.44f, 0.56f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Accent = FLinearColor(1.f, 0.78f, 0.25f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Hover = FLinearColor(0.15f, 0.78f, 1.f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Physical = FLinearColor(1.f, 0.43f, 0.08f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor Magical = FLinearColor(0.08f, 0.58f, 1.f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") FLinearColor TrueDamage = FLinearColor(1.f, 0.96f, 0.8f, 1.f);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultUnitPortrait = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultItemIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style") TObjectPtr<UTexture2D> DefaultSkillIcon = nullptr;
};
