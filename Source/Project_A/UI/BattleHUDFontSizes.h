#pragma once
#include "CoreMinimal.h"
#include "BattleHUDFontSizes.generated.h"

// 수치는 Reference Size 기준 폰트 크기다. 화면에서는 HUD 배율을 적용한다.

// 유닛 기본 정보
USTRUCT(BlueprintType)
struct FBattleUnitInfoFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Name = 22.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Stars = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float BarLabel = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float BarValue = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Metadata = 13.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float StatLabel = 13.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float StatValue = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SkillName = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SkillType = 12.f;
};

// 설명 카드
USTRUCT(BlueprintType)
struct FBattleDescriptionFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Title = 17.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Body = 15.f;
};

// 아이템 보관함
USTRUCT(BlueprintType)
struct FBattleInventoryFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Heading = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Body = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Count = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float StartButton = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SettingsButton = 15.f;
};

// 피해량 패널
USTRUCT(BlueprintType)
struct FBattleDamageFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Round = 28.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Deployment = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Heading = 25.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Legend = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float UnitName = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float DamageValue = 17.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Empty = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float TotalLabel = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float TotalValue = 23.f;
};

// 상점 및 보상
USTRUCT(BlueprintType)
struct FBattleShopFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Heading = 24.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Gold = 22.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Button = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float CardTitle = 19.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float CardBody = 17.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Empty = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Footer = 15.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SaleHeading = 32.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SalePrice = 21.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SaleBody = 17.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float SaleDenied = 19.f;
};

// 호버 툴팁
USTRUCT(BlueprintType)
struct FBattleTooltipFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Title = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Body = 16.f;
};

// 사운드 설정 창
USTRUCT(BlueprintType)
struct FBattleAudioFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Title = 26.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Close = 25.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Label = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Value = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Button = 17.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Hint = 15.f;
};

// 라운드 결과
USTRUCT(BlueprintType)
struct FBattleResultFontSizes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Title = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Button = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="8",ClampMax="48",UIMin="8",UIMax="32")) float Body = 19.f;
};

