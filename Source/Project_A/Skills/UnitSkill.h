#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "../UnitTypes.h"
#include "UnitSkillProgress.h"
#include "../Presentation/SkillPresentationTypes.h"
#include "UnitSkill.generated.h"

class ABattleUnitBase;
class UNiagaraSystem;
class UNiagaraComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;

// BP 기본값은 설정, 생성된 객체의 Counter/Cooldown은 유닛별 실행 상태다.
// 유닛이 마나와 시전을 관리하고 스킬은 대상 선택과 효과 실행을 확장한다.
UCLASS(Abstract, Blueprintable, BlueprintType)
class PROJECT_A_API UUnitSkillBase : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Skill") FUnitSkillDefinition Settings;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation") FUnitSkillPresentation Presentation;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") FText DisplayName;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(MultiLine=true,ToolTip="문구와 자동 값 포맷을 작성한다. 예: {DAMAGE:0} 피해 (공격력 {AD_RATIO}%). 설정 필드 직접 읽기: {AttackDamageRatio:percent}. 전체 포맷 안내: UI/SkillTooltipFormats.md")) FText Description;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI|Tooltip", meta=(ToolTip="액티브/패시브 종류와 마나를 설명 첫 줄에 표시한다. 끄면 Description부터 시작한다.")) bool bShowTooltipHeader = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI|Tooltip", meta=(ToolTip="기존 자동 피해량/버프/지속시간 설명을 뒤에 추가한다. Description을 직접 구성할 때는 해제한다.")) bool bAppendAutomaticTooltipStats = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") TObjectPtr<UTexture2D> Icon = nullptr;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Skill|Runtime") TObjectPtr<ABattleUnitBase> OwnerUnit;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Skill|Runtime") int32 Counter = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Skill|Runtime") float Cooldown = 0.f;
    // 기본적으로 패시브가 만든 피해는 다른 패시브를 다시 발동시키지 않는다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Skill") bool bAllowTriggeredEvents = false;

    virtual UWorld* GetWorld() const override;
    // 개별 스킬의 전용 BP 항목을 공통 시전 설정으로 변환한다. 초기화 때 한 번 호출한다.
    virtual FUnitSkillDefinition BuildSettings() const;
    virtual void RefreshCastSettings() {}
    virtual bool RequiresLivingCastTarget() const { return true; }
    virtual void PrepareCast(ABattleUnitBase* Target, int32 ActionId) {}
    virtual void BeginCast(int32 ActionId) {}
    virtual void ModifyMaxMana(float& MaxMana) const {}
    virtual void CustomizeEffectValues(TArray<float>& Values) const {}
    // 기본 공격 설정은 공격 시작에 한 번만 읽고, 발사 변경은 유효한 발사 직전에 적용한다.
    virtual void ConfigureMeleeCombo(float AttackDamage, float AbilityPower, float& FirstRawDamage,
        float& FollowupRawDamage, float& FollowupTimeRatio, bool& bFollowupUsesNotify) const {}
    virtual void ModifyBasicAttackRelease(float AttackDamage, float CriticalMultiplier, FUnitDamageRequest& Damage) const {}
    // 이도류만 같은 AttackHit Notify의 두 번째 호출을 후속 타격으로 사용한다.
    virtual bool UsesRepeatedBasicAttackNotify() const { return false; }
    // 실제 발사 직전에 복사한다. 비행 중에는 이후 공격 카운트/스킬 기본값 변경을 읽지 않는다.
    virtual void ModifyBasicAttackPresentation(const FUnitDamageRequest& Damage, FUnitProjectileVisualDefinition& Visual,
        FSkillPresentationCue& Release, FSkillPresentationCue& Impact) const {}
    virtual bool OverridesBasicAttackSwingSound() const { return false; }
    virtual bool IsBasicAttackPresentationReady() const { return false; }
    virtual void OnBasicAttackReleased() {}
    // 근접 평타의 피해 적용 직전 대상/방향을 보관한다. 주 대상 사망 후에도 연계 범위를 유지한다.
    virtual void PrepareBasicAttackImpact(ABattleUnitBase* Target, const FUnitDamageRequest& Request) {}
    // 근접 평타와 평타 투사체가 실제로 피해를 적용한 뒤 결과를 받는다.
    virtual void OnBasicAttackLanded(const FUnitDamageResult& Result) {}
    // 공통 피해 처리에서 인정한 처치 관여. 사망 이벤트 전의 기록 갱신 전용 native 알림이다.
    // 여기서 피해/전투 종료를 실행하지 않고 스킬 고유 성장 기록만 갱신한다.
    virtual void OnKillParticipation(ABattleUnitBase* DefeatedUnit, const FUnitDamageRequest* KillingDamage = nullptr);
    // 일시 카운트/시전은 제외하고 기물 소유 기록에 옮길 상태만 내보낸다.
    virtual FUnitSkillProgress CapturePersistentProgress() const;
    virtual bool CanRestorePersistentProgress(const FUnitSkillProgress& State) const;
    // 반환값은 영구 상태 복원 후 외형을 다시 적용해야 하는지 나타낸다.
    virtual bool RestorePersistentProgress(const FUnitSkillProgress& State);
    virtual bool AdvancePreparation();
    virtual USkeletalMesh* GetPersistentBodyMeshOverride() const { return nullptr; }
    virtual void ApplyPersistentVisuals();
    // 현재 체력 비율에 따라 공통 공속 계산에 더할 보너스다.
    virtual float GetHealthBasedAttackSpeedBonus(float HealthRatio) const { return 0.f; }
    virtual bool MergePersistentProgress(const FUnitSkillProgress& Kept, const FUnitSkillProgress& Material, FUnitSkillProgress& Out) const;
    virtual void ClearExecution();
    virtual void TickRuntime(float DeltaSeconds) {}
    void PresentCastStart();
    // 비행/예약 중 다음 주문으로 전환해도 원래 시전의 연출을 조회한다.
    virtual const FUnitSkillPresentation& GetActionPresentation(int32 ActionId) const { return Presentation; }
    void PresentRelease(int32 ActionId);
    void PresentImpact(ABattleUnitBase* Target, int32 ActionId);
    void PresentState(ABattleUnitBase* Target, FName EffectId, ESkillVisualState Kind, int32 ActionId);
    void PresentHealing(ABattleUnitBase* Target, float Actual, bool bSound = true);
    void PresentMovement(const FVector& From, const FVector& To, bool bDeparture = true, bool bArrival = true);
    UNiagaraComponent* CreateAreaPreview(const FVector& Position, float Delay, bool bSound);
    virtual bool UsesCenteredAreaPreview() const { return false; }
    void PresentAreaImpact(const FVector& Position, int32 ActionId, const FRotator& Direction = FRotator::ZeroRotator);
    void StartAreaImpactVisual(const FVector& Position, int32 ActionId, float Delay);
    virtual void ResetRuntime();
    UFUNCTION(BlueprintNativeEvent, Category="Skill") bool CanUse(ABattleUnitBase* Target) const;
    virtual bool CanUse_Implementation(ABattleUnitBase* Target) const;
    UFUNCTION(BlueprintNativeEvent, Category="Skill") ABattleUnitBase* SelectTarget() const;
    virtual ABattleUnitBase* SelectTarget_Implementation() const;
    UFUNCTION(BlueprintNativeEvent, Category="Skill") void Execute(ABattleUnitBase* Target, int32 ActionId);
    virtual void Execute_Implementation(ABattleUnitBase* Target, int32 ActionId);
    // Config/Values/Context는 발사 시 복사한 값이다. 명중 때 현재 공격력으로 다시 계산하지 않는다.
    UFUNCTION(BlueprintNativeEvent, Category="Skill") void ApplyImpact(const FUnitSkillDefinition& Config, ABattleUnitBase* Target,
        const TArray<float>& Values, const FUnitDamageRequest& Context);
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target,
        const TArray<float>& Values, const FUnitDamageRequest& Context);
    // 자신이 부여한 평타 강화가 실제 명중했을 때만 받는다. 피해/회복 규칙은 개별 스킬이 결정한다.
    UFUNCTION(BlueprintNativeEvent, Category="Skill") void OnEmpoweredAttackHit(const FUnitDamageRequest& Request, const FUnitDamageResult& Result);
    virtual void OnEmpoweredAttackHit_Implementation(const FUnitDamageRequest& Request, const FUnitDamageResult& Result);
    UFUNCTION(BlueprintImplementableEvent, Category="Skill|Lifecycle") void OnRoundReset();
    UFUNCTION(BlueprintImplementableEvent, Category="Skill|Lifecycle") void OnOwnerDied();
    UFUNCTION(BlueprintImplementableEvent, Category="Skill|Lifecycle") void OnCastStarted(int32 ActionId);
    UFUNCTION(BlueprintImplementableEvent, Category="Skill|Lifecycle") void OnCastCancelled(int32 ActionId);
    UFUNCTION(BlueprintImplementableEvent, Category="Skill|Lifecycle") void OnCastFinished(int32 ActionId);
