#pragma once

#include "UnitSkill.h"
#include "SniperPrecisionShotSkill.generated.h"

UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API USniperPrecisionShotSkill : public UUnitPassiveSkill
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot", meta=(ClampMin="1"))
    int32 ShotInterval = 4;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot", meta=(ClampMin="0"))
    float AttackDamageRatio = 2.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot|Projectile", meta=(ToolTip="강화탄 전용 메시. 비우면 기존 평타 메시를 유지한다."))
    TObjectPtr<UStaticMesh> ProjectileMesh = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot|Projectile", meta=(ToolTip="강화탄에만 적용할 발광 머티리얼. 전용 메시를 지정하고 비우면 그 메시의 원래 머티리얼을 사용한다."))
    TObjectPtr<UMaterialInterface> ProjectileMaterial = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot|Projectile", meta=(ToolTip="일반 평타 투사체 Scale에 곱할 강화탄 크기 배율. 기본은 각 축 2배다."))
    FVector ProjectileScaleMultiplier = FVector(2.f);
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot|Projectile", meta=(ToolTip="기존 투사체 메시 회전에 추가할 강화탄 상대 회전."))
    FRotator ProjectileRotationOffset = FRotator::ZeroRotator;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Precision Shot|Projectile", meta=(ToolTip="강화탄 전용 꼬리. 비우면 기존 평타 꼬리를 유지한다."))
    TObjectPtr<UNiagaraSystem> ProjectileTrailSystem = nullptr;

    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual bool ShouldActivate_Implementation(EUnitTrigger Event, const FUnitDamageRequest& Context,
        const FUnitDamageResult& Result) override { return false; }
    virtual void ModifyBasicAttackRelease(float AttackDamage, float CriticalMultiplier, FUnitDamageRequest& Damage) const override;
    virtual void OnBasicAttackReleased() override;
    virtual void ModifyBasicAttackPresentation(const FUnitDamageRequest& Damage, FUnitProjectileVisualDefinition& Visual,
        FSkillPresentationCue& Release, FSkillPresentationCue& Impact) const override;
    virtual bool OverridesBasicAttackSwingSound() const override;
    virtual bool IsBasicAttackPresentationReady() const override;
    virtual void ResetRuntime() override;
    virtual void TickRuntime(float DeltaSeconds) override;
private:
    void RefreshReadyPresentation();
};
