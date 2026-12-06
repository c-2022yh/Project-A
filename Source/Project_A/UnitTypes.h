#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "Engine/DataTable.h"
#include "UnitTypes.generated.h"

class USkeletalMesh;
class UStaticMesh;
class UMaterialInterface;
class UAnimInstance;
class UAnimSequence;
class UAnimMontage;
class USoundBase;
class UTexture2D;
class UNiagaraSystem;
class UUnitSkillBase;

// 모든 기물의 공통 승급 규칙. 개별 DT 행에 같은 배율을 반복 저장하지 않는다.
namespace UnitProgression
{
    inline constexpr float TwoStarStatMultiplier = 1.8f;
    inline float StatMultiplier(int32 Stars) { return Stars == 2 ? TwoStarStatMultiplier : 1.f; }
}

UENUM(BlueprintType)
enum class EBattleTeam : uint8 { Player, Enemy };

UENUM(BlueprintType)
enum class EUnitPlacement : uint8 { Unplaced, Waiting, Board };

UENUM(BlueprintType)
enum class EUnitActionState : uint8 { Idle, Moving, BasicAttack, Casting, Dead };

UENUM(BlueprintType)
enum class EUnitDamageType : uint8 { Physical, Magical, TrueDamage };

UENUM(BlueprintType)
enum class EUnitAttackDelivery : uint8 { Melee, Projectile, Instant };

// 원본과 최종 능력치는 같은 형식을 사용하지만 서로 다른 값으로 보관한다.
// 사거리는 육각 타일 수다. 마나는 액티브를 가진 기물만 사용한다.
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitStats
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxHealth = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackDamage = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AbilityPower = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float Armor = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagicResistance = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackSpeed = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 AttackRange = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MovementSpeed = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float StartMana = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxMana = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float CriticalChance = 0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float CriticalMultiplier = 1.5f;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitWeaponVisual
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> Mesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SocketName = NAME_None;
    // 소켓 트랜스폼에 추가되는 유닛별 보정. 기본 스케일은 1이다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform RelativeTransform = FTransform::Identity;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitVisualDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMesh> SkeletalMesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UMaterialInterface>> MaterialOverrides;
    // Actor는 바닥에 두고 모델 크기·높이·정면은 VisualRoot에서 보정한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform VisualTransform = FTransform::Identity;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitWeaponVisual MainHand;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitWeaponVisual OffHand;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitAnimationDefinition
{
    GENERATED_BODY()
    // AnimBP가 있으면 사용하고, 없으면 IdleAnimation만 반복 재생한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<UAnimInstance> AnimClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimSequence> IdleAnimation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimSequence> MoveAnimation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> AttackMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> DeathMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> SpawnMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> VictoryMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="기절 중 재생할 모션. 비우면 모션만 생략하고 기절 판정/표시는 유지한다."))
    TObjectPtr<UAnimMontage> StunMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="체크하면 기절 모션을 한 번 재생한 뒤 마지막 자세를 유지한다. 해제하면 기절 동안 반복한다."))
    bool bHoldStunLastFrame = false;
};

// 평타와 스킬이 같은 외형 규격을 사용한다. 메시가 비어 있으면 화면에는 표시하지 않는다.
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitProjectileVisualDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> Mesh = nullptr;
    // 비우면 메시 원본 머티리얼을 사용한다. 지정하면 0번 슬롯에 적용한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UMaterialInterface> Material = nullptr;
    // 공통 BP의 Actor/루트 스케일은 1로 두고, 표시 메시의 크기는 이 값만 적용한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Scale = FVector::OneVector;
    // 원본 메시의 긴 축/화살촉을 논리적 정면(+X)에 맞추는 상대 회전 보정이다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator Rotation = FRotator::ZeroRotator;
    // 투사체를 따라 생성되는 꼬리 이펙트. 비워두면 꼬리를 표시하지 않는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> TrailSystem = nullptr;
};