protected:
    TArray<ABattleUnitBase*> GetEffectTargets(const FUnitSkillDefinition& Config, ABattleUnitBase* Target, bool bSelf) const;
    static FName GetEffectId(const FUnitSkillDefinition& Config, int32 Index);
private:
    void ClearAreaImpactVisuals();
    UPROPERTY(Transient) TMap<int32, TObjectPtr<UNiagaraComponent>> EarlyAreaVisuals;
    TSet<int32> PresentedReleases, PresentedAreas, ImpactSounds, AppliedSounds, AreaImpactSounds;
    TSet<uint64> PresentedImpacts, PresentedApplications;
};

UCLASS(Abstract, Blueprintable)
class PROJECT_A_API UUnitActiveSkill : public UUnitSkillBase
{
    GENERATED_BODY()
public:
    UUnitActiveSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing", meta=(ToolTip="체크하면 기절 중에도 진행 중인 시전을 유지한다. 기절 표시는 유지하되 시전 모션을 덮어쓰지 않는다. 해제하면 기절로 시전을 취소한다."))
    bool bPreventStunInterruption = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing", meta=(ToolTip="대상이 캐스팅 중 사망하면 사거리 안의 다른 적으로 바꾸고 남은 시전을 유지한다. 대체 대상이 없으면 시전 마나를 반환한다. 발사된 투사체는 변경하지 않는다."))
    bool bRetargetOnCastTargetDeath = false;
    // 기존 BP는 CastSeconds 방식 그대로 유지한다. 켠 스킬만 선딜/후딜을 별도로 사용한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing")
    bool bUseSeparateCastTiming = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing", meta=(EditCondition="bUseSeparateCastTiming", ClampMin="0", Units="s", ToolTip="선딜. 몽타주 분리 모드에서는 기 모으기 모션을 시작하기 전 대기 시간이다. 기존 단일 몽타주 모드에서는 자동 발동 전 시간이다."))
    float WindupSeconds = 0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing", meta=(EditCondition="bUseSeparateCastTiming && bUseSeparateCastMontages", ClampMin="0", Units="s", ToolTip="선딜 이후 기를 모으는 시간. 캐스팅 몽타주를 원래 속도로 반복하고 이 시간이 끝나면 발사 모션으로 전환한다."))
    float CastingSeconds = 0.7f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Timing", meta=(EditCondition="bUseSeparateCastTiming", ClampMin="0", Units="s", ToolTip="효과 발동/투사체 발사 이후 다음 행동까지의 후딜. 투사체 비행/명중 시간과 별개다."))
    float RecoverySeconds = 0.2f;
    // 같은 캐스팅/발사 동작을 공유해도 스킬마다 각 단계의 시간을 다르게 지정할 수 있다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Animation", meta=(EditCondition="bUseSeparateCastTiming", ToolTip="별도 선딜/후딜 사용 시, 캐스팅과 발사 몽타주를 나누어 재생한다. 기존 Settings의 Cast Montage는 사용하지 않는다."))
    bool bUseSeparateCastMontages = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Animation", meta=(EditCondition="bUseSeparateCastTiming && bUseSeparateCastMontages", ToolTip="기를 모으는 몽타주. Casting Seconds 동안 원래 속도로 반복한다. None이면 이 단계의 모션만 생략한다."))
    TObjectPtr<UAnimMontage> CastingMontage = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cast Animation", meta=(EditCondition="bUseSeparateCastTiming && bUseSeparateCastMontages", ToolTip="기를 모은 뒤 전환할 발사 몽타주. Recovery Seconds 길이에 맞춰 재생한다. Notify 모드의 발사 Notify는 이 몽타주에 둔다."))
    TObjectPtr<UAnimMontage> ReleaseMontage = nullptr;
};

