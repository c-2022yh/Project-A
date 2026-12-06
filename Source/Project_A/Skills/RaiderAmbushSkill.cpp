#include "RaiderAmbushSkill.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"

FUnitSkillDefinition URaiderAmbushSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("RaiderAmbush");
    Config.Trigger = EUnitTrigger::ManaFull;
    Config.CastSeconds = FMath::IsFinite(CastSeconds) ? FMath::Max(0.01f, CastSeconds) : 0.01f;
    Config.CastMontage = CastMontage;

    FUnitSkillEffect& Damage = Config.Effects.AddDefaulted_GetRef();
    Damage.Kind = EUnitEffectKind::Damage;
    Damage.DamageType = EUnitDamageType::Physical;
    Damage.AttackDamageRatio = FMath::IsFinite(AttackDamageRatio) ? FMath::Max(0.f, AttackDamageRatio) : 0.f;
    return Config;
}

ABattleUnitBase* URaiderAmbushSkill::SelectTarget_Implementation() const
{
    if (!IsValid(OwnerUnit) || !IsValid(OwnerUnit->BoardManager)) return nullptr;
    const ABoardManager* Board = OwnerUnit->BoardManager;
    ABattleUnitBase* Best = nullptr;
    int32 BestDistance = MAX_int32;
    for (ABattleUnitBase* Unit : Board->GetUnitsOnBoard())
    {
        if (!OwnerUnit->IsEnemyAttackTarget(Unit) || (Best && Unit->CurrentHP > Best->CurrentHP)
            || !Board->FindCombatLandingTile(OwnerUnit, Unit)) continue;

        // 체력 수치가 같으면 가까운 적을 우선한다. 거리도 같으면 보드 순서를 유지한다.
        const int32 Distance = ABattleUnitBase::HexDistance(OwnerUnit->CurrentTile, Unit->CurrentTile);
        if (!Best || Unit->CurrentHP < Best->CurrentHP || Distance < BestDistance)
        {
            Best = Unit;
            BestDistance = Distance;
        }
    }
    return Best;
}

ABattleUnitBase* URaiderAmbushSkill::ResolveArrivalTarget(ABattleUnitBase* Target) const
{
    return IsValid(OwnerUnit) && IsValid(OwnerUnit->BoardManager) && OwnerUnit->IsEnemyAttackTarget(Target)
        && OwnerUnit->BoardManager->FindCombatLandingTile(OwnerUnit, Target) ? Target : nullptr;
}

void URaiderAmbushSkill::Execute_Implementation(ABattleUnitBase* Target, int32 ActionId)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !OwnerUnit->IsAlive()
        || OwnerUnit->ActionState != EUnitActionState::Casting || OwnerUnit->ActiveActionId != ActionId
        || ActionId <= 0 || ActionId == LastArrivalActionId) return;
    Target = ResolveArrivalTarget(Target);
    if (!Target) return;
    LastArrivalActionId = ActionId;
    DeparturePosition = OwnerUnit->GetActorLocation();
    ABoardTile* PlannedTile = OwnerUnit->BoardManager->FindCombatLandingTile(OwnerUnit, Target);
    if (!IsValid(PlannedTile)) return;
    const FVector PlannedPosition = PlannedTile->GetSurfaceLocation() + FVector(0, 0, 1.f);
    PresentMovement(DeparturePosition, PlannedPosition, true, false);
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || OwnerUnit->ActiveActionId != ActionId) return;

    const float Delay = FMath::IsFinite(VanishSeconds) ? FMath::Max(0.f, VanishSeconds) : 0.f;
    if (Delay > 0.f)
    {
        OwnerUnit->HoldSkillActionFor(this, ActionId, Delay);
        if (!OwnerUnit->BeginSkillVanish(ActionId)) return;
        PendingTarget = Target; PendingActionId = ActionId; PendingSeconds = Delay;
        PendingPhase = EPendingAmbush::Vanish;
    }
    else Arrive(Target, ActionId, 0.f);
}

