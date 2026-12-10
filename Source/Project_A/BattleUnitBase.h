#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UnitTypes.h"
#include "Skills/UnitSkillProgress.h"
#include "Presentation/SkillPresentationTypes.h"
#include "BattleUnitBase.generated.h"

class ABoardTile;
class ABoardManager;
class UCapsuleComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class ABattleUnitBase;
class UMaterialInstanceDynamic;
class UWidgetComponent;
class UUnitStatusWidget;
class UUnitSkillBase;
class AMergeMaterialVisual;
class USoundBase;
class UHeroEvolutionComponent;
class UNiagaraComponent;
class USkillPresentationComponent;
class UBillboardComponent;
enum class ESkillVisualState : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBattleUnitEvent, ABattleUnitBase*, Unit);
DECLARE_DELEGATE_RetVal(TArray<FName>, FUnitEquipmentQuery);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBattleUnitActionEvent, ABattleUnitBase*, Unit, int32, ActionId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBattleUnitDamageEvent, ABattleUnitBase*, Unit, const FUnitDamageRequest&, Request, const FUnitDamageResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBattleUnitHealEvent, ABattleUnitBase*, Unit, ABattleUnitBase*, Healer, float, Amount);

/* 에디터 연결 순서
 * 1. DT_Units(UnitDefinition)에 외형/기본 능력치/SkillClasses를 입력하고 InitializeUnit으로 생성한다.
 * 2. 전투 관리자는 SetCombatRoster로 양 팀 명단을 전달한 뒤 StartCombat을 호출한다.
 * 3. 공격 Notify는 시작 이벤트에서 받은 ActionId로 CommitAttackHit/FinishAction을 호출한다.
 *    오래된 Notify를 현재 ID로 바꿔 호출하지 않는다. 몽타주가 없으면 타이머 방식을 선택한다.
 * 4. 생성된 보드 타일에 배치하면 BoardManager를 자동 연결하고 C++가 경로/예약을 처리한다.
 *    전투 명단을 따로 전달하지 않았다면 시작 시 보드의 배치 유닛 목록을 사용한다.
 *    BP의 RequestCombatStep 재정의는 기본적으로 필요 없다. 예약은 반드시 보드 API를 사용한다.
 * 5. 투사체 외형은 ProjectileUpdated/ProjectileRemoved에서 표시만 한다. BP는 피해를 적용하지 않는다.
 * 6. 전투 종료는 전원 StopCombat → 전원 ResetForRound. 승패/보상/연장전 진입 시간은 진행 담당이다.
 *
 * 임시 정책: 동률은 전달된 명단 순서, 이동 중 기절/취소는 출발 타일 복귀,
 * 음수 저항은 기본 0 처리, 보호막은 기본 만료가 빠른 순서, 소수점은 float 유지.
 * 나머지 미정 값은 CombatPolicy에서 조절한다. 보스/기물 고유 수치는 DT로 설정한다.
 */
