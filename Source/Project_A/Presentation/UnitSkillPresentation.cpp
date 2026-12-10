#include "../Skills/UnitSkill.h"
#include "../BattleUnitBase.h"
#include "SkillPresentationComponent.h"
#include "NiagaraComponent.h"

namespace
{
    uint64 TargetActionKey(const ABattleUnitBase* Target, int32 ActionId)
    {
        return (uint64(uint32(ActionId)) << 32) | Target->GetUniqueID();
    }
}

void UUnitSkillBase::PresentCastStart()
{
    if (IsValid(OwnerUnit) && OwnerUnit->bInCombat && OwnerUnit->IsAlive() && OwnerUnit->SkillPresentation)
    {
        const FUnitSkillPresentation Style = GetActionPresentation(OwnerUnit->ActiveActionId);
        OwnerUnit->SkillPresentation->Play(Style.CastStart);
    }
}

void UUnitSkillBase::PresentRelease(int32 ActionId)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !OwnerUnit->SkillPresentation || PresentedReleases.Contains(ActionId)) return;
    const FUnitSkillPresentation Style = GetActionPresentation(ActionId);
    PresentedReleases.Add(ActionId); OwnerUnit->SkillPresentation->Play(Style.Release);
}

void UUnitSkillBase::PresentImpact(ABattleUnitBase* Target, int32 ActionId)
{
    if (!IsValid(Target) || !Target->SkillPresentation || PresentedImpacts.Contains(TargetActionKey(Target, ActionId))) return;
    PresentedImpacts.Add(TargetActionKey(Target, ActionId));
    const FUnitSkillPresentation Style = GetActionPresentation(ActionId);
    const bool bSound = !AreaImpactSounds.Contains(ActionId)
        && (!Style.bImpactSoundOncePerAction || !ImpactSounds.Contains(ActionId));
    if (bSound) ImpactSounds.Add(ActionId);
    Target->SkillPresentation->Play(Style.Impact, bSound);
}

void UUnitSkillBase::PresentState(ABattleUnitBase* Target, FName EffectId, ESkillVisualState Kind, int32 ActionId)
{
    if (!IsValid(Target) || !Target->SkillPresentation || !Target->HasSkillPresentationState(EffectId, Kind, this)) return;
    const FUnitSkillPresentation Style = GetActionPresentation(ActionId);
    Target->SkillPresentation->Track(EffectId, Kind, this, Style.State);
    const uint64 Key = TargetActionKey(Target, ActionId);
    if (PresentedApplications.Contains(Key)) return;
    PresentedApplications.Add(Key);
    const bool bSound = !Style.bAppliedSoundOncePerAction || !AppliedSounds.Contains(ActionId);
    if (bSound) AppliedSounds.Add(ActionId);
    Target->SkillPresentation->Play(Style.Applied, bSound);
}

void UUnitSkillBase::PresentHealing(ABattleUnitBase* Target, float Actual, bool bSound)
{
    if (Actual > 0.f && IsValid(Target) && Target->SkillPresentation) Target->SkillPresentation->Play(Presentation.Healing, bSound);
}

void UUnitSkillBase::PresentMovement(const FVector& From, const FVector& To, bool bDeparture, bool bArrival)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->SkillPresentation) return;
    // 제자리 급습도 그림자로 사라졌다 나타나는 연출을 재생한다.
    // 이동 방향이 없을 때는 시전자 방향을 사용해 로컬 오프셋도 유지한다.
    const FRotator Rotation = From.Equals(To, 0.1f) ? OwnerUnit->GetActorRotation() : (To - From).Rotation();
    for (const auto& Cue : {TPair<const FSkillPresentationCue*, FVector>(&Presentation.MoveStart, From),
        TPair<const FSkillPresentationCue*, FVector>(&Presentation.MoveEnd, To)})
    {
        if ((Cue.Key == &Presentation.MoveStart && !bDeparture) || (Cue.Key == &Presentation.MoveEnd && !bArrival)) continue;
        if (UNiagaraComponent* System = OwnerUnit->SkillPresentation->PlayAt(*Cue.Key, Cue.Value, Rotation))
        {
            System->SetVariableVec3(TEXT("User.MoveStart"), From);
            System->SetVariableVec3(TEXT("User.MoveEnd"), To);
        }
    }
}

UNiagaraComponent* UUnitSkillBase::CreateAreaPreview(const FVector& Position, float Delay, bool bSound)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->SkillPresentation) return nullptr;
    const FUnitSkillPresentation Style = GetActionPresentation(OwnerUnit->ActiveActionId);
    UNiagaraComponent* Effect = OwnerUnit->SkillPresentation->PlayAt(Style.AreaPreview, Position, FRotator::ZeroRotator, bSound, false);
    if (Effect) Effect->SetVariableFloat(TEXT("User.Duration"), Delay);
    return Effect;
}

void UUnitSkillBase::PresentAreaImpact(const FVector& Position, int32 ActionId, const FRotator& Direction)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->SkillPresentation || PresentedAreas.Contains(ActionId)) return;
    PresentedAreas.Add(ActionId);
    // 중앙에서 한 번 재생한 뒤 대상마다 충격음을 겹쳐 재생하지 않는다.
    FUnitSkillPresentation Style = GetActionPresentation(ActionId);
    if (Style.AreaImpact.Sound && Style.AreaImpact.Volume > 0.f) AreaImpactSounds.Add(ActionId);
    // 유성의 통합 NS는 이미 시작했다. 착탄 시에는 소리만 재생한다.
    if (EarlyAreaVisuals.Contains(ActionId)) Style.AreaImpact.Effect = nullptr;
    OwnerUnit->SkillPresentation->PlayAt(Style.AreaImpact, Position, Direction);
}

void UUnitSkillBase::StartAreaImpactVisual(const FVector& Position, int32 ActionId, float Delay)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !OwnerUnit->SkillPresentation || EarlyAreaVisuals.Contains(ActionId)) return;
    FSkillPresentationCue Cue = GetActionPresentation(ActionId).AreaImpact;
    if (!Cue.Effect) return;
    Cue.Sound = nullptr;
    EarlyAreaVisuals.Add(ActionId, nullptr);
    UNiagaraComponent* Effect = OwnerUnit->SkillPresentation->PlayAt(Cue, Position, FRotator::ZeroRotator, false, true, false);
    // 요청 콜백에서 전투가 끝났다면 뒤늦게 생긴 연출도 남기지 않는다.
    if (!OwnerUnit->bInCombat || !EarlyAreaVisuals.Contains(ActionId))
    { if (IsValid(Effect)) Effect->DestroyComponent(); return; }
    EarlyAreaVisuals[ActionId] = Effect;
    if (Effect)
    {
        Effect->SetVariableFloat(TEXT("User.Duration"), Delay);
        Effect->Activate(true);
    }
}

void UUnitSkillBase::ClearAreaImpactVisuals()
{
    const bool bFinishNaturally = IsValid(OwnerUnit) && !OwnerUnit->bInCombat;
    for (const auto& Pair : EarlyAreaVisuals)
        if (IsValid(Pair.Value))
        {
            // Already-released one-shot visuals finish independently of combat damage and timers.
            if (bFinishNaturally) Pair.Value->SetAutoDestroy(true);
            else Pair.Value->DestroyComponent();
        }
    EarlyAreaVisuals.Reset();
}
