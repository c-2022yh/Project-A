#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkillPresentationTypes.h"
#include "SkillPresentationComponent.generated.h"

class ABattleUnitBase;
class UUnitSkillBase;
class UNiagaraComponent;
class UMeshComponent;
class USceneComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
DECLARE_MULTICAST_DELEGATE_ThreeParams(FSkillCueRequested, const FSkillPresentationCue&, const FVector&, bool);

USTRUCT()
struct FTrackedSkillVisual
{
    GENERATED_BODY()
    UPROPERTY() FSkillStatePresentation Settings;
    UPROPERTY() TObjectPtr<UNiagaraComponent> Effect = nullptr;
    UPROPERTY() TWeakObjectPtr<UUnitSkillBase> Source;
    FName EffectId;
    ESkillVisualState Kind = ESkillVisualState::Modifier;
};

USTRUCT()
struct FSkillVisualMaterial
{
    GENERATED_BODY()
    UPROPERTY() TWeakObjectPtr<UMeshComponent> Mesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> Original = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Dynamic = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> Applied = nullptr;
    int32 Slot = 0;
};

// 판정은 Unit/Skill이 소유한다. 이 컴포넌트는 표시와 원상복구만 담당한다.
UCLASS()
class PROJECT_A_API USkillPresentationComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    USkillPresentationComponent();
    // 검증/디버깅용 요청 알림이다. 렌더링/오디오 장치의 실제 재생 완료를 뜻하지 않는다.
    FSkillCueRequested OnCueRequested;
    void Play(const FSkillPresentationCue& Cue, bool bSound = true);
    UNiagaraComponent* PlayAt(const FSkillPresentationCue& Cue, const FVector& Position,
        const FRotator& Direction, bool bSound = true, bool bAutoDestroy = true, bool bActivateImmediately = true);
    void Track(FName EffectId, ESkillVisualState Kind, UUnitSkillBase* Source, const FSkillStatePresentation& Settings);
    void RefreshStates();
    void RefreshForVisualChange();
    void Clear();
    UFUNCTION(BlueprintPure, Category="Unit|Presentation") int32 GetActiveStateVisualCount() const { return States.Num(); }
    static USceneComponent* ResolveAnchor(ABattleUnitBase* Unit, ESkillVisualAnchor Anchor);
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TMap<FName, FTrackedSkillVisual> States;
    UPROPERTY(Transient) TArray<FSkillVisualMaterial> Materials;
    UPROPERTY(Transient) TArray<FSkillVisualMaterial> MaterialSwaps;
    void RestoreMaterials();
    void RefreshGlows();
};
