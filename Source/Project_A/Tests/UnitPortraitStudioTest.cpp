#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Tools/UnitPortraitStudio.h"
#include "../UnitTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitPortraitStudioTest, "ProjectA.Editor.PortraitStudio.LoadsUnitWithoutChangingData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitPortraitStudioTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Studio = World->SpawnActor<AUnitPortraitStudio>();
    UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units"));
    const FUnitDefinition* Knight = Table ? Table->FindRow<FUnitDefinition>(TEXT("Knight"), TEXT("PortraitTest"), false) : nullptr;
    if (!TestNotNull(TEXT("Knight row exists"), Knight))
    { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false; }
    UTexture2D* OriginalPortrait = Knight->Portrait;
    Studio->UnitRow.DataTable = Table; Studio->UnitRow.RowName = TEXT("Knight");
    Studio->Resolution = 128;
    Studio->RefreshPreview();
    TestTrue(TEXT("Preview setup succeeds"), Studio->LastError.IsEmpty());
    TestTrue(TEXT("Body uses selected row mesh"), Studio->Body->GetSkeletalMeshAsset() == Knight->Visuals.SkeletalMesh);
    TestTrue(TEXT("Right hand uses selected row weapon"), Studio->MainHand->GetStaticMesh() == Knight->Visuals.MainHand.Mesh);
    TestTrue(TEXT("Left hand uses selected row weapon"), Studio->OffHand->GetStaticMesh() == Knight->Visuals.OffHand.Mesh);
    TestTrue(TEXT("Portrait tool never assigns DT portrait automatically"), Knight->Portrait == OriginalPortrait);
    TestTrue(TEXT("Studio actor is editor-only"), Studio->IsEditorOnly());
    Studio->UnitRow.RowName = TEXT("MissingPortraitTestRow"); Studio->RefreshPreview();
    TestFalse(TEXT("Invalid row reports error"), Studio->LastError.IsEmpty());
    TestNull(TEXT("Invalid row clears old body to prevent exporting wrong unit"), Studio->Body->GetSkeletalMeshAsset());
    Studio->UnitRow.RowName = TEXT("Knight"); Studio->RefreshPreview();
    TestTrue(TEXT("Can recover from invalid selection"), Studio->LastError.IsEmpty());
    World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
