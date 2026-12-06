#include "MergeMaterialVisual.h"
#include "../BattleUnitBase.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    // 연출만 압축한다. 구매/합성 처리와 실제 유닛의 모션 속도는 바꾸지 않는다.
    constexpr float MaxSpawnVisualSeconds = 0.2f;
    constexpr float MaxDeathVisualSeconds = 0.3f;
    constexpr float MaxFadeVisualSeconds = 0.2f;

    float MontageSeconds(const UAnimMontage* Montage)
    {
        if (!Montage || !FMath::IsFinite(Montage->RateScale) || FMath::Abs(Montage->RateScale) < SMALL_NUMBER) return 0.f;
        const float Seconds = Montage->GetPlayLength() / FMath::Abs(Montage->RateScale);
        return FMath::IsFinite(Seconds) ? FMath::Max(0.f, Seconds) : 0.f;
    }

    void PlayShortMontage(USkeletalMeshComponent& Mesh, UAnimMontage* Montage, float MaxSeconds)
    {
        const float OriginalSeconds = MontageSeconds(Montage);
        if (OriginalSeconds <= 0.f) return;
        Mesh.PlayAnimation(Montage, false);
        Mesh.SetPlayRate(FMath::Max(1.f, OriginalSeconds / MaxSeconds));
    }

    UMaterialInstanceDynamic* CreateIndependentMaterial(UMaterialInterface* Source, UObject* Outer)
    {
        // CreateDynamicMaterialInstance는 Source가 MID면 기존 것을 반환하므로 사용하지 않는다.
        // MID를 부모로 삼지 않고 원래 정적 부모에서 새 MID를 만든 뒤 현재 외형 값만 복사한다.
        UMaterialInterface* Parent = Source;
        while (UMaterialInstanceDynamic* DynamicParent = Cast<UMaterialInstanceDynamic>(Parent))
            Parent = DynamicParent->Parent;
        if (!Parent) return nullptr;
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Outer);
        if (Material) Material->CopyMaterialUniformParameters(Source);
        return Material;
    }
    void CaptureMaterials(const UMeshComponent& Mesh, TArray<TStrongObjectPtr<UMaterialInterface>>& Materials)
    {
        for (int32 Index = 0; Index < Mesh.GetNumMaterials(); ++Index)
            Materials.Emplace(Mesh.GetMaterial(Index));
    }

    FMergeWeaponVisualSnapshot CaptureWeapon(const UStaticMeshComponent& Weapon)
    {
        FMergeWeaponVisualSnapshot Snapshot;
        if (!Weapon.IsVisible() || !Weapon.GetStaticMesh()) return Snapshot;
        Snapshot.Mesh.Reset(Weapon.GetStaticMesh());
        Snapshot.SocketName = Weapon.GetAttachSocketName();
        Snapshot.RelativeTransform = Weapon.GetRelativeTransform();
        Snapshot.bCastShadow = Weapon.CastShadow;
        CaptureMaterials(Weapon, Snapshot.Materials);
        return Snapshot;
    }
}

AMergeMaterialVisual::AMergeMaterialVisual()
{
    PrimaryActorTick.bCanEverTick = true;
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);
    Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(SceneRoot);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    MainHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MainHand"));
    MainHand->SetupAttachment(Body);
    MainHand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OffHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OffHand"));
    OffHand->SetupAttachment(Body);
    OffHand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetActorEnableCollision(false);
}

FMergeMaterialVisualSnapshot AMergeMaterialVisual::Capture(const ABattleUnitBase& Unit)
{
    FMergeMaterialVisualSnapshot Snapshot;
    Snapshot.VisualClass = Unit.MergeMaterialVisualClass;
    Snapshot.WorldTransform = Unit.VisualRoot->GetComponentTransform();
    Snapshot.BodyTransform = Unit.Body->GetRelativeTransform();
    Snapshot.BodyMesh.Reset(Unit.Body->GetSkeletalMeshAsset());
    Snapshot.DeathMontage.Reset(Unit.Definition.Animations.DeathMontage);
    Snapshot.SpawnMontage.Reset(Unit.Definition.Animations.SpawnMontage);
    Snapshot.IdleAnimation.Reset(Unit.Definition.Animations.IdleAnimation);
    Snapshot.bCastShadow = Unit.Body->CastShadow;
    CaptureMaterials(*Unit.Body, Snapshot.BodyMaterials);
    Snapshot.MainHand = CaptureWeapon(*Unit.MainHand);
    Snapshot.OffHand = CaptureWeapon(*Unit.OffHand);
    return Snapshot;
}

float AMergeMaterialVisual::GetSpawnSeconds(const FMergeMaterialVisualSnapshot& Snapshot)
{
    return FMath::Min(MontageSeconds(Snapshot.SpawnMontage.Get()), MaxSpawnVisualSeconds);
}

