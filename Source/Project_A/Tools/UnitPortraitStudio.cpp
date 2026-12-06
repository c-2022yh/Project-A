#include "UnitPortraitStudio.h"
#include "../UnitTypes.h"
#include "Animation/AnimSequence.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "ShaderCompilerCore.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#if WITH_EDITOR
#include "Editor.h"
#include "AssetCompilingManager.h"
#include "Subsystems/AssetEditorSubsystem.h"
#endif

AUnitPortraitStudio::AUnitPortraitStudio()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("StudioRoot"));
    ModelRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ModelRoot")); ModelRoot->SetupAttachment(RootComponent);
    Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PortraitBody")); Body->SetupAttachment(ModelRoot);
    MainHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortraitMainHand")); MainHand->SetupAttachment(Body);
    OffHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortraitOffHand")); OffHand->SetupAttachment(Body);
    for (UPrimitiveComponent* Part : {static_cast<UPrimitiveComponent*>(Body.Get()), static_cast<UPrimitiveComponent*>(MainHand.Get()), static_cast<UPrimitiveComponent*>(OffHand.Get())})
    {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetLightingChannels(false, true, false);
        Part->SetCastShadow(false);
    }
    Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PortraitCamera")); Capture->SetupAttachment(RootComponent);
    Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetAtmosphere(false); Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetSkyLighting(false);
    Capture->ShowFlags.SetTemporalAA(false); Capture->ShowFlags.SetMotionBlur(false); Capture->ShowFlags.SetBloom(false);
    Capture->ShowOnlyComponent(Body); Capture->ShowOnlyComponent(MainHand); Capture->ShowOnlyComponent(OffHand);
    Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
    Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
    Capture->PostProcessSettings.AutoExposureMinBrightness = Capture->PostProcessSettings.AutoExposureMaxBrightness = 1.f;
    KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PortraitKey")); KeyLight->SetupAttachment(RootComponent);
    FillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PortraitFill")); FillLight->SetupAttachment(RootComponent);
    RimLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PortraitRim")); RimLight->SetupAttachment(RootComponent);
    KeyLight->SetRelativeRotation(FRotator(-30, -45, 0));
    FillLight->SetRelativeRotation(FRotator(-15, -140, 0));
    RimLight->SetRelativeRotation(FRotator(-25, 90, 0));
    for (auto* Light : {KeyLight.Get(), FillLight.Get(), RimLight.Get()})
    { Light->SetMobility(EComponentMobility::Movable); Light->SetLightingChannels(false, true, false); Light->SetCastShadows(false); }
    FillLight->SetLightColor(FLinearColor(0.8f, 0.88f, 1.f));
    RimLight->SetLightColor(FLinearColor(1.f, 0.9f, 0.8f));
}

void AUnitPortraitStudio::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (UnitRow.DataTable && !UnitRow.RowName.IsNone()) RefreshPreview();
}