UENUM(BlueprintType)
enum class EUnitProjectileOriginComponent : uint8
{
    Body,
    MainHand,
    OffHand
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitProjectileOrigin
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="발사 소켓이 들어 있는 컴포넌트. 장비 메시의 소켓은 Main Hand 또는 Off Hand를 고른다."))
    EUnitProjectileOriginComponent Component = EUnitProjectileOriginComponent::Body;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="발사점 소켓. None이면 무기 메시 원점, Body에서는 기존 몸통 발사점을 사용한다."))
    FName SocketName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="발사점 기준 로컬 위치 보정. 소켓을 지정하면 소켓의 축과 크기를 따른다."))
    FVector LocalOffset = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitBasicAttackDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitAttackDelivery Delivery = EUnitAttackDelivery::Melee;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitDamageType DamageType = EUnitDamageType::Physical;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackDamageRatio = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float FlatDamage = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bCanCrit = true;
    // Notify 방식이면 BP AnimNotify에서 CommitAttackHit(ActionId)를 호출한다.
    // 누락된 Notify는 피해 없이 행동을 종료한다. 타이머 방식은 임시 모션 검증용이다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bUseAnimNotify = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AnimationSecondsAtSpeedOne = 0.8f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="1")) float HitTimeRatio = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float ProjectileSpeed = 1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float ProjectileMaxLifetime = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitProjectileVisualDefinition ProjectileVisual;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitProjectileOrigin ProjectileOrigin;
    // 즉시 타격의 연결 연출. 일회성 Niagara에서 아래 두 월드 Position 파라미터를 사용한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(EditCondition="Delivery == EUnitAttackDelivery::Instant", ToolTip="즉시 평타 연결 이펙트. User.BeamStart / User.BeamEnd(Position)를 전달한다. 비우면 피해만 적용한다."))
    TObjectPtr<UNiagaraSystem> BeamEffect = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="평타가 실제로 적중할 때 대상 위치에서 재생할 효과음. 비워두면 재생하지 않는다."))
    TObjectPtr<USoundBase> ImpactSound = nullptr;
    // 공유 몽타주의 Unit Swing Sound Notify가 공격한 유닛의 설정을 읽는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="평타를 휘두를 때 공격자 위치에서 재생할 소리. Unit Swing Sound Notify가 필요하며, 비워두면 Notify의 Default Sound를 사용한다. 둘 다 없으면 무음이다."))
    TObjectPtr<USoundBase> SwingSound = nullptr;
};

UENUM(BlueprintType)
enum class EUnitTrigger : uint8 { ManaFull, CombatStart, AttackStarted, BasicAttackHit, DamageDealt, DamageTaken, Kill };
UENUM(BlueprintType)
enum class EUnitSkillTarget : uint8 { CurrentEnemy, ClosestEnemy, Self, LowestHealthAlly };
UENUM(BlueprintType)
enum class EUnitEffectKind : uint8 { Damage, Healing, Shield, Modifier, EmpowerNextAttack, PermanentGrowth, Mana };
UENUM(BlueprintType)
enum class EUnitGrowthStat : uint8 { MaxHealth, AttackDamage, AbilityPower, Armor, MagicResistance };
UENUM(BlueprintType)
enum class EUnitDamageSource : uint8 { BasicAttack, Skill, Triggered, DamageOverTime };
UENUM(BlueprintType)
enum class EUnitPathResult : uint8 { Unavailable, TemporarilyBlocked, Unreachable, ReservedStep, AlreadyInRange };
UENUM(BlueprintType)
enum class EUnitNegativeResistancePolicy : uint8 { ClampToZero, AmplifyDamage };
UENUM(BlueprintType)
enum class EUnitShieldOrder : uint8 { EarliestExpiry, OldestFirst };