void AMergeMaterialVisual::InitializeVisual(const FMergeMaterialVisualSnapshot& Snapshot)
{
    if (!Snapshot.BodyMesh.Get()) { Destroy(); return; }
    SetActorTransform(Snapshot.WorldTransform);
    Body->SetRelativeTransform(Snapshot.BodyTransform);
    Body->SetSkeletalMesh(Snapshot.BodyMesh.Get());
    Body->SetCastShadow(Snapshot.bCastShadow);
    for (int32 Index = 0; Index < Snapshot.BodyMaterials.Num(); ++Index)
        Body->SetMaterial(Index, Snapshot.BodyMaterials[Index].Get());

    const auto ApplyWeapon = [this](UStaticMeshComponent& Weapon, const FMergeWeaponVisualSnapshot& Visual)
    {
        Weapon.AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Visual.SocketName);
        Weapon.SetRelativeTransform(Visual.RelativeTransform);
        Weapon.SetStaticMesh(Visual.Mesh.Get());
        Weapon.SetCastShadow(Visual.bCastShadow);
        for (int32 Index = 0; Index < Visual.Materials.Num(); ++Index)
            Weapon.SetMaterial(Index, Visual.Materials[Index].Get());
    };
    ApplyWeapon(*MainHand, Snapshot.MainHand);
    ApplyWeapon(*OffHand, Snapshot.OffHand);

    FadeMaterials.Reset();
    int32 UnsupportedMaterials = 0;
    for (UMeshComponent* Mesh : {static_cast<UMeshComponent*>(Body.Get()), static_cast<UMeshComponent*>(MainHand.Get()), static_cast<UMeshComponent*>(OffHand.Get())})
    {
        for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
        {
            UMaterialInterface* Material = Mesh->GetMaterial(Index);
            if (!Material) continue;
            float Opacity = 1.f;
            if (!Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("UnitOpacity")), Opacity))
            {
                ++UnsupportedMaterials;
                continue;
            }
            // 재료와 별도의 MID를 만들어 결과 2성이나 살아 있는 유닛이 함께 투명해지지 않게 한다.
            if (UMaterialInstanceDynamic* Dynamic = CreateIndependentMaterial(Material, this))
            {
                Mesh->SetMaterial(Index, Dynamic);
                Dynamic->SetScalarParameterValue(TEXT("UnitOpacity"), 1.f);
                FadeMaterials.Add(Dynamic);
            }
        }
    }
    if (UnsupportedMaterials > 0)
        UE_LOG(LogTemp, Warning, TEXT("MERGE_MATERIAL_VISUAL: %d material slots lack UnitOpacity; these parts disappear at the end without fading. Mesh=%s"), UnsupportedMaterials, *GetNameSafe(Snapshot.BodyMesh.Get()));

    PendingDeathMontage = DeathMontageOverride ? DeathMontageOverride.Get() : Snapshot.DeathMontage.Get();
    const float AnimationSeconds = FMath::Min(MontageSeconds(PendingDeathMontage), MaxDeathVisualSeconds);
    ActiveFadeSeconds = FMath::IsFinite(FadeSeconds) ? FMath::Clamp(FadeSeconds, 0.01f, MaxFadeVisualSeconds) : MaxFadeVisualSeconds;
    FadeStart = FMath::Max(0.f, AnimationSeconds - ActiveFadeSeconds);
    DeathDelay = FMath::IsFinite(Snapshot.DeathDelaySeconds) ? FMath::Max(0.f, Snapshot.DeathDelaySeconds) : 0.f;
    ResultUnit = Snapshot.ResultUnit;
    bRequiresResult = ResultUnit.IsValid();
    Elapsed = 0.f;
    bActive = true;
    bDeathStarted = false;
    if (DeathDelay > 0.f)
    {
        if (Snapshot.bPlaySpawnAnimation && Snapshot.SpawnMontage.Get())
            PlayShortMontage(*Body, Snapshot.SpawnMontage.Get(), MaxSpawnVisualSeconds);
        else if (Snapshot.IdleAnimation.Get())
            Body->PlayAnimation(Snapshot.IdleAnimation.Get(), true);
    }
    else StartDeathAnimation();
    SetLifeSpan(DeathDelay + FadeStart + ActiveFadeSeconds + 0.1f);
}

void AMergeMaterialVisual::StartDeathAnimation()
{
    bDeathStarted = true;
    // 실제 유닛용 AnimBP를 실행하지 않는다. 게임 상태는 이미 합성 완료된 상태다.
    if (PendingDeathMontage) PlayShortMontage(*Body, PendingDeathMontage, MaxDeathVisualSeconds);
    else Body->Stop();
}

void AMergeMaterialVisual::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bActive) return;
    ABattleUnitBase* Result = ResultUnit.Get();
    if (bRequiresResult && (!IsValid(Result) || !Result->IsAlive() || Result->bInCombat || Result->StarLevel != 2))
    {
        Destroy();
        return;
    }
    Elapsed += FMath::Max(0.f, DeltaSeconds);
    if (Elapsed < DeathDelay) return;
    if (!bDeathStarted) StartDeathAnimation();
    const float Opacity = FMath::Clamp(1.f - (Elapsed - DeathDelay - FadeStart) / ActiveFadeSeconds, 0.f, 1.f);
    for (UMaterialInstanceDynamic* Material : FadeMaterials)
        if (IsValid(Material)) Material->SetScalarParameterValue(TEXT("UnitOpacity"), Opacity);
    if (Opacity <= 0.f) Destroy();
}
