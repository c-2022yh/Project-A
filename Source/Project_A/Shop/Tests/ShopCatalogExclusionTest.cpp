#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../ShopManager.h"
#include "../../UnitTypes.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopCatalogExclusionTest, "ProjectA.Shop.CatalogExclusion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FShopCatalogExclusionTest::RunTest(const FString& Parameters)
{
    UWorld::InitializationValues Options;
    Options.CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).AllowAudioPlayback(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, false, ERHIFeatureLevel::Num, &Options);
    if (!TestNotNull(TEXT("World"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    AShopManager* Shop = World->SpawnActor<AShopManager>();
    if (!TestNotNull(TEXT("Shop"), Shop)) return false;
    UDataTable* Table = NewObject<UDataTable>(Shop);
    Table->RowStruct = FUnitDefinition::StaticStruct();
    FUnitDefinition Ally;
    TestFalse(TEXT("Existing units remain eligible by default"), Ally.bExcludeFromShop);
    Ally.DisplayName = FText::FromString(TEXT("Ally"));
    Table->AddRow(TEXT("Ally"), Ally);
    FUnitDefinition Enemy;
    Enemy.Cost = 2;
    Enemy.bExcludeFromShop = true;
    Table->AddRow(TEXT("Skeleton"), Enemy);

    Shop->ConfigureCatalogFromUnits(Table);
    TestEqual(TEXT("Automatic catalog includes only allies"), Shop->Catalog.Num(), 1);
    TestTrue(TEXT("Ally available"), Shop->GetOfferDefinition(TEXT("Ally")).UnitId == TEXT("Ally"));
    TestTrue(TEXT("Enemy unavailable"), Shop->GetOfferDefinition(TEXT("Skeleton")).UnitId.IsNone());
    const auto NoItems = [](FName) { return false; };
    FRewardOffer FixedEnemy;
    FixedEnemy.Kind = ERewardKind::Unit;
    FixedEnemy.DefinitionId = TEXT("Skeleton");
    FixedEnemy.Weight = 1.f;
    TestFalse(TEXT("Fixed enemy reward excluded"), Shop->IsRewardValid(FixedEnemy, NoItems));
    FRewardOffer RandomEnemy;
    RandomEnemy.Kind = ERewardKind::RandomUnit;
    RandomEnemy.UnitCost = 2;
    RandomEnemy.Weight = 1.f;
    TestFalse(TEXT("Random reward has no enemy candidates"), Shop->IsRewardValid(RandomEnemy, NoItems));

    Shop->Catalog = {{TEXT("Ally"), FText::GetEmpty(), 3}, {TEXT("Skeleton"), FText::GetEmpty(), 2}};
    Shop->ConfigureCatalogFromUnits(Table);
    TestEqual(TEXT("Manual catalog excludes enemies too"), Shop->Catalog.Num(), 1);
    TestEqual(TEXT("Manual ally price preserved"), Shop->GetOfferDefinition(TEXT("Ally")).Cost, 3);
    TestTrue(TEXT("Enemy row retained for combat"), Table->FindRow<FUnitDefinition>(TEXT("Skeleton"), TEXT("test")) != nullptr);
    return true;
}
#endif
