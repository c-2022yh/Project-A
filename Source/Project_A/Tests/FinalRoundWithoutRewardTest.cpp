#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../AutoBattleGameMode.h"
#include "../UnifiedRoundManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFinalRoundWithoutRewardTest,
    "ProjectA.Integration.FinalRoundWithoutReward",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFinalRoundWithoutRewardTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    auto* Instance = NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Instance);
    Context.OwningGameInstance = Instance;
    ON_SCOPE_EXIT
    {
        World->BeginTearingDown();
        World->EndPlay(EEndPlayReason::EndPlayInEditor);
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Project_A.AutoBattleGameMode"));
    World->SetGameMode(URL);
    auto* Mode = World->GetAuthGameMode<AAutoBattleGameMode>();
    auto* Flow = World->SpawnActor<AUnifiedRoundManager>();
    auto* Table = NewObject<UDataTable>(World);
    Table->RowStruct = FAutoBattleRoundDefinition::StaticStruct();
    for (int32 Round = 1; Round <= 5; ++Round)
    {
        FAutoBattleRoundDefinition Row;
        Row.Enemies.AddDefaulted();
        // 보상 풀이 비어 있어도 최종 라운드의 전투/종료 흐름은 가능해야 한다.
        Table->AddRow(FName(*FString::Printf(TEXT("R%d"), Round)), Row);
    }
    Flow->RoundsTable = Table;
    World->InitializeActorsForPlay(URL);
    if (!TestNotNull(TEXT("Game mode"), Mode)) return false;
    Flow->ConfigureIntegration(true, true, true, true, true, true);
    Flow->InitializeFlow();
    for (int32 Round = 1; Round <= 5; ++Round)
    {
        Flow->NotifyDeploymentLimitApplied(Flow->DeploymentRequestId, true);
        Flow->NotifyRoundPreparationCompleted(Flow->PreparationRequestId, true);
        TestEqual(TEXT("Requested round prepared"), Flow->CurrentRoundNumber, Round);
        Flow->UpdateInteractionState(1, false, false);
        Flow->RequestCombatStart();
        const FGuid Encounter = Flow->EncounterId;
        Flow->NotifyCombatFinished(Encounter);
        Flow->NotifyCombatResolutionCompleted(Encounter);
        Flow->ConfirmProgressionToReward(Encounter);
        if (Round < 5)
        {
            TestEqual(TEXT("Earlier rounds still require rewards"), Flow->CurrentPhase, uint8(4));
            Flow->NotifyRewardSelectionCompleted(Flow->RewardRequestId);
        }
        else
        {
            Mode->ManagedRoundManager = Flow;
            Mode->bManagedBridgeReady = true;
            Mode->ManagedEncounterId = Encounter;
            Mode->CurrentRound = 5;
            Mode->ManagedFinalPolicyRequested(FGuid::NewGuid());
            TestEqual(TEXT("Stale encounter cannot finish match"), Flow->CurrentPhase, uint8(3));
            Mode->ManagedFinalPolicyRequested(Encounter);
            TestEqual(TEXT("Final bridge finishes without reward"), Flow->CurrentPhase, uint8(5));
            TestFalse(TEXT("No final reward awaiting selection"), Flow->bAwaitingReward);
            Flow->NotifyRewardSelectionCompleted(Flow->RewardRequestId);
            TestEqual(TEXT("No sixth round"), Flow->CurrentRoundNumber, 5);
            Mode->ManagedPhaseChanged(3, 5);
            TestTrue(TEXT("Final result is victory"), Mode->CurrentPhase == EGamePhase::Victory);
            TestTrue(TEXT("Match reports finished"), Mode->bManagedTestFinished);
        }
    }
    return true;
}
#endif