bool AUnitPortraitStudio::BuildPreview()
{
    LastError.Reset();
    MainHand->SetStaticMesh(nullptr); OffHand->SetStaticMesh(nullptr);
    Body->SetSkeletalMesh(nullptr); Body->EmptyOverrideMaterials();
    if (!UnitRow.DataTable || UnitRow.RowName.IsNone() || UnitRow.DataTable->GetRowStruct() != FUnitDefinition::StaticStruct())
    { LastError = TEXT("DT_Units와 촬영할 Row Name을 선택해 주세요."); return false; }
    const FUnitDefinition* Data = UnitRow.DataTable->FindRow<FUnitDefinition>(UnitRow.RowName, TEXT("PortraitStudio"), false);
    if (!Data || !Data->Visuals.SkeletalMesh)
    { LastError = TEXT("선택한 유닛에 Skeletal Mesh가 없습니다."); return false; }
    ModelRoot->SetRelativeTransform(Data->Visuals.VisualTransform);
    Body->SetSkeletalMesh(Data->Visuals.SkeletalMesh);
    for (int32 Index = 0; Index < Data->Visuals.MaterialOverrides.Num(); ++Index)
        if (Data->Visuals.MaterialOverrides[Index]) Body->SetMaterial(Index, Data->Visuals.MaterialOverrides[Index]);
    Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    UAnimSequence* Pose = PoseAnimation ? PoseAnimation.Get() : Data->Animations.IdleAnimation.Get();
    Body->SetAnimation(Pose);
    if (Pose) { Body->SetPosition(FMath::Clamp(PoseSeconds, 0.f, Pose->GetPlayLength()), false); Body->TickAnimation(0.f, false); }
    Body->RefreshBoneTransforms(); Body->UpdateComponentToWorld(); Body->UpdateBounds();
    const auto AttachWeapon = [&](UStaticMeshComponent* Part, const FUnitWeaponVisual& Visual)
    {
        if (!Visual.Mesh) return true;
        if (Visual.SocketName.IsNone() || !Body->DoesSocketExist(Visual.SocketName)) return false;
        Part->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Visual.SocketName);
        Part->SetStaticMesh(Visual.Mesh); Part->SetRelativeTransform(Visual.RelativeTransform);
        return true;
    };
    if (!AttachWeapon(MainHand, Data->Visuals.MainHand) || !AttachWeapon(OffHand, Data->Visuals.OffHand))
    { LastError = TEXT("무기 소켓을 찾지 못했습니다. DT_Units의 무기 소켓을 확인해 주세요."); return false; }
    const FBox Box = Body->Bounds.GetBox();
    const FVector Aim(Box.GetCenter().X, Box.GetCenter().Y,
        FMath::Lerp(Box.Min.Z, Box.Max.Z, FMath::Clamp(FocusHeight, 0.f, 1.f)));
    const FVector Target = Aim + GetActorQuat().RotateVector(AimOffset);
    const FVector CameraOffset = GetActorQuat().RotateVector(FRotator(CameraElevation, CameraYaw, 0).Vector()) * FMath::Max(1.f, CameraDistance);
    Capture->SetWorldLocationAndRotation(Target + CameraOffset, (-CameraOffset).Rotation());
    Capture->FOVAngle = FMath::Clamp(FieldOfView, 5.f, 120.f);
    KeyLight->SetIntensity(FMath::Max(0.f, KeyIntensity));
    FillLight->SetIntensity(FMath::Max(0.f, FillIntensity));
    RimLight->SetIntensity(FMath::Max(0.f, RimIntensity));
    const int32 Size = FMath::Clamp(Resolution, 64, 4096);
    if (!PreviewTarget || PreviewTarget->SizeX != Size)
    {
        PreviewTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
        PreviewTarget->ClearColor = FLinearColor::Transparent;
        PreviewTarget->InitCustomFormat(Size, Size, PF_B8G8R8A8, false); PreviewTarget->TargetGamma = 2.2f;
        AlphaTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
        AlphaTarget->ClearColor = FLinearColor(0, 0, 0, 1);
        AlphaTarget->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
    }
    Capture->TextureTarget = PreviewTarget;
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyComponent(Body); Capture->ShowOnlyComponent(MainHand); Capture->ShowOnlyComponent(OffHand);
    return true;
}

void AUnitPortraitStudio::CaptureColor()
{
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->TextureTarget = PreviewTarget;
    GetWorld()->SendAllEndOfFrameUpdates(); FlushRenderingCommands();
    Capture->CaptureScene(); FlushRenderingCommands();
}

void AUnitPortraitStudio::RefreshPreview()
{
    if (BuildPreview() && FApp::CanEverRender() && GetWorld()) CaptureColor();
}

void AUnitPortraitStudio::OpenPreview()
{
    RefreshPreview();
#if WITH_EDITOR
    if (LastError.IsEmpty() && PreviewTarget && GEditor)
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(PreviewTarget);
#endif
}

