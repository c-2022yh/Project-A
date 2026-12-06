#pragma once

#include "UnitSkill.h"
#include "BishopVictoryBlessingSkill.generated.h"

// 5코스트 비숍: 시전 완료 시 살아 있는 보드 아군 전체에 같은 ID의 공격 버프를 부여한다.
UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API UBishopVictoryBlessingSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Blessing", meta=(ClampMin="0"))
    float AttackDamageBonus = 0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Blessing", meta=(ClampMin="0"))
    float AbilityPowerBonus = 0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Blessing", meta=(ClampMin="0"))
    float AttackSpeedBonus = 0.4f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Blessing", meta=(ClampMin="0", Units="s"))
    float DurationSeconds = 5.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Cast", meta=(ClampMin="0.01", Units="s"))
    float CastSeconds = 0.35f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Cast")
    TObjectPtr<UAnimMontage> CastMontage = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bishop|Cast")
    bool bUseAnimNotify = false;

    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual void Execute_Implementation(ABattleUnitBase* Target, int32 ActionId) override;

    // 피해/능력치는 C++에서 처리하고, BP는 대상별 연출만 추가한다.
    UFUNCTION(BlueprintImplementableEvent, Category="Bishop|Presentation")
    void OnBlessingApplied(ABattleUnitBase* Target, float Duration);
};
