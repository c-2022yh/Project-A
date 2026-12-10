#include "SkillPresentationComponent.h"
#include "../BattleUnitBase.h"
#include "../Skills/UnitSkill.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

USkillPresentationComponent::USkillPresentationComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

USceneComponent* USkillPresentationComponent::ResolveAnchor(ABattleUnitBase* Unit, ESkillVisualAnchor Anchor)
{
    if (!IsValid(Unit)) return nullptr;
    switch (Anchor)
    {
        case ESkillVisualAnchor::Body: return Unit->Body;
        case ESkillVisualAnchor::MainHand: return Unit->MainHand;
        case ESkillVisualAnchor::OffHand: return Unit->OffHand;
        case ESkillVisualAnchor::AutoWeapon:
            if (IsValid(Unit->MainHand) && Unit->MainHand->GetStaticMesh()) return Unit->MainHand;
            if (IsValid(Unit->OffHand) && Unit->OffHand->GetStaticMesh()) return Unit->OffHand;
            return nullptr;
        default: return Unit->GetRootComponent();
    }
}

void USkillPresentationComponent::Play(const FSkillPresentationCue& Cue, bool bSound)
{
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    USceneComponent* Anchor = ResolveAnchor(Unit, Cue.Anchor);
    // 유효한 최종 타격/회복 직후 전투가 끝나도 그 순간의 단발 연출은 남긴다.
    if (!IsValid(Unit) || !Anchor || !Cue.IsConfigured()) return;
    const FVector Position = Anchor->GetComponentTransform().TransformPosition(Cue.Offset);
    const FRotator Rotation = (Anchor->GetComponentQuat() * Cue.Rotation.Quaternion()).Rotator();
    if (Cue.bFollowUnit && Cue.Effect)
    {
        OnCueRequested.Broadcast(Cue, Position, bSound && Cue.Sound != nullptr && Cue.Volume > 0.f);
        UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(Cue.Effect, Anchor, NAME_None,
            Cue.Offset, Cue.Rotation, EAttachLocation::KeepRelativeOffset, true, true);
        if (Effect) Effect->SetRelativeScale3D(Cue.Scale);
        if (bSound && Cue.Sound) UGameplayStatics::PlaySoundAtLocation(Unit, Cue.Sound, Position, FMath::Max(0.f, Cue.Volume), FMath::Max(0.01f, Cue.Pitch));
    }
    else PlayAt(Cue, Anchor->GetComponentLocation(), Anchor->GetComponentRotation(), bSound);
}

UNiagaraComponent* USkillPresentationComponent::PlayAt(const FSkillPresentationCue& Cue, const FVector& Position,
    const FRotator& Direction, bool bSound, bool bAutoDestroy, bool bActivateImmediately)
{
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    if (!IsValid(Unit)) return nullptr;
    const FVector Location = Position + Direction.RotateVector(Cue.Offset);
    if (Cue.IsConfigured()) OnCueRequested.Broadcast(Cue, Location, bSound && Cue.Sound != nullptr && Cue.Volume > 0.f);
    if (bSound && Cue.Sound) UGameplayStatics::PlaySoundAtLocation(Unit, Cue.Sound, Location,
        FMath::Max(0.f, Cue.Volume), FMath::Max(0.01f, Cue.Pitch));
    return Cue.Effect ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(Unit, Cue.Effect, Location,
        (Direction.Quaternion() * Cue.Rotation.Quaternion()).Rotator(), Cue.Scale, bAutoDestroy, bActivateImmediately) : nullptr;
}

void USkillPresentationComponent::Track(FName EffectId, ESkillVisualState Kind, UUnitSkillBase* Source, const FSkillStatePresentation& Settings)
{
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    if (!Settings.IsConfigured() || !IsValid(Unit) || !Unit->HasSkillPresentationState(EffectId, Kind, Source)) return;
    const FName Key(*FString::Printf(TEXT("%d:%s"), int32(Kind), *EffectId.ToString()));
    // 같은 효과의 갱신은 표시를 다시 만들지 않는다. 여러 시전자가 걸어도 대상에는 하나만 남는다.
    if (States.Contains(Key)) return;
    FTrackedSkillVisual State; State.EffectId = EffectId; State.Kind = Kind; State.Source = Source; State.Settings = Settings;
    if (Settings.Loop.Effect)
        if (USceneComponent* Anchor = ResolveAnchor(Unit, Settings.Loop.Anchor))
        {
            State.Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(Settings.Loop.Effect, Anchor, NAME_None,
                Settings.Loop.Offset, Settings.Loop.Rotation, EAttachLocation::KeepRelativeOffset, false, true);
            if (State.Effect) State.Effect->SetRelativeScale3D(Settings.Loop.Scale);
        }
    States.Add(Key, MoveTemp(State));
    RefreshGlows();
}

void USkillPresentationComponent::RefreshStates()
{
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    bool bChanged = false;
    for (auto It = States.CreateIterator(); It; ++It)
        if (!IsValid(Unit) || !Unit->HasSkillPresentationState(It.Value().EffectId, It.Value().Kind, It.Value().Source.Get()))
        {
            if (IsValid(It.Value().Effect)) It.Value().Effect->DestroyComponent();
            It.RemoveCurrent(); bChanged = true;
        }
    if (bChanged) RefreshGlows();
}