void AUnitPortraitStudio::ExportPNG()
{
    if (!BuildPreview()) return;
    if (!FApp::CanEverRender() || !GetWorld())
    { LastError = TEXT("PNG 촬영에는 렌더링 가능한 에디터가 필요합니다. NullRHI에서는 촬영할 수 없습니다."); return; }
#if WITH_EDITOR
    // DT의 다른 유닛까지 기다리지 않고 이번 촬영에 필요한 자료만 준비한다.
    TArray<UObject*> RequiredAssets;
    RequiredAssets.Add(Body->GetSkeletalMeshAsset());
    if (MainHand->GetStaticMesh()) RequiredAssets.Add(MainHand->GetStaticMesh());
    if (OffHand->GetStaticMesh()) RequiredAssets.Add(OffHand->GetStaticMesh());
    TArray<UMaterialInterface*> Materials;
    for (UMeshComponent* Mesh : {static_cast<UMeshComponent*>(Body.Get()), static_cast<UMeshComponent*>(MainHand.Get()), static_cast<UMeshComponent*>(OffHand.Get())})
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
            if (UMaterialInterface* Material = Mesh->GetMaterial(Slot)) Materials.AddUnique(Material);
    for (UMaterialInterface* Material : Materials)
    {
        TArray<UTexture*> Textures;
        Material->GetUsedTextures(Textures);
        for (UTexture* Texture : Textures) RequiredAssets.AddUnique(Texture);
    }
    FAssetCompilingManager::Get().FinishCompilationForObjects(RequiredAssets);
    for (UMaterialInterface* Material : Materials)
    {
        // 다른 RHI/프리뷰 플랫폼까지 컴파일하지 않고 실제 촬영 월드의 재질만 기다린다.
        FMaterialResource* Resource = Material->GetMaterialResource(GetFeatureLevelShaderPlatform_Checked(GetWorld()->GetFeatureLevel()));
        if (Resource && !Resource->IsGameThreadShaderMapComplete())
        {
            UE_LOG(LogTemp, Display, TEXT("PortraitStudio: preparing capture material %s"), *Material->GetName());
            Resource->SubmitCompileJobs_GameThread(EShaderCompileJobPriority::ForceLocal);
            Resource->FinishCompilation();
        }
    }
#endif
    CaptureColor();
    TArray<FColor> Colors;
    FReadSurfaceDataFlags Flags(RCM_UNorm); Flags.SetLinearToGamma(false);
    if (!PreviewTarget->GameThread_GetRenderTargetResource()->ReadPixels(Colors, Flags))
    { LastError = TEXT("색상 렌더 타깃을 읽지 못했습니다."); return; }
    // 최종 색상과 별도로 inverse opacity를 읽어 투명 배경 PNG의 알파를 만든다.
    Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR; Capture->TextureTarget = AlphaTarget;
    Capture->CaptureScene(); FlushRenderingCommands();
    TArray<FLinearColor> Alpha;
    if (!AlphaTarget->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Alpha, Flags) || Alpha.Num() != Colors.Num())
    { LastError = TEXT("투명도 렌더 타깃을 읽지 못했습니다."); Capture->TextureTarget = PreviewTarget; return; }
    for (int32 Index = 0; Index < Colors.Num(); ++Index)
        Colors[Index].A = uint8(FMath::RoundToInt(FMath::Clamp(1.f - Alpha[Index].A, 0.f, 1.f) * 255.f));
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; Capture->TextureTarget = PreviewTarget;
    const FString Directory = FPaths::IsRelative(OutputDirectory)
        ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), OutputDirectory) : OutputDirectory;
    if (!IFileManager::Get().MakeDirectory(*Directory, true))
    { LastError = TEXT("출력 폴더를 만들지 못했습니다."); return; }
    const FString Stem = TEXT("T_") + FPaths::MakeValidFileName(UnitRow.RowName.ToString());
    FString Filename = Directory / (Stem + TEXT(".png"));
    for (int32 Suffix = 1; !bOverwriteExisting && IFileManager::Get().FileExists(*Filename); ++Suffix)
        Filename = Directory / FString::Printf(TEXT("%s_%03d.png"), *Stem, Suffix);
    TArray64<uint8> PNG;
    FImageUtils::PNGCompressImageArray(PreviewTarget->SizeX, PreviewTarget->SizeY, TArrayView64<const FColor>(Colors.GetData(), Colors.Num()), PNG);
    if (PNG.IsEmpty() || !FFileHelper::SaveArrayToFile(PNG, *Filename))
    { LastError = TEXT("PNG 파일 저장에 실패했습니다."); return; }
    LastExportPath = Filename;
}

void AUnitPortraitStudio::ExportBatch()
{
    const FName OriginalRow = UnitRow.RowName;
    BatchResults.Reset();
    for (const FName Row : BatchRows)
    {
        UnitRow.RowName = Row; ExportPNG();
        BatchResults.Add(Row.ToString() + TEXT(": ") + (LastError.IsEmpty() ? LastExportPath : LastError));
    }
    UnitRow.RowName = OriginalRow; RefreshPreview();
}
