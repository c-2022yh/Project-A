#pragma once
#include "UnitSkill.h"
#include "BasicAttackAPConversionSkill.generated.h"

// 평타 피해식을 AP 계수의 마법 피해로 바꾼다. 모션·투사체·적중 처리는 공통 경로를 사용한다.
UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API UBasicAttackAPConversionSkill : public UUnitPassiveSkill
{
    GENERATED_BODY()
public:
    UBasicAttackAPConversionSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="AP Attack", meta=(ClampMin="0",ToolTip="1성 기본 공격의 주문력 계수. 0.5 = 주문력의 50%. 기존 AD 피해와 고정 피해를 대체한다.")) float OneStarAPRatio = .5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="AP Attack", meta=(ClampMin="0",ToolTip="2성 기본 공격의 주문력 계수. 자동 성급 배율은 추가로 곱하지 않는다.")) float TwoStarAPRatio = .9f;
    UFUNCTION(BlueprintPure, Category="AP Attack") float GetBasicAttackAPRatio() const;
    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual void CustomizeEffectValues(TArray<float>& Values) const override;
    virtual bool ShouldActivate_Implementation(EUnitTrigger Event,const FUnitDamageRequest& Context,const FUnitDamageResult& Result) override { return false; }
    virtual void ModifyBasicAttackRelease(float AttackDamage,float CriticalMultiplier,FUnitDamageRequest& Damage) const override;
};