// 활성 효과 목록에서 매번 재계산한다. 제거할 때 스탯을 역으로 빼지 않는다.
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitStatModifier
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float HealthPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackDamagePercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AbilityPowerPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ArmorPercent = 0.f;
    // 평타/피격 마나의 증가율. 장비 여러 개의 값은 합산한다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ManaGainPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float StartMana = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxHealth = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackDamage = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AbilityPower = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Armor = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MagicResistance = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackSpeedBonus = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackSpeedSlow = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageIncrease = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageReduction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ArmorReduction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MagicResistanceReduction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackDamageReduction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AbilityPowerReduction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CriticalChance = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CriticalMultiplier = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bStun = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bBlockManaGain = false;
    // 승리의 축복처럼 대상 사망 시 즉시 끝나는 효과만 사용한다. 기존 효과의 수명은 유지한다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRemoveOnDeath = false;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitSkillEffect
{
    GENERATED_BODY()
    // 같은 EffectId는 시전자와 무관하게 같은 효과다. 비우면 SkillId+배열 순서를 사용한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName EffectId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitEffectKind Kind = EUnitEffectKind::Damage;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bApplyToSelf = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseValue = 0.f;
    // 음수면 피해/회복/보호막의 기본 수치만 1.8배. AD/AP 계수는 중복 승급하지 않는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float TwoStarBaseValue = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackDamageRatio = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float AbilityPowerRatio = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitDamageType DamageType = EUnitDamageType::Magical;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float Duration = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitStatModifier Modifier;
    // 궁수 속사처럼 2성에서 버프율만 바뀌는 경우 명시한다. 기본값은 동일 수치다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bOverrideModifierAtTwoStars = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitStatModifier TwoStarModifier;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float EmpowerAttackMultiplier = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitGrowthStat GrowthStat = EUnitGrowthStat::AttackDamage;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float GrowthLimitPerCombat = 3.f;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitSkillDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SkillId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitTrigger Trigger = EUnitTrigger::ManaFull;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Priority = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 TriggerEvery = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bResetCountOnTargetChange = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float InternalCooldown = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EUnitSkillTarget Target = EUnitSkillTarget::CurrentEnemy;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 CastRange = 4;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 AreaRadius = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float CastSeconds = 0.6f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> CastMontage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bUseAnimNotify = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bProjectile = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float ProjectileSpeed = 1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float ProjectileMaxLifetime = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FUnitProjectileVisualDefinition ProjectileVisual;
    // 일반 스킬은 기절로 취소되지 않는다. 채널링 예외만 명시적으로 켠다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bInterruptibleByStun = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bRefundManaWhenInterrupted = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FUnitSkillEffect> Effects;
};

// 미정 정책의 임시값. 단위는 초/월드 길이이며 피해는 반올림하지 않는 float다.
// 피격 마나는 타격당 min(방어/감소 적용 후 피해*계수, 상한), 기본 임시값 0.1/20.
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitCombatPolicy
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageTakenManaRatio = 0.1f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageTakenManaCapPerHit = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float RetargetInterval = 0.35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlockedTargetGraceSeconds = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float NotifyTimeoutGraceSeconds = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxAttackSpeed = 5.f;
    // 유닛 DT의 보스 플래그와 분리한다. 향후 적 생성 경로에서 0.5면 기절 시간 절반.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="1")) float StunDurationMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MaxTriggerDepth = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EUnitNegativeResistancePolicy NegativeResistance = EUnitNegativeResistancePolicy::ClampToZero;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EUnitShieldOrder ShieldOrder = EUnitShieldOrder::EarliestExpiry;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitDamageRequest
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite) TObjectPtr<class ABattleUnitBase> Attacker = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<class ABattleUnitBase> Victim = nullptr;
    UPROPERTY(BlueprintReadWrite) float RawDamage = 0.f;
    UPROPERTY(BlueprintReadWrite) EUnitDamageType Type = EUnitDamageType::Physical;
    UPROPERTY(BlueprintReadWrite) EUnitDamageSource Source = EUnitDamageSource::Skill;
    UPROPERTY(BlueprintReadWrite) FName SkillId;
    UPROPERTY(BlueprintReadWrite) int32 ActionId = 0;
    // 동일 요청이 재전달돼도 피해를 중복 적용하지 않는 ID.
    UPROPERTY(BlueprintReadWrite, meta=(IgnoreForMemberInitializationTest)) FGuid DamageId = FGuid::NewGuid();
    UPROPERTY(BlueprintReadWrite) int32 TriggerDepth = 0;
    UPROPERTY(BlueprintReadWrite) TArray<FName> TriggerChain;
    // 발사 시점의 공격 측 계산값. 방어·감소·보호막 계산은 대상의 공통 경로에서 수행한다.
    UPROPERTY(BlueprintReadOnly) bool bCritical = false;
    UPROPERTY(BlueprintReadOnly) float OffenseMultiplier = 1.f;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitDamageResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) bool bApplied = false;
    UPROPERTY(BlueprintReadOnly) bool bCritical = false;
    UPROPERTY(BlueprintReadOnly) float MitigatedDamage = 0.f;
    UPROPERTY(BlueprintReadOnly) float ShieldDamage = 0.f;
    UPROPERTY(BlueprintReadOnly) float HealthDamage = 0.f;
    UPROPERTY(BlueprintReadOnly) bool bKilled = false;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitTimedModifier
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName EffectId;
    UPROPERTY(BlueprintReadOnly) float RemainingSeconds = 0.f;
    UPROPERTY(BlueprintReadOnly) FUnitStatModifier Modifier;
};
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitShield
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName EffectId;
    UPROPERTY(BlueprintReadOnly) float Amount = 0.f;
    UPROPERTY(BlueprintReadOnly) float RemainingSeconds = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 Order = 0;
};