UCLASS(Abstract, Blueprintable)
class PROJECT_A_API UUnitPassiveSkill : public UUnitSkillBase
{
    GENERATED_BODY()
public:
    UUnitPassiveSkill();
    // 실제 피해 결과까지 전달한다. BP는 기본 필터를 유지하려면 부모 구현을 호출한다.
    UFUNCTION(BlueprintNativeEvent, Category="Skill|Passive") bool ShouldActivate(EUnitTrigger Event,
        const FUnitDamageRequest& Context, const FUnitDamageResult& Result);
    virtual bool ShouldActivate_Implementation(EUnitTrigger Event, const FUnitDamageRequest& Context, const FUnitDamageResult& Result);
};

UCLASS(Blueprintable)
class PROJECT_A_API UKnightShieldSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    UKnightShieldSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Knight Shield", meta=(ClampMin="0",ToolTip="1성 보호막의 주문력 계수. 1.5 = 주문력의 150%.")) float OneStarShieldAPRatio = .3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Knight Shield", meta=(ClampMin="0",ToolTip="2성 보호막의 주문력 계수. 추가 성급 배율 없이 이 값만 사용한다.")) float TwoStarShieldAPRatio = .54f;
    float GetShieldAPRatio() const;
    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual void CustomizeEffectValues(TArray<float>& Values) const override;
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target, const TArray<float>& Values, const FUnitDamageRequest& Context) override;
};
UCLASS(Blueprintable)
class PROJECT_A_API UMageFireballSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    UMageFireballSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball|Damage", meta=(ClampMin="0",ToolTip="1성 화염구의 주문력 계수. 1.8 = 주문력의 180%.")) float OneStarDamageAPRatio = 1.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball|Damage", meta=(ClampMin="0",ToolTip="2성 화염구의 주문력 계수. 추가 성급 배율 없이 이 값만 사용한다.")) float TwoStarDamageAPRatio = 3.24f;
    float GetDamageAPRatio() const;
    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual void CustomizeEffectValues(TArray<float>& Values) const override;
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target, const TArray<float>& Values, const FUnitDamageRequest& Context) override;
};
UCLASS(Blueprintable)
class PROJECT_A_API UArcherRapidFireSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    UArcherRapidFireSkill();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rapid Fire|Visual", meta=(ToolTip="속사 버프 동안 활에 붙여 재생할 Niagara. 메시가 있는 OffHand를 우선하고 없으면 MainHand를 사용한다."))
    TObjectPtr<UNiagaraSystem> RapidFireEffectSystem = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rapid Fire|Visual")
    FName RapidFireSocketName = NAME_None;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rapid Fire|Visual")
    FVector RapidFireEffectOffset = FVector::ZeroVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rapid Fire|Visual")
    FVector RapidFireEffectScale = FVector::OneVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rapid Fire|Visual", meta=(ClampMin="0", ToolTip="속사 중 활의 RapidFireGlow 값. 0이면 머티리얼 발광을 사용하지 않는다. 색은 머티리얼의 RapidFireGlowColor 기본값을 사용한다."))
    float RapidFireGlowStrength = 15.f;
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target, const TArray<float>& Values, const FUnitDamageRequest& Context) override;
    virtual void ResetRuntime() override;
private:
    TSet<FName> RapidFireVisualEffectIds;
    TWeakObjectPtr<UNiagaraComponent> RapidFireVisual;
    TWeakObjectPtr<UStaticMeshComponent> RapidFireGlowWeapon;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> RapidFireOriginalMaterials;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> RapidFireGlowMaterials;
    UFUNCTION() void RefreshRapidFireVisual(ABattleUnitBase* Unit);
    void ClearRapidFireVisual();
    void UpdateRapidFireGlow(UStaticMeshComponent* Weapon);
    void ClearRapidFireGlow();
};
UCLASS(Blueprintable)
class PROJECT_A_API URogueWeakPointSkill : public UUnitActiveSkill
{
    GENERATED_BODY()
public:
    URogueWeakPointSkill();
    virtual void ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target, const TArray<float>& Values, const FUnitDamageRequest& Context) override;
};

// 재사용 가능한 패시브 예시. 실제 DT에는 자동 장착하지 않는다.
UCLASS(Blueprintable)
class PROJECT_A_API UHitGrowthPassiveSkill : public UUnitPassiveSkill
{
    GENERATED_BODY()
public:
    UHitGrowthPassiveSkill();
};