UCLASS()
class PROJECT_A_API ABattleUnitBase : public AActor
{
    GENERATED_BODY()
public:
    ABattleUnitBase();
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
protected:
    virtual void BeginPlay() override;
public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<USceneComponent> SceneRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<USceneComponent> VisualRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<USkillPresentationComponent> SkillPresentation;
    // 공통 BP에서 Niagara Asset을 한 번 지정한다. 액티브 시전 시작에만 짧게 재생한다.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UNiagaraComponent> SkillCastEffect;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UStaticMeshComponent> MainHand;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UStaticMeshComponent> OffHand;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UCapsuleComponent> SelectionCollision;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UWidgetComponent> StatusWidget;
    // 공통 BP에서 위치/크기와 Sprite, Niagara Asset을 지정한다. 상태의 수명은 C++가 관리한다.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<USceneComponent> StatusVisualRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UBillboardComponent> ArmorBreakIcon;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UBillboardComponent> MagicResistBreakIcon;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UNiagaraComponent> StunEffect;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Status Widget") bool bShowStatusWidget = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Status Widget") TSoftClassPtr<UUnitStatusWidget> StatusWidgetClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Status Widget") float StatusWidgetHeightOffset = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Status Widget", meta=(ClampMin="8",ClampMax="64",ToolTip="머리 위 장착 아이템 아이콘 크기. 기본 36. 실제 화면 픽셀은 HUD 배율에 따라 달라진다.")) float StatusItemIconSize = 36.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Board") TObjectPtr<ABoardManager> BoardManager = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Setup") FDataTableRowHandle UnitData;
    // 견습 용사 BP에서 켠다. 진화 후에도 같은 액터의 주인공 표시는 유지한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Unit|Setup", meta=(DisplayName="Party Hero"))
    bool bIsPartyHero = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Unit|Components") TObjectPtr<UHeroEvolutionComponent> HeroEvolution;
    bool TransformForEvolution(FDataTableRowHandle NewData, FString& Error);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetTeamType, Category="Unit|Setup") EBattleTeam TeamType = EBattleTeam::Player;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Setup", meta=(ClampMin="1", ClampMax="2")) int32 StarLevel = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Policy") FUnitCombatPolicy CombatPolicy;
    // 사망 판정과 별개로 외형만 지연 제거한다. Actor는 다음 라운드 복구를 위해 유지한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Death Visual", meta=(ClampMin="0")) float DeathPoseHoldSeconds = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unit|Death Visual", meta=(ClampMin="0")) float DeathFadeSeconds = 0.8f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Death Visual") float DeathOpacity = 1.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Data") FName UnitID;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, DuplicateTransient, Category="Unit|Data") bool bInitialized = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Data") FUnitDefinition Definition;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Stats") FUnitStats FinalStats;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Stats") float CurrentHP = 0.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Stats") float CurrentMana = 0.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Stats") float CurrentShield = 0.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") EUnitPlacement Placement = EUnitPlacement::Unplaced;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") EUnitActionState ActionState = EUnitActionState::Idle;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") bool bIsDead = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") bool bInCombat = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") bool bIsDeployed = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") TObjectPtr<ABoardTile> CurrentTile = nullptr;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") TObjectPtr<ABattleUnitBase> CurrentTarget = nullptr;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") FTransform PreparationTransform;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") int32 ActiveActionId = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") int32 BasicAttackCount = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|State") int32 BasicHitCount = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Validation") FString LastValidationMessage;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Effects") TArray<FUnitTimedModifier> ActiveModifiers;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Effects") TArray<FUnitShield> Shields;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Growth") FUnitStatModifier PermanentGrowth;

    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnHealthChanged;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnManaChanged;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnShieldChanged;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnStatsChanged;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnEquipmentChanged;
    FUnitEquipmentQuery EquipmentQuery;
    UFUNCTION(BlueprintPure, Category="Unit|Equipment")
    TArray<FName> GetEquippedItems() const { return EquipmentQuery.IsBound() ? EquipmentQuery.Execute() : TArray<FName>(); }
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnVisualsApplied;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnStateChanged;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitEvent OnUnitDied;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitActionEvent OnAttackStarted;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitActionEvent OnSkillStarted;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitDamageEvent OnDamageReceived;
    UPROPERTY(BlueprintAssignable, Category="Unit|Events") FBattleUnitHealEvent OnHealed;

    UFUNCTION(BlueprintCallable, Category="Unit|Setup") bool InitializeUnit(FDataTableRowHandle Data, EBattleTeam Team, int32 Stars, FString& Error);
    UFUNCTION(BlueprintPure, Category="Unit|Setup") FText GetDisplayName() const;
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Unit|Setup") bool RefreshUnitFromData();
    UFUNCTION(BlueprintCallable, Category="Unit|Setup") void ApplyVisuals();
    UFUNCTION(BlueprintCallable, Category="Unit|Visual") void RefreshStatusWidget();
    // 초기화와 배치가 끝난 뒤 호출한다. 재생 실패/미설정은 0, 성공은 재생 시간을 반환한다.
    UFUNCTION(BlueprintCallable, Category="Unit|Visual") float PlaySpawnAnimation();
    // StopCombat 뒤에 호출한다. 재생에 성공하면 몽타주 길이를 반환한다.
    UFUNCTION(BlueprintCallable, Category="Unit|Visual") float PlayVictoryAnimation(float DurationSeconds = 0.f, bool bLoopUntilStopped = false);
    UFUNCTION(BlueprintPure, Category="Unit|Visual") bool IsVictoryAnimationActive() const { return bLoopVictoryPresentation || VictoryPresentationRemaining > 0.f; }
    UFUNCTION(BlueprintPure, Category="Unit|State") bool HasArmorBreak() const;
    UFUNCTION(BlueprintPure, Category="Unit|State") bool HasMagicResistBreak() const;
    UFUNCTION(BlueprintCallable, Category="Unit|Stats") void RecalculateStats();
    UFUNCTION(BlueprintCallable, Category="Unit|Stats") bool SetStarLevel(int32 Stars);
    // 합성 거래가 확정된 뒤 결과 유닛에서 한 번 호출한다. 위치는 제거된 재료의 월드 좌표다.
    // 구매/보상으로 즉시 소비된 세 번째 유닛은 Actor가 없으므로 위치 대신 개수로 전달한다.
    // BP에서는 이펙트/사운드/별 표시만 처리하고 실제 합성이나 유닛 이동을 다시 실행하지 않는다.
    UFUNCTION(BlueprintImplementableEvent, Category="Unit|Presentation", meta=(DisplayName="Unit Merged"))
    void ReceiveMerged(const TArray<FVector>& MaterialLocations, int32 UnspawnedMaterialCount);
    // 성공한 거래의 연출 시작점. 사운드 재생 후 기존 BP 합성 이벤트를 호출한다.
    void PlayMergePresentation(const TArray<FVector>& MaterialLocations, int32 UnspawnedMaterialCount);
    // '슈우웅 → 팅'이 포함된 사운드 하나를 지정한다. 비워두면 기존 무음 동작을 유지한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Unit|Presentation|Merge")
    TObjectPtr<USoundBase> MergeSound = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Unit|Presentation|Merge", meta=(ClampMin="0.0", ClampMax="1.0"))
    float MergeSoundVolume = 0.8f;
    // 사라지는 1성의 외형 전용 Actor. 기본 클래스로 바로 동작하며 BP 자식으로 모션/페이드 조절 가능.
    // None으로 지정하면 재료 사망/페이드 연출만 생략한다. 실제 합성과 결과 유닛 BP 이벤트는 유지한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Unit|Presentation")
    TSubclassOf<AMergeMaterialVisual> MergeMaterialVisualClass;
    UFUNCTION(BlueprintSetter) void SetTeamType(EBattleTeam Team);
    // 아이템/강화 소유권은 외부가 관리한다. 같은 SourceId는 교체하고 서로 다른 값은 함께 적용한다.
    UFUNCTION(BlueprintCallable, Category="Unit|Stats") bool ApplyUpgrade(FName SourceId, const FUnitStatModifier& Modifier);
    UFUNCTION(BlueprintCallable, Category="Unit|Stats") bool RemoveUpgrade(FName SourceId);
    UFUNCTION(BlueprintCallable, Category="Unit|Growth") float AddPermanentGrowth(FName SourceId, EUnitGrowthStat Stat, float Amount, float LimitPerCombat);
    UFUNCTION(BlueprintPure, Category="Unit|State") bool IsAlive() const;
    UFUNCTION(BlueprintPure, Category="Unit|State") bool IsStunned() const;
    UFUNCTION(BlueprintPure, Category="Unit|Mana") bool UsesMana() const;
    UFUNCTION(BlueprintPure, Category="Unit|Board") static int32 HexDistance(const ABoardTile* A, const ABoardTile* B);
    UFUNCTION(BlueprintCallable, Category="Unit|Board") bool PlaceOnTile(ABoardTile* Tile);
    UFUNCTION(BlueprintCallable, Category="Unit|Board") bool SetWaitingPlacement(FVector Location);
    UFUNCTION(BlueprintCallable, Category="Unit|Board") bool SetPreparationPlacement(FTransform Transform, ABoardTile* Tile, EUnitPlacement NewPlacement);
    UFUNCTION(BlueprintCallable, Category="Unit|Board") bool SetBoardManager(ABoardManager* Board);
    UFUNCTION(BlueprintCallable, Category="Unit|Board") bool CancelBoardMove(int32 MoveId);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") void SetCombatRoster(const TArray<ABattleUnitBase*>& Units);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") void StartCombat();
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") void StopCombat();
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool ResetForRound();
    UFUNCTION(BlueprintCallable, Category="Unit|Skills") bool PrepareSkillsForRound();
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") void SetOvertimeBonuses(float AttackSpeedBonus, float DamageBonus);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool TryBasicAttack();
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool CommitAttackHit(int32 ActionId);
    bool ShouldSuppressBasicAttackSwingSound() const { return bOverrideAttackSwingSound; }
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool CommitFollowupAttackHit(int32 ActionId);
    UFUNCTION(BlueprintPure, Category="Unit|Combat") bool IsCombatStealthed() const;
    void BeginCastStealth(int32 ActionId);
    bool BeginSkillVanish(int32 ActionId);
    void EndSkillVanish(int32 ActionId = 0);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool TryCastSkill();
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool CommitSkillEffect(int32 ActionId);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") bool FinishAction(int32 ActionId);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") FUnitDamageResult ReceiveDamage(const FUnitDamageRequest& Request);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") float ReceiveHealing(float Amount, ABattleUnitBase* Healer);
    UFUNCTION(BlueprintCallable, Category="Unit|Combat") float GainMana(float Amount);
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool AddShield(FName EffectId, float Amount, float Duration);
    // 도발은 일반 공격 대상을 강제한다. 이미 시작한 스킬의 고유 타깃 선택은 유지한다.
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool ApplyTaunt(ABattleUnitBase* Source, float Duration);
    UFUNCTION(BlueprintPure, Category="Unit|Effects") ABattleUnitBase* GetTauntSource() const;
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool AddModifier(FName EffectId, const FUnitStatModifier& Modifier, float Duration);
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool RemoveEffect(FName EffectId);
    UFUNCTION(BlueprintPure, Category="Unit|Effects") float GetPeriodicDamageRemaining(FName EffectId) const;
    bool ApplyPeriodicMagicDamage(FName EffectId, ABattleUnitBase* Source, int32 ActionId, float DamagePerTick,
        float SecondsPerTick, int32 TickCount, float MagicResistanceReduction, UUnitSkillBase* PresentationSkill = nullptr);
    bool ApplyPeriodicHealing(FName EffectId, ABattleUnitBase* Source, float HealingPerTick, int32 TickCount,
        float AttackDamageBonus, float AbilityPowerBonus, UUnitSkillBase* PresentationSkill = nullptr);
    float GetAbilityPowerWithoutPeriodicEffect(FName EffectId) const;
    bool QueueTileImpact(UUnitSkillBase* Skill, const TArray<ABoardTile*>& Tiles, float Delay, int32 ActionId,
        const TArray<float>& DamageScales = {}, ABoardTile* PresentationCenter = nullptr);
    bool HasSkillPresentationState(FName EffectId, ESkillVisualState Kind, const UUnitSkillBase* SourceSkill) const;
    bool HoldSkillActionFor(const UUnitSkillBase* Skill, int32 ActionId, float Seconds);
    const TArray<TObjectPtr<ABattleUnitBase>>& GetCombatRoster() const { return CombatRoster; }
    bool IsEnemyTarget(const ABattleUnitBase* Target) const;
    bool IsEnemyAttackTarget(const ABattleUnitBase* Target) const;
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool EmpowerNextAttack(FName EffectId, float Multiplier, float FlatDamage, float Duration);
    // 스킬 출처가 있는 강화는 실제 명중까지 유지한다. 회복 등 결과 처리는 출처 스킬에 알린다.
    UFUNCTION(BlueprintCallable, Category="Unit|Effects") bool ArmNextBasicAttack(UUnitSkillBase* SourceSkill, float TotalAttackDamageRatio);
    UFUNCTION(BlueprintPure, Category="Unit|Effects") bool HasArmedBasicAttack(const UUnitSkillBase* SourceSkill) const;
    UFUNCTION(BlueprintPure, Category="Unit|Skills") TArray<UUnitSkillBase*> GetEquippedSkills() const;
    UFUNCTION(BlueprintPure, Category="Unit|Skills") TArray<float> GetSkillDisplayValues(const UUnitSkillBase* Skill) const;
    UFUNCTION(BlueprintCallable, Category="Unit|Skills") bool CaptureSkillProgress(TArray<FUnitSkillProgress>& States) const;
    UFUNCTION(BlueprintPure, Category="Unit|Skills") bool CanRestoreSkillProgress(const TArray<FUnitSkillProgress>& States) const;
    UFUNCTION(BlueprintCallable, Category="Unit|Skills") bool RestoreSkillProgress(const TArray<FUnitSkillProgress>& States);
    UFUNCTION(BlueprintPure, Category="Unit|Visual") float GetSelectionRadius() const;
    UFUNCTION(BlueprintPure, Category="Unit|Visual") float GetHealthBarHeight() const;

    // ReservedStep을 반환할 때에는 보드에서 이미 해당 타일을 예약한 상태여야 한다.
    UFUNCTION(BlueprintNativeEvent, Category="Unit|Board") EUnitPathResult RequestCombatStep(ABattleUnitBase* Target, int32 MoveId, ABoardTile*& NextTile);
    UFUNCTION(BlueprintNativeEvent, Category="Unit|Board") void MovementReservationReleased(ABoardTile* Tile, int32 MoveId, bool bCompleted);
    virtual EUnitPathResult RequestCombatStep_Implementation(ABattleUnitBase* Target, int32 MoveId, ABoardTile*& NextTile);
    virtual void MovementReservationReleased_Implementation(ABoardTile* Tile, int32 MoveId, bool bCompleted);
    UFUNCTION(BlueprintImplementableEvent, Category="Unit|Visual") void ProjectileUpdated(const FUnitProjectileView& Projectile);
    UFUNCTION(BlueprintImplementableEvent, Category="Unit|Visual") void ProjectileRemoved(int32 ProjectileId, bool bHit);
