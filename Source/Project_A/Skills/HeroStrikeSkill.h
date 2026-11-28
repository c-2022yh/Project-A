#pragma once

#include "UnitSkill.h"
#include "HeroStrikeSkill.generated.h"

class USoundBase;

// 견습 용사 액티브: 직접 내려찍어 물리 피해를 주고 실제 체력 피해 일부를 회복한다.
// 불필요한 범용 Settings 대신 이 스킬에 필요한 항목만 BP 기본값에 노출한다.
UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API UHeroStrikeSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    UHeroStrikeSkill();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Damage", meta=(ClampMin="0.01", ToolTip="내려찍기 스킬의 AD 계수. 2는 AD 200%이며 기본 평타 피해를 추가하지 않는다."))
    float AttackDamageRatio = 2.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Damage", meta=(ClampMin="0.01"))
    float EvolvedAttackDamageRatio = 3.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Impact")
    TObjectPtr<USoundBase> EvolvedImpactSound = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Healing", meta=(ClampMin="0", ClampMax="1", ToolTip="내려찍기가 적 체력에 실제로 준 피해 중 회복할 비율. 0.2는 20%. 보호막 피해와 초과 처치 피해는 제외한다."))
    float HealthDamageHealRatio = 0.2f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Cast", meta=(ClampMin="0.01", Units="s", ToolTip="내려찍기 모션의 재생 시간. Notify를 사용하지 않으면 이 시간 뒤 직접 타격한다."))
    float CastSeconds = 0.2f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Cast", meta=(ToolTip="내려찍기 공격 몽타주. Use Anim Notify를 켜고 검이 닿는 시점에 CommitSkillEffect(ActionId)를 호출한다."))
    TObjectPtr<UAnimMontage> CastMontage = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hero Strike|Cast", meta=(ToolTip="false면 Cast Seconds 후 직접 타격. true면 내려찍기 몽타주의 타격 Notify에서 CommitSkillEffect(ActionId)를 호출한다."))
    bool bUseAnimNotify = false;

    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual bool CanUse_Implementation(ABattleUnitBase* Target) const override;
    virtual void BeginCast(int32 ActionId) override;
    virtual void ClearExecution() override;
    virtual void Execute_Implementation(ABattleUnitBase* Target, int32 ActionId) override;
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target,
        const TArray<float>& Values, const FUnitDamageRequest& Context) override;

    UFUNCTION(BlueprintImplementableEvent, Category="Hero Strike|Impact")
    void OnEvolvedImpact(ABattleUnitBase* Victim, const FUnitDamageResult& Result);

private:
    bool IsOwnerEvolved() const;
    // 시전별 설정을 고정한다. Notify 재진입이나 중복 부모 호출은 다시 타격하지 않는다.
    int32 StrikeActionId = 0;
    bool bStrikeExecuted = false;
    bool bImpactProcessed = false;
    bool bStrikeEvolved = false;
    float StrikeDamageRatio = 0.f;
    float StrikeHealRatio = 0.f;
};
