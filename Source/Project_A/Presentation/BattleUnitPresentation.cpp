#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"

bool ABattleUnitBase::BeginSkillVanish(int32 ActionId)
{
    if (!bInCombat || !IsAlive() || ActionState != EUnitActionState::Casting || ActiveActionId != ActionId || ActionId <= 0) return false;
    EndSkillVanish();
    VanishActionId = ActionId;
    for (USceneComponent* Part : {static_cast<USceneComponent*>(Body.Get()), static_cast<USceneComponent*>(MainHand.Get()),
        static_cast<USceneComponent*>(OffHand.Get()), static_cast<USceneComponent*>(StatusWidget.Get())})
        if (IsValid(Part))
        {
            FVanishedPart Saved;
            Saved.Component = Part;
            Saved.bWasHidden = Part->bHiddenInGame != 0;
            VanishedParts.Add(Saved);
            // Actor 전체를 숨기지 않아 월드에 생성한 출발 이펙트는 그대로 보인다.
            Part->SetHiddenInGame(true, false);
        }
    return true;
}

void ABattleUnitBase::EndSkillVanish(int32 ActionId)
{
    if (ActionId > 0 && ActionId != VanishActionId) return;
    VanishActionId = 0;
    for (const FVanishedPart& Saved : VanishedParts)
        if (USceneComponent* Part = Saved.Component.Get()) Part->SetHiddenInGame(Saved.bWasHidden, false);
    VanishedParts.Reset();
}

bool ABattleUnitBase::HasSkillPresentationState(FName EffectId, ESkillVisualState Kind, const UUnitSkillBase* SourceSkill) const
{
    if (!bInCombat || !IsAlive()) return false;
    switch (Kind)
    {
        case ESkillVisualState::Shield:
            return Shields.ContainsByPredicate([&](const FUnitShield& S) { return S.EffectId == EffectId && S.Amount > 0.f && S.RemainingSeconds > 0.f; });
        case ESkillVisualState::Modifier:
        {
            const FName StunPart(*(EffectId.ToString() + TEXT(".Stun")));
            return ActiveModifiers.ContainsByPredicate([&](const FUnitTimedModifier& E)
            { return (E.EffectId == EffectId || E.EffectId == StunPart) && E.RemainingSeconds > 0.f; });
        }
        case ESkillVisualState::Periodic:
        {
            const FPeriodicEffect* Effect = PeriodicEffects.Find(EffectId);
            return Effect && Effect->RemainingSeconds > 0.0;
        }
        case ESkillVisualState::ArmedAttack: return HasArmedBasicAttack(SourceSkill);
        case ESkillVisualState::BasicAttackReady:
            return IsValid(SourceSkill) && SourceSkill->OwnerUnit==this && SourceSkill->Settings.SkillId==EffectId
                && SourceSkill->IsBasicAttackPresentationReady();
        case ESkillVisualState::CastingUntilImpact:
            return SourceSkill && ActionState == EUnitActionState::Casting && !bActionCommitted
                && SkillInstances.IsValidIndex(ActiveSkillIndex) && SkillInstances[ActiveSkillIndex] == SourceSkill;
        default: return false;
    }
}

bool ABattleUnitBase::HoldSkillActionFor(const UUnitSkillBase* Skill, int32 ActionId, float Seconds)
{
    if (!bInCombat || !IsAlive() || ActionState != EUnitActionState::Casting || ActiveActionId != ActionId
        || !SkillInstances.IsValidIndex(ActiveSkillIndex) || SkillInstances[ActiveSkillIndex] != Skill
        || !FMath::IsFinite(Seconds) || Seconds < 0.f) return false;
    SkillActionHoldUntil = FMath::Max(SkillActionHoldUntil, ActionElapsed + Seconds);
    return true;
}