// 외형은 BP가 표시하고 비행/명중/피해는 C++가 관리한다. Actor 투사체는 필수가 아니다.
USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitProjectileView
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 ProjectileId = 0;
    UPROPERTY(BlueprintReadOnly) FVector Position = FVector::ZeroVector;
    // 실제 비행 방향을 +X 정면으로 하는 Actor 회전. Visual.Rotation과 별도로 적용한다.
    UPROPERTY(BlueprintReadOnly) FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<class ABattleUnitBase> Target = nullptr;
    // 발사 시점에 확정된 종류다. 시전자 상태가 이후 바뀌어도 같은 탄의 종류는 유지한다.
    UPROPERTY(BlueprintReadOnly) bool bBasicAttack = false;
    // 평타는 None, 스킬 탄은 DT의 SkillId다. 여러 스킬의 외형을 공통 BP에서 구분한다.
    UPROPERTY(BlueprintReadOnly) FName SkillId;
    // 발사 시 복사한 DT 외형. BP는 기물/스킬 이름 분기 없이 이 설정을 적용한다.
    UPROPERTY(BlueprintReadOnly) FUnitProjectileVisualDefinition Visual;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FUnitDefinition : public FTableRowBase
{
    GENERATED_BODY()
    // 데이터 테이블의 RowName이 유닛 ID다. 별도 ID를 중복 저장하지 않는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="화면에 표시할 유닛 이름. 비워두면 기존 RowName을 표시한다.")) FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="UI") TObjectPtr<UTexture2D> Portrait = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="5", ToolTip="1~5코스트 분류. 초기화 시 범위를 검사하며 현재 상점 구매 가격은 별도 Offer.Cost를 사용한다.")) int32 Cost = 1;
    // 적 전용 유닛만 체크한다. 전투 생성과 테스트 목록에서는 제외하지 않는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(DisplayName="Exclude From Shop", ToolTip="체크하면 상점과 유닛 보상 후보에서 제외한다. 적 편성 및 전투 테스트에서는 계속 사용할 수 있다."))
    bool bExcludeFromShop = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="1성 원본 능력치. 성급 배율과 영구 성장, 장비, 임시 효과를 적용해 최종 능력치를 계산한다.")) FUnitStats BaseStats;
    // 새 행은 스킬 BP 클래스만 장착한다. 설정과 실행 상태는 스킬 객체가 소유한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="장착할 스킬 BP/C++ 클래스 목록. 액티브 최대 1개, 패시브 여러 개. 스킬 수치는 각 스킬 BP에서 설정한다.")) TArray<TSubclassOf<UUnitSkillBase>> SkillClasses;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="평타의 근접/투사체 판정, 피해식, 타격 시점, 투사체 외형. 액티브/패시브 설정과 별개다.")) FUnitBasicAttackDefinition BasicAttack;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="몸체 메시, 머티리얼, 전체 외형 보정과 양손 무기/소켓 설정.")) FUnitVisualDefinition Visuals;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ToolTip="공통 AnimBP와 대기/이동/평타/사망/소환 모션. 스킬 몽타주는 스킬 BP에서 설정한다.")) FUnitAnimationDefinition Animations;
    // 개별 스킬 연출이 명확한 유닛은 공통 반짝임만 끌 수 있다. 기존 행은 켠 상태를 유지한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(DisplayName="Play Common Skill Cast Effect", ToolTip="액티브 시전 시작에 BP_UnitBase의 공통 SkillCastEffect(노란 반짝임)를 재생한다. 끄더라도 스킬 BP의 개별 이펙트·소리·무기 발광과 피해 판정은 유지한다."))
    bool bPlayCommonSkillCastEffect = true;
};
