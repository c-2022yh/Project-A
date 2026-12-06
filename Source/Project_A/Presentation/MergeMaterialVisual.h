#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/StrongObjectPtr.h"
#include "MergeMaterialVisual.generated.h"

class ABattleUnitBase;
class USkeletalMesh;
class UStaticMesh;
class UAnimMontage;
class UAnimSequence;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USceneComponent;

// 실제 재료 Actor가 제거된 뒤에도 외형 에셋만 안전하게 유지한다. 게임 상태는 복사하지 않는다.
struct FMergeWeaponVisualSnapshot
{
    TStrongObjectPtr<UStaticMesh> Mesh;
    TArray<TStrongObjectPtr<UMaterialInterface>> Materials;
    FName SocketName;
    FTransform RelativeTransform = FTransform::Identity;
    bool bCastShadow = true;
};

struct FMergeMaterialVisualSnapshot
{
    TSubclassOf<class AMergeMaterialVisual> VisualClass;
    TStrongObjectPtr<USkeletalMesh> BodyMesh;
    TArray<TStrongObjectPtr<UMaterialInterface>> BodyMaterials;
    TStrongObjectPtr<UAnimMontage> DeathMontage;
    TStrongObjectPtr<UAnimMontage> SpawnMontage;
    TStrongObjectPtr<UAnimSequence> IdleAnimation;
    TWeakObjectPtr<ABattleUnitBase> ResultUnit;
    float DeathDelaySeconds = 0.f;
    bool bPlaySpawnAnimation = false;
    FTransform WorldTransform = FTransform::Identity;
    FTransform BodyTransform = FTransform::Identity;
    FMergeWeaponVisualSnapshot MainHand;
    FMergeWeaponVisualSnapshot OffHand;
    bool bCastShadow = true;
};

// 합성으로 사라지는 1성의 외형 전용 Actor. 로스터/보드/체력바/AnimBP 이벤트에 참여하지 않는다.
UCLASS(Blueprintable)
class PROJECT_A_API AMergeMaterialVisual : public AActor
{
    GENERATED_BODY()
public:
    AMergeMaterialVisual();
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Merge Visual") TObjectPtr<USceneComponent> SceneRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Merge Visual") TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Merge Visual") TObjectPtr<UStaticMeshComponent> MainHand;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Merge Visual") TObjectPtr<UStaticMeshComponent> OffHand;
    // 비워두면 재료 유닛 DT의 Death Montage를 사용한다. BP 자식에서 합성 전용 모션으로 교체 가능하다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Merge Visual") TObjectPtr<UAnimMontage> DeathMontageOverride;
    // 사망 모션의 마지막 구간과 겹쳐 페이드한다. 모션이 없으면 즉시 페이드한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Merge Visual", meta=(ClampMin="0.01")) float FadeSeconds = 0.5f;

    static FMergeMaterialVisualSnapshot Capture(const ABattleUnitBase& Unit);
    static float GetSpawnSeconds(const FMergeMaterialVisualSnapshot& Snapshot);
    void InitializeVisual(const FMergeMaterialVisualSnapshot& Snapshot);

private:
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FadeMaterials;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> PendingDeathMontage;
    TWeakObjectPtr<ABattleUnitBase> ResultUnit;
    float Elapsed = 0.f;
    float DeathDelay = 0.f;
    float FadeStart = 0.f;
    float ActiveFadeSeconds = 0.5f;
    bool bActive = false;
    bool bDeathStarted = false;
    bool bRequiresResult = false;
    void StartDeathAnimation();
};
