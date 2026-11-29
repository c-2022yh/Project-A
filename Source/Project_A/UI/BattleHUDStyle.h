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
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventoryPosition = FVector2D(24, 180);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D InventorySize = FVector2D(100, 580);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterSize = FVector2D(350, 530);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D MeterMargin = FVector2D(24, 90);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FVector2D ShopSize = FVector2D(1450, 240);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") float ShopBottomMargin = 20.f;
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