private:
    friend class UUnitSkillBase;
    struct FPeriodicEffect
    {
        TWeakObjectPtr<UUnitSkillBase> PresentationSkill;
        TWeakObjectPtr<ABattleUnitBase> Source;
        int32 SourceGeneration = 0;
        int32 ActionId = 0;
        uint32 Revision = 0;
        float AmountPerTick = 0.f;
        float OffenseMultiplier = 1.f;
        float MagicResistanceReduction = 0.f;
        float AttackDamageBonus = 0.f;
        float AbilityPowerBonus = 0.f;
        bool bHealing = false;
        double Interval = 0.0;
        double TimeUntilTick = 0.0;
        double RemainingSeconds = 0.0;
    };
    TMap<FName, FPeriodicEffect> PeriodicEffects;
    uint32 PeriodicEffectRevision = 0;
    float AbilityPowerBeforePeriodicBonuses = 0.f;
    float PeriodicAbilityPowerBonus = 0.f;
    struct FPendingTileImpact
    {
        TArray<TWeakObjectPtr<UNiagaraComponent>> PreviewSystems;
        FVector PresentationPosition = FVector::ZeroVector;
        TArray<TWeakObjectPtr<ABoardTile>> Tiles;
        TArray<float> DamageScales;
        TWeakObjectPtr<UUnitSkillBase> Skill;
        FUnitSkillDefinition Config;
        FUnitDamageRequest Context;
        TArray<float> Values;
        float Remaining = 0.f;
    };
    TArray<FPendingTileImpact> PendingTileImpacts;
    struct FPendingProjectile
    {
        int32 Id = 0;
        int32 TargetGeneration = 0;
        FVector Position = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
        TWeakObjectPtr<ABattleUnitBase> Target;
        float Speed = 0.f;
        float Lifetime = 0.f;
        bool bBasic = false;
        FUnitProjectileVisualDefinition Visual;
        FSkillPresentationCue BasicImpact;
        FUnitDamageRequest Damage;
        FUnitSkillDefinition Skill;
        TWeakObjectPtr<UUnitSkillBase> SkillInstance;
        TArray<float> EffectValues;
    };
    struct FAttackEnhancement
    {
        FName Id;
        float Multiplier = 1.f;
        float Flat = 0.f;
        float Remaining = 0.f;
        bool bConsumeOnHit = false;
        float TotalAttackDamageRatio = 0.f;
        int32 PendingActionId = 0;
        TWeakObjectPtr<UUnitSkillBase> SourceSkill;
    };
    FUnitProjectileView MakeProjectileView(const FPendingProjectile& Projectile) const;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FUnitProjectileViewTest;
    friend class FSniperPrecisionPresentationTest;