void URaiderAmbushSkill::Arrive(ABattleUnitBase* Target, int32 ActionId, float ElapsedAdvance)
{
    ABattleUnitBase* Raider = OwnerUnit;
    if (!IsValid(Raider) || !Raider->bInCombat || !Raider->IsAlive() || Raider->ActiveActionId != ActionId) return;
    Target = ResolveArrivalTarget(Target);
    const bool bLanded = Target && Raider->BoardManager->TryCombatLanding(Raider, Target, ActionId);
    Raider->EndSkillVanish(ActionId);
    // 착지 실패 시에도 원래 위치로 재등장하되 피해는 주지 않는다.
    if (!IsValid(Raider) || !Raider->bInCombat || !Raider->IsAlive() || Raider->ActiveActionId != ActionId) return;
    PresentMovement(DeparturePosition, Raider->GetActorLocation(), false, true);
    if (!bLanded || !Raider->IsEnemyTarget(Target)
        || ABattleUnitBase::HexDistance(Raider->CurrentTile, Target->CurrentTile) != 1) return;
    FVector Direction = Target->GetActorLocation() - Raider->GetActorLocation();
    Direction.Z = 0.f;
    if (!Direction.IsNearlyZero()) Raider->SetActorRotation(Direction.Rotation());
    if (Raider->ActiveActionId != ActionId || !Raider->bInCombat) return;
    Raider->CurrentTarget = Target;
    const float Delay = FMath::IsFinite(ArrivalAttackSeconds) ? FMath::Max(0.f, ArrivalAttackSeconds) : 0.f;
    float AnimationSeconds = 0.f;
    if (ArrivalAttackMontage)
        if (UAnimInstance* Anim = Raider->Body->GetAnimInstance()) AnimationSeconds = Anim->Montage_Play(ArrivalAttackMontage, 1.f);
    if (Raider->ActiveActionId != ActionId || !Raider->bInCombat) return;
    // TickRuntime은 TickAction보다 먼저 호출되므로 이번 프레임 시간도 포함한다.
    Raider->HoldSkillActionFor(this, ActionId, ElapsedAdvance + FMath::Max(Delay, AnimationSeconds));
    if (Delay <= 0.f) ApplyArrivalHit(Target, ActionId);
    else
    {
        PendingTarget = Target; PendingActionId = ActionId; PendingSeconds = Delay;
        PendingPhase = EPendingAmbush::Hit;
    }
}

void URaiderAmbushSkill::ApplyArrivalHit(ABattleUnitBase* Target, int32 ActionId)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !OwnerUnit->IsAlive() || OwnerUnit->ActiveActionId != ActionId
        || !OwnerUnit->IsEnemyTarget(Target) || ABattleUnitBase::HexDistance(OwnerUnit->CurrentTile, Target->CurrentTile) != 1) return;
    Super::Execute_Implementation(Target, ActionId);
}

void URaiderAmbushSkill::TickRuntime(float DeltaSeconds)
{
    if (PendingActionId <= 0) return;
    if (!IsValid(OwnerUnit) || OwnerUnit->ActiveActionId != PendingActionId || !OwnerUnit->bInCombat || !OwnerUnit->IsAlive())
    { ClearExecution(); return; }
    PendingSeconds -= DeltaSeconds;
    if (PendingSeconds > UE_SMALL_NUMBER) return;
    ABattleUnitBase* Target = PendingTarget.Get();
    const int32 Id = PendingActionId;
    const EPendingAmbush Phase = PendingPhase;
    PendingTarget.Reset(); PendingActionId = 0; PendingPhase = EPendingAmbush::None;
    if (Phase == EPendingAmbush::Vanish) Arrive(Target, Id, DeltaSeconds);
    else if (Phase == EPendingAmbush::Hit) ApplyArrivalHit(Target, Id);
}

void URaiderAmbushSkill::ClearExecution()
{
    if (IsValid(OwnerUnit)) OwnerUnit->EndSkillVanish(PendingActionId);
    PendingTarget.Reset(); PendingActionId = LastArrivalActionId = 0; PendingSeconds = 0.f;
    PendingPhase = EPendingAmbush::None;
    Super::ClearExecution();
}
