#pragma once

#include "CoreMinimal.h"
#include "SkillPresentationTypes.generated.h"

class UNiagaraSystem;
class USoundBase;
class UMaterialInterface;

UENUM(BlueprintType)
enum class ESkillVisualAnchor : uint8 { UnitRoot, Body, MainHand, OffHand, AutoWeapon };

// 타이머가 아니라 실제 게임플레이 상태의 존재 여부로 지속 표시를 정리한다.
UENUM()
enum class ESkillVisualState : uint8 { Modifier, Shield, Periodic, ArmedAttack, CastingUntilImpact, BasicAttackReady };

USTRUCT(BlueprintType)
struct PROJECT_A_API FSkillPresentationCue
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> Effect = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> Sound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) ESkillVisualAnchor Anchor = ESkillVisualAnchor::UnitRoot;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bFollowUnit = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Offset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Scale = FVector::OneVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Volume = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01")) float Pitch = 1.f;
    bool IsConfigured() const { return Effect || Sound; }
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FSkillWeaponGlow
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) ESkillVisualAnchor Anchor = ESkillVisualAnchor::AutoWeapon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName StrengthParameter = TEXT("SkillGlowStrength");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Strength = 0.f;
    // None이면 머티리얼에서 정한 색을 유지한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ColorParameter = NAME_None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor(1.f, 0.65f, 0.1f);
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FSkillStatePresentation
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue Loop;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillWeaponGlow Glow;
    // 몸 메시의 0번 슬롯을 상태가 유지되는 동안 교체한다. 비우면 원래 재질을 유지한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UMaterialInterface> BodyMaterial = nullptr;
    bool IsConfigured() const { return Loop.Effect || Glow.Strength > 0.f || BodyMaterial; }
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitSkillPresentation
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue CastStart;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue Release;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue Impact;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue Applied;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue Healing;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue MoveStart;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue MoveEnd;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue AreaPreview;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillPresentationCue AreaImpact;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FSkillStatePresentation State;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bImpactSoundOncePerAction = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAppliedSoundOncePerAction = true;
};