#endif
    UPROPERTY(Transient) TArray<TObjectPtr<ABattleUnitBase>> CombatRoster;
    UPROPERTY(Transient) TObjectPtr<ABoardTile> PreparationTile = nullptr;
    UPROPERTY(Transient) TObjectPtr<ABoardTile> ReservedTile = nullptr;
    UPROPERTY(Transient) TMap<FName, FUnitStatModifier> Upgrades;
    bool bEvolutionDataChange = false;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> DeathFadeMaterials;
    float DeathVisualElapsed = 0.f;
    float DeathAnimationSeconds = 0.f;
    bool bDeathVisualActive = false;
    // UPROPERTY가 스킬 객체를 보존한다. 발사된 탄은 사망 후에도 이 객체를 사용한다.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Unit|Skills", meta=(AllowPrivateAccess="true"))
    TArray<TObjectPtr<UUnitSkillBase>> SkillInstances;
    TArray<FPendingProjectile> Projectiles;
    TArray<FAttackEnhancement> AttackEnhancements;
    TSet<FGuid> AppliedDamage;
    // 피해받은 유닛이 전투별 기여자를 관리한다. 성장 수치/진화 조건은 스킬에만 둔다.
    // 값은 기여자의 전투 세대이며 라운드를 떠났다가 재참가한 같은 Actor를 구분한다.
    TMap<TWeakObjectPtr<ABattleUnitBase>, int32> DamageContributors;
    TSet<int32> UnreachableTargets;
    TWeakObjectPtr<ABattleUnitBase> TauntSource;
    float TauntRemaining = 0.f;
    TMap<FName, float> GrowthThisCombat;
    TWeakObjectPtr<ABattleUnitBase> ActionTarget;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveStunMontage = nullptr;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveVictoryMontage = nullptr;
    float VictoryPresentationRemaining = 0.f;
    bool bLoopVictoryPresentation = false;
    bool bStunEffectRequested = false;
    EUnitPlacement PreparationPlacement = EUnitPlacement::Unplaced;
    FUnitDamageRequest TriggerContext;
    FUnitDamageRequest ActiveAttackDamage;
    FUnitDamageRequest FollowupAttackDamage;
    float ActiveAttackDamageStat = 0.f;
    float ActiveAttackCriticalMultiplier = 1.f;
    bool bOverrideAttackSwingSound = false;
    float FollowupAttackTimeRatio = 0.f;
    int32 StealthActionId = 0;
    int32 VanishActionId = 0;
    struct FVanishedPart
    {
        TWeakObjectPtr<USceneComponent> Component;
        bool bWasHidden = false;
    };
    TArray<FVanishedPart> VanishedParts;
    bool bHasFollowupAttack = false;
    bool bFollowupAttackCommitted = false;
    bool bFollowupUsesNotify = false;
    bool bMeleeHitReported = false;
    bool bMeleePrimaryResolving = false;
    int32 ActionSequence = 0;
    int32 CombatGeneration = 0;
    int32 ActiveSkillIndex = INDEX_NONE;
    int32 ShieldSequence = 0;
    float AttackCooldown = 0.f;
    float ActionElapsed = 0.f;
    float ActionDuration = 0.f;
    float SkillActionHoldUntil = 0.f;
    // 시전 시작 때 복사한다. 후딜 중 BP 기본값 변경이나 조기 FinishAction으로 단축하지 않는다.
    bool bSeparateSkillTiming = false;
    float SkillRecoverySeconds = 0.f;
    float SkillRecoveryEndTime = 0.f;
    bool bSeparateSkillMontages = false;
    bool bSkillCastingStarted = false;
    bool bSkillReleaseStarted = false;
    float SkillCastingStartTime = 0.f;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveSkillCastingMontage;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveSkillReleaseMontage;
    bool bTargetRefreshPending = false;
    float RetargetTimer = 0.f;
    float BlockedSeconds = 0.f;
    float PreCastMana = 0.f;
    float DamageIncrease = 0.f;
    float DamageRemainingRatio = 1.f;
    float AttackSlow = 0.f;
    float AttackSpeedBonusBeforeSkills = 0.f;
    float CombatManaGainBonus = 0.f;
    float OvertimeAttackSpeed = 0.f;
    float OvertimeDamageMultiplier = 1.f;
    bool bActionCommitted = false;
    bool bManaBlocked = false;
    bool bResolvingDamage = false;
    bool bCombatStartedForRound = false;
    bool bCombatStartPending = false;
    bool bResetting = false;
    bool bReleasingMove = false;
    FVector MoveStart = FVector::ZeroVector;

    void ClearVisuals();
    bool RefreshAttackSpeed();
    void ApplyWeapon(UStaticMeshComponent* Component, const FUnitWeaponVisual& Visual);
    void ChangeAction(EUnitActionState State);
    void CancelAction(bool bRefundMana = false);
    void ReleaseMove(bool bCompleted);
    void Die(const FUnitDamageRequest* KillingDamage = nullptr);
    void NotifyKillParticipants(const FUnitDamageRequest* KillingDamage = nullptr);
    void CreateDeathFadeMaterials();
    void SetDeathOpacity(float Opacity);
    void ResetDeathVisual();
    void TickDeathVisual(float Delta);
    void RefreshStatusPresentation();
    void TickStatusPresentation(float Delta);
    void StopVictoryPresentation();
    void RefreshShieldTotal();
    void TickEffects(float Delta);
    void TickPeriodicEffects(float Delta);
    void TickTileImpacts(float Delta);
    void TickProjectiles(float Delta);
    void TickAction(float Delta);
    bool TryRetargetCastingSkill();
    void BeginSkillCastingMontage(int32 ActionId);
    void BeginSkillReleaseMontage(int32 ActionId);
    void Think();
    void FindTarget();
    bool IsInRange(const ABattleUnitBase* Target, int32 Range) const;
    ABattleUnitBase* SelectSkillTarget(const FUnitSkillDefinition& Skill) const;
    FUnitDamageRequest MakeDamage(float Raw, EUnitDamageType Type, EUnitDamageSource Source, FName SkillId, int32 ActionId, bool bRollCritical) const;
    void ReportBasicHit(ABattleUnitBase* Target, const FUnitDamageRequest& Request, const FUnitDamageResult& Result,
        const FSkillPresentationCue* Impact = nullptr);
    void ResolveArmedBasicAttack(const FUnitDamageRequest& Request, const FUnitDamageResult& Result);
    void ReleaseArmedBasicAttack(int32 ActionId);
    void DispatchTrigger(EUnitTrigger Trigger, const FUnitDamageRequest& Context, const FUnitDamageResult& Result = FUnitDamageResult());
    void ExecuteSkill(const FUnitSkillDefinition& Skill, ABattleUnitBase* Target, int32 ActionId);
    void ExecuteSkillPayload(UUnitSkillBase* Instance, ABattleUnitBase* Target, int32 ActionId);
    TArray<float> CalculateEffectValues(const FUnitSkillDefinition& Skill) const;
    bool LaunchProjectile(FPendingProjectile Projectile);
    FVector GetBasicProjectileLaunchLocation(const FVector& BodyFallback);
};
