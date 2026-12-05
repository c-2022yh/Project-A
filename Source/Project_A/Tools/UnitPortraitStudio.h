#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "UnitPortraitStudio.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UDirectionalLightComponent;
class UTextureRenderTarget2D;
class UAnimSequence;

// 에디터 전용 촬영 도구. 전투/상점 생성 경로와 DT 원본을 변경하지 않는다.
UCLASS(NotBlueprintable)
class PROJECT_A_API AUnitPortraitStudio : public AActor
{
    GENERATED_BODY()
public:
    AUnitPortraitStudio();
    virtual bool IsEditorOnly() const override { return true; }
    virtual void OnConstruction(const FTransform& Transform) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Unit") FDataTableRowHandle UnitRow;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Pose") TObjectPtr<UAnimSequence> PoseAnimation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Pose", meta=(ClampMin="0", Units="s")) float PoseSeconds = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera", meta=(ClampMin="1")) float CameraDistance = 360.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera") float CameraYaw = 90.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera") float CameraElevation = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera", meta=(ClampMin="5", ClampMax="120")) float FieldOfView = 35.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera", meta=(ClampMin="0", ClampMax="1")) float FocusHeight = 0.72f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Camera") FVector AimOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Lighting", meta=(ClampMin="0")) float KeyIntensity = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Lighting", meta=(ClampMin="0")) float FillIntensity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Lighting", meta=(ClampMin="0")) float RimIntensity = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Export", meta=(ClampMin="64", ClampMax="4096")) int32 Resolution = 1024;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Export") FString OutputDirectory = TEXT("Saved/UnitPortraits");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Export") bool bOverwriteExisting = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portrait|Batch") TArray<FName> BatchRows;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Portrait|Components") TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Portrait|Components") TObjectPtr<UStaticMeshComponent> MainHand;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Portrait|Components") TObjectPtr<UStaticMeshComponent> OffHand;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Portrait|Components") TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Portrait|Preview") TObjectPtr<UTextureRenderTarget2D> PreviewTarget;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Portrait|Status") FString LastError;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Portrait|Status") FString LastExportPath;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Portrait|Status") TArray<FString> BatchResults;

    UFUNCTION(CallInEditor, BlueprintCallable, Category="Portrait|Actions") void RefreshPreview();
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Portrait|Actions") void OpenPreview();
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Portrait|Actions") void ExportPNG();
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Portrait|Actions") void ExportBatch();
private:
    UPROPERTY() TObjectPtr<USceneComponent> ModelRoot;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> KeyLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> FillLight;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> RimLight;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> AlphaTarget;
    bool BuildPreview();
    void CaptureColor();
};
