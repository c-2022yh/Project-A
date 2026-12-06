#pragma once

#include "ElementalForm.h"
#include "UnitSkill.h"
#include "ElementalistSkill.generated.h"

class ABoardTile;

UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API UElementalistSkill : public UUnitActiveSkill
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Presentation", meta=(ToolTip="켜면 얼음/불 전용 연출을 사용한다. 해제하면 기존 공통 Presentation을 사용한다."))
    bool bUseFormPresentation = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Presentation", meta=(EditCondition="bUseFormPresentation"))
    FUnitSkillPresentation FrostPresentation;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Presentation", meta=(EditCondition="bUseFormPresentation"))
    FUnitSkillPresentation FirePresentation;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="1"))
    float FrostMaxMana = 45.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="0"))
    float FrostOneStarAPRatio = 3.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="0"))
    float FrostTwoStarAPRatio = 3.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="0", ClampMax="1"))
    float FrostAttackSpeedSlow = 0.25f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="0", Units="s"))
    float FrostSlowSeconds = 3.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="1"))
    int32 FrostCastRange = 4;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="0.01", Units="s"))
    float FrostCastSeconds = 0.01f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost", meta=(ClampMin="1"))
    float FrostProjectileSpeed = 2000.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost")
    FUnitProjectileVisualDefinition FrostProjectileVisual;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Frost")
    TObjectPtr<UAnimMontage> FrostCastMontage = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="1"))
    float FireMaxMana = 100.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0"))
    float FireOneStarAPRatio = 4.5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0"))
    float FireTwoStarAPRatio = 4.5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0.01", Units="s"))
    float MeteorDelay = 1.5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0", ClampMax="1"))
    float MeteorInnerScale = 0.65f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0", ClampMax="1"))
    float MeteorOuterScale = 0.4f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire", meta=(ClampMin="0.01", Units="s"))
    float FireCastSeconds = 0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elementalist|Fire")
    TObjectPtr<UAnimMontage> FireCastMontage = nullptr;

    UFUNCTION(BlueprintPure, Category="Elementalist")
    EElementalForm GetForm() const { return NextForm; }
    UFUNCTION(BlueprintImplementableEvent, Category="Elementalist")
    void OnFormChanged(EElementalForm Form);
    UFUNCTION(BlueprintImplementableEvent, Category="Elementalist")
    void OnMeteorTelegraph(ABoardTile* Center, const TArray<ABoardTile*>& Tiles, float DelaySeconds);

    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual const FUnitSkillPresentation& GetActionPresentation(int32 ActionId) const override;
    virtual bool UsesCenteredAreaPreview() const override { return true; }
    virtual void RefreshCastSettings() override;
    virtual void ResetRuntime() override;
    virtual void ModifyMaxMana(float& MaxMana) const override;
    virtual void CustomizeEffectValues(TArray<float>& Values) const override;
    virtual ABattleUnitBase* SelectTarget_Implementation() const override;
    virtual void PrepareCast(ABattleUnitBase* Target, int32 ActionId) override;
    virtual void BeginCast(int32 ActionId) override;
    virtual bool RequiresLivingCastTarget() const override;
    virtual void Execute_Implementation(ABattleUnitBase* Target, int32 ActionId) override;

private:
    // 전투 종료까지 보관해 선행 얼음창과 후속 유성의 연출이 섞이지 않게 한다.
    UPROPERTY(Transient) TMap<int32, FUnitSkillPresentation> ActionPresentations;
    void QueueMeteorAtCastStart(int32 ActionId);
    EElementalForm NextForm = EElementalForm::Frost;
    EElementalForm CastingForm = EElementalForm::Frost;
    TWeakObjectPtr<ABoardTile> MeteorCenter;
};
