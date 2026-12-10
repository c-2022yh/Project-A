#pragma once
#include "UnitSkill.h"
#include "MeleeSplashPassiveSkill.generated.h"
class ABoardTile;

// 적/아군 공용. 평타 대상 양옆의 인접 육각 칸 두 곳만 공격한다.
UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API UMeleeSplashPassiveSkill : public UUnitPassiveSkill
{
    GENERATED_BODY()
public:
    UMeleeSplashPassiveSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Splash", meta=(ClampMin="0",ToolTip="양옆 대상에 주는 물리 피해의 공격력 계수. 0.5 = 공격력의 50%. 치명타는 적용하지 않는다."))
    float SplashAttackDamageRatio = 0.5f;
    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual bool ShouldActivate_Implementation(EUnitTrigger Event,const FUnitDamageRequest& Context,const FUnitDamageResult& Result) override { return false; }
    virtual void PrepareBasicAttackImpact(ABattleUnitBase* Target,const FUnitDamageRequest& Request) override;
    virtual void OnBasicAttackLanded(const FUnitDamageResult& Result) override;
    virtual void ClearExecution() override;
private:
    TArray<TWeakObjectPtr<ABoardTile>> SplashTiles;
    FUnitDamageRequest PendingSplash;
};