void USkillPresentationComponent::RefreshForVisualChange()
{
    RefreshStates(); RefreshGlows();
}

void USkillPresentationComponent::RestoreMaterials()
{
    for (const FSkillVisualMaterial& Saved : Materials)
        if (UMeshComponent* Mesh = Saved.Mesh.Get())
            if (Saved.Dynamic && Mesh->GetMaterial(Saved.Slot) == Saved.Dynamic) Mesh->SetMaterial(Saved.Slot, Saved.Original);
    Materials.Reset();
    // 발광 MID를 먼저 되돌린 후 그 아래의 교체 재질을 복구한다.
    for (const FSkillVisualMaterial& Saved : MaterialSwaps)
        if (UMeshComponent* Mesh = Saved.Mesh.Get())
            if (Mesh->GetMaterial(Saved.Slot) == Saved.Applied) Mesh->SetMaterial(Saved.Slot, Saved.Original);
    MaterialSwaps.Reset();
}

void USkillPresentationComponent::RefreshGlows()
{
    RestoreMaterials();
    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    TMap<FString, float> Strengths;
    // 여러 상태가 몸 재질을 요청하면 상태 키 순서로 선택해 TMap 순회 순서에 따른 깜빡임을 막는다.
    TArray<FName> StateKeys;
    States.GetKeys(StateKeys);
    StateKeys.Sort(FNameLexicalLess());
    UMaterialInterface* BodyMaterial = nullptr;
    for (FName Key : StateKeys)
        if (States[Key].Settings.BodyMaterial) BodyMaterial = States[Key].Settings.BodyMaterial;
    if (UMeshComponent* BodyMesh = Cast<UMeshComponent>(ResolveAnchor(Unit, ESkillVisualAnchor::Body)))
        if (BodyMaterial && BodyMesh->GetNumMaterials() > 0)
        {
            FSkillVisualMaterial Saved;
            Saved.Mesh = BodyMesh; Saved.Slot = 0;
            Saved.Original = BodyMesh->GetMaterial(0); Saved.Applied = BodyMaterial;
            MaterialSwaps.Add(Saved);
            BodyMesh->SetMaterial(0, BodyMaterial);
        }
    for (const auto& Pair : States)
    {
        const FSkillWeaponGlow& Glow = Pair.Value.Settings.Glow;
        UMeshComponent* Mesh = Cast<UMeshComponent>(ResolveAnchor(Unit, Glow.Anchor));
        if (!Mesh || !FMath::IsFinite(Glow.Strength) || Glow.Strength <= 0.f || Glow.StrengthParameter.IsNone()) continue;
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
        {
            FSkillVisualMaterial* Saved = Materials.FindByPredicate([&](const FSkillVisualMaterial& M) { return M.Mesh.Get() == Mesh && M.Slot == Slot; });
            if (!Saved)
            {
                UMaterialInterface* Original = Mesh->GetMaterial(Slot);
                float Value = 0.f;
                if (!Original || !Original->GetScalarParameterValue(FMaterialParameterInfo(Glow.StrengthParameter), Value)) continue;
                UMaterialInterface* Parent = Original;
                while (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Parent)) Parent = Dynamic->Parent;
                if (!Parent) continue;
                FSkillVisualMaterial New; New.Mesh = Mesh; New.Slot = Slot; New.Original = Original;
                New.Dynamic = UMaterialInstanceDynamic::Create(Parent, Mesh);
                if (!New.Dynamic) continue;
                New.Dynamic->CopyMaterialUniformParameters(Original);
                Mesh->SetMaterial(Slot, New.Dynamic);
                Saved = &Materials.Add_GetRef(MoveTemp(New));
            }
            const FString Key = FString::Printf(TEXT("%u:%d:%s"), Mesh->GetUniqueID(), Slot, *Glow.StrengthParameter.ToString());
            float& Best = Strengths.FindOrAdd(Key);
            if (Glow.Strength >= Best)
            {
                Best = Glow.Strength;
                Saved->Dynamic->SetScalarParameterValue(Glow.StrengthParameter, Best);
                if (!Glow.ColorParameter.IsNone()) Saved->Dynamic->SetVectorParameterValue(Glow.ColorParameter, Glow.Color);
            }
        }
    }
}

void USkillPresentationComponent::Clear()
{
    const ABattleUnitBase* Unit = Cast<ABattleUnitBase>(GetOwner());
    const bool bFinishNaturally = IsValid(Unit) && !Unit->bInCombat && Unit->IsAlive();
    for (auto& Pair : States)
        if (IsValid(Pair.Value.Effect))
        {
            if (bFinishNaturally)
            {
                Pair.Value.Effect->SetAutoDestroy(true);
                Pair.Value.Effect->Deactivate();
            }
            else Pair.Value.Effect->DestroyComponent();
        }
    States.Reset(); RestoreMaterials();
}

void USkillPresentationComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Clear(); Super::EndPlay(Reason);
}
