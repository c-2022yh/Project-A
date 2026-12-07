#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/GameModeBase.h"
#include "BattleUnitBase.h"
#include "Shop/ShopMatchProgress.h"
#include "AutoBattleGameMode.generated.h"

class SWidget;
class STextBlock;
class UGameViewportClient;
class UDataTable;
class ABoardManager;
class ABoardTile;
class AShopTransactionManager;
class UMainMapShopPlacement;
class UHeroEvolutionComponent;
class UHeroEvolutionChoiceWidget;
class UUserWidget;
enum class ESlateVisibility : uint8;

USTRUCT(BlueprintType)
struct PROJECT_A_API FRoundEnemySpawn
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName UnitRow;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="2")) int32 Stars = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 Row = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 Column = 0;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FRoundEnemyFormation : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FRoundEnemySpawn> Enemies;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FRoundClearReward : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
    int32 ClearGold = 0;
};

USTRUCT(BlueprintType)
struct PROJECT_A_API FAutoBattleRoundDefinition : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 MaxDeployedUnits = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float CombatDurationSeconds = 60.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FRoundEnemySpawn> Enemies;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 ClearGold = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FRewardOffer> RewardPool;
    // 인덱스 0~4 = 1~5코스트 상대 가중치. 빈 배열은 기존 ShopOdds 설정을 사용한다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ToolTip="1~5코스트 순서로 5개 입력. 예: 70,25,5,0,0. 0은 등장 제외. 빈 배열은 기존 확률 유지."))
    TArray<float> ShopCostWeights;
};

/** Per-encounter record owned by BP_RoundManager, never a second live roster. */
USTRUCT(BlueprintType)
struct FIntegrationRoundParticipant
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABattleUnitBase> Unit = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABoardTile> Tile = nullptr;
    UPROPERTY(BlueprintReadOnly) FTransform Transform;
    UPROPERTY(BlueprintReadOnly) float HP = 0;
    UPROPERTY(BlueprintReadOnly) float Mana = 0;
    UPROPERTY(BlueprintReadOnly) EBattleTeam Team = EBattleTeam::Player;
    UPROPERTY(BlueprintReadOnly) FGuid EncounterId;
};

UENUM(BlueprintType)
enum class EGamePhase : uint8
{
    Preparation = 0 UMETA(DisplayName="Preparation"),
    Combat = 1 UMETA(DisplayName="Combat"),
    RoundClear = 2 UMETA(DisplayName="Round Clear"),
    GameOver = 3 UMETA(DisplayName="Game Over"),
    Victory = 4 UMETA(DisplayName="Victory")
};

USTRUCT(BlueprintType)
struct FUnitSpawnInfo
{
    GENERATED_BODY()
    // BP의 Spawn Actor에서 사용할 클래스. 생성하려면 반드시 지정해야 한다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn")
    TSubclassOf<ABattleUnitBase> UnitClass;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn")
    EBattleTeam Team = EBattleTeam::Player;
    // 적은 적 진영 타일에서 시작해야 한다. 아군은 대기 구역에서 시작할 수 있다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn")
    bool bStartOnBoard = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0", EditCondition="bStartOnBoard"))
    int32 Row = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0", EditCondition="bStartOnBoard"))
    int32 Column = 0;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGamePhaseChangedEvent, EGamePhase, Phase);

UCLASS()
class PROJECT_A_API AAutoBattleGameMode : public AGameModeBase, public IShopMatchProgress
{
    GENERATED_BODY()
public:
    AAutoBattleGameMode();
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round|MainMap Test")
    bool bEnableMainMapRoundTest = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Round|MainMap Test")
    TObjectPtr<AActor> ManagedRoundManager = nullptr;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Round|MainMap Test")
    bool bManagedBridgeReady = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Round|MainMap Test")
    bool bManagedTestFinished = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Round|MainMap Test")
    FString ManagedLastOutcome;
    UFUNCTION(BlueprintCallable, Category="Round|MainMap Test")
    void SetManagedDragState(bool bUnitDragging, bool bItemDragging);
    UFUNCTION(BlueprintPure, Category="Round|MainMap Test")
    int32 GetManagedRoundPhase() const;
    /** Read-only text currently shown by the independent round display. */
    UFUNCTION(BlueprintPure, Category="Round|Display")
    FText GetRoundDisplayText() const;
    void SetUnifiedBattleHUDActive(bool bActive);
    UPROPERTY(EditDefaultsOnly, Category="Round|Display", meta=(ClampMin="0"))
    float RoundClearDisplaySeconds = 4.0f;
    UPROPERTY(EditDefaultsOnly, Category="Round|Enemy Formation")
    bool bUseRoundEnemyFormations = false;
    UPROPERTY(EditDefaultsOnly, Category="Round|Enemy Formation")
    TSoftObjectPtr<UDataTable> RoundEnemyFormationsTable;
    UPROPERTY(EditDefaultsOnly, Category="Round|Rewards")
    TSoftObjectPtr<UDataTable> RoundRewardsTable;
    // 지정하면 적 편성, 골드, 보상 후보와 진행 설정을 이 테이블에서 읽는다.
    UPROPERTY(EditDefaultsOnly, Category="Round")
    TSoftObjectPtr<UDataTable> RoundsTable;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Round|Rewards")
    int32 LastClearGoldAwarded = 0;
    UPROPERTY(EditDefaultsOnly, Category="Round|Unit Spawn")
    TSoftClassPtr<ABattleUnitBase> MainMapUnitClass;
    UPROPERTY(EditDefaultsOnly, Category="Round|Unit Spawn")
    TSoftObjectPtr<UDataTable> MainMapUnitDefinitions;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Round|Display")
    bool bShowingRoundClear = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Round|Display")
    bool bManagedDefeated = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Shop")
    TObjectPtr<AShopTransactionManager> MainMapShop;
    UPROPERTY(EditDefaultsOnly, Category="Shop", meta=(ClampMin="0"))
    int32 MainMapShopStartingGold = 5;
    // 상점 제외 여부와 무관하게 이 행의 2성 용사를 첫 시작 대기석에 지급한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Party", meta=(RowType="UnitDefinition"))
    FDataTableRowHandle StartingPartyHero;
    bool EnsureStartingPartyHero();
    virtual FShopMatchState GetShopMatchState_Implementation() const override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    EGamePhase CurrentPhase = EGamePhase::Preparation;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Round")
    int32 CurrentRound = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Round", meta=(ClampMin="1"))
    int32 MaxRound = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Round", meta=(ClampMin="1"))
    int32 MaxBoardUnits = 3;
    bool ValidatePartyHeroDeployment();
    bool IsHeroEvolutionBlocking() const { return bHeroEvolutionBlocking; }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Setup")
    TArray<FUnitSpawnInfo> UnitRoster;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Setup", meta=(ClampMin="0"))
    float PreparationDuration = 30.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Setup", meta=(ClampMin="1"))
    float CombatTimeLimit = 120.0f;
    // 자동 계산한 유닛 대기 위치에 추가로 적용할 이동량이다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle Setup")
    FVector WaitingAreaOffset = FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    float RemainingPreparationTime = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    float ElapsedCombatTime = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    bool bEncounterReady = false;
    // 그래프에서 준비 단계를 시작한 뒤에만 유닛을 배치할 수 있다.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    bool bPreparationActive = false;
    // 전투 결과가 감지되면 전투를 멈추고 BP 그래프의 결과 처리를 기다린다.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    bool bBattleResultPending = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    FString StatusMessage;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    TObjectPtr<ABoardManager> BoardManager;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Game")
    TArray<ABattleUnitBase*> BattleUnits;
    UPROPERTY(BlueprintAssignable, Category="Game")
    FGamePhaseChangedEvent OnPhaseChanged;


    // 유닛 생성 반복은 BP에서 구성하고, 아래 함수들은 등록과 배치 등 공통 상태를 관리한다.
    UFUNCTION(BlueprintCallable, Category="Game|Unit Setup") bool BeginEncounterSetup();
    UFUNCTION(BlueprintCallable, Category="Game|Unit Setup") bool RegisterBattleUnit(ABattleUnitBase* Unit);
    UFUNCTION(BlueprintCallable, Category="Game|Unit Setup")
    bool MoveUnitToWaitingArea(ABattleUnitBase* Unit, int32 WaitingIndex, int32 WaitingCount);
    UFUNCTION(BlueprintCallable, Category="Game|Unit Setup") bool CompleteEncounterSetup();
    // 준비 단계에서 등록된 유닛을 정리한다. 자동 재생성이나 Board Ready 이벤트 호출은 하지 않는다.
    UFUNCTION(BlueprintCallable, Category="Game|Unit Setup") void CancelEncounterSetup();

    UFUNCTION(BlueprintCallable, Category="Game|Flow") void RequestCombatStart();
    UFUNCTION(BlueprintCallable, Category="Game|Flow") void RequestBattleRestart();
    UFUNCTION(BlueprintCallable, Category="Game|Flow") void RestartPreparationCountdown();
    UFUNCTION(BlueprintCallable, Category="Game") void StartPreparationPhase();
    UFUNCTION(BlueprintCallable, Category="Game") void StartCombatPhase();
    UFUNCTION(BlueprintCallable, Category="Game") void HandleRoundClear();
    UFUNCTION(BlueprintCallable, Category="Game") void HandleGameOver();
    UFUNCTION(BlueprintCallable, Category="Game") void HandleVictory();
    UFUNCTION(BlueprintCallable, Category="Round") void AdvanceRound();
    UFUNCTION(BlueprintCallable, Category="Game") void RestartBattle();
    UFUNCTION(BlueprintPure, Category="Game") int32 GetDeployedPlayerCount() const;
    // 준비 단계에서 남은 한도를 대기석 왼쪽부터 채운다. 기존 배치는 이동하지 않는다.
    UFUNCTION(BlueprintCallable, Category="Game|Preparation") bool AutoDeployWaitingUnits(FString& FailureReason);
    // 보상 선택 중에는 다음 전투의 라운드를 표시한다. 보상 지급 기준은 완료한 라운드다.
    UFUNCTION(BlueprintPure, Category="Game") int32 GetDisplayedRound() const { return RewardPreviewRound > 0 ? RewardPreviewRound : CurrentRound; }
    UFUNCTION(BlueprintPure, Category="Game") int32 GetAliveTeamCount(EBattleTeam Team) const;
protected:
    // GameMode BP에서 아래 이벤트를 구현하여 단계별 게임 진행을 연결한다.
    // C++ 기본 진행은 없다. BP에서 필요한 이벤트를 연결해야 다음 단계로 진행한다.
    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Board Ready"))
    void ReceiveBoardReady();

    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Preparation Expired"))
    void ReceivePreparationExpired();

    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Combat Start Requested"))
    void ReceiveCombatStartRequested();

    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Battle Result Detected"))
    void ReceiveBattleResultDetected(EGamePhase Result);

    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Restart Requested"))
    void ReceiveRestartRequested();

    // 단계 변경에 맞춰 위젯 생성과 표시 등을 연결하는 선택적 이벤트다. 여기서 게임 단계를 전환하지 않는다.
    UFUNCTION(BlueprintImplementableEvent, Category="Game|Flow", meta=(DisplayName="Game Phase Changed"))
    void ReceiveGamePhaseChanged(EGamePhase Phase);

private:
    bool BeginHeroEvolutionBeforeReward(int32 Round, FGuid RequestId);
    bool ChooseHeroEvolution(int32 Index);
    UFUNCTION() void HeroEvolutionFinished(ABattleUnitBase* Unit, bool bSuccess);
    bool bHeroEvolutionBlocking = false;
    int32 DeferredHeroRewardRound = 0;
    FGuid DeferredHeroRewardId;
    UPROPERTY(Transient) TObjectPtr<UHeroEvolutionComponent> ActiveHeroEvolution;
    UPROPERTY(Transient) TObjectPtr<UHeroEvolutionChoiceWidget> HeroEvolutionChoice;
    friend class FFinalRoundWithoutRewardTest;
    bool bAutoDeploymentInProgress = false;
    friend class FRewardPreviewRoundTest;
    bool PrepareManagedRewardPreview(int32 CompletedRound);
    int32 RewardPreviewRound = 0;
    void RefreshRoundDisplay();
    void RemoveRoundDisplay();
    TSharedPtr<SWidget> RoundDisplayRoot;
    bool bUnifiedBattleHUDActive = false;
    TWeakObjectPtr<UUserWidget> UnifiedLegacyHUD;
    TSharedPtr<STextBlock> RoundDisplayLabel;
    TSharedPtr<SWidget> RoundClearBanner;
    TSharedPtr<STextBlock> RoundClearLabel;
    TSharedPtr<SWidget> DefeatRestartButton;
    TWeakObjectPtr<UGameViewportClient> RoundDisplayViewport;
    bool InitializeManagedRoundBridge();
    bool CallManaged(FName FunctionName, TFunctionRef<void(UFunction*, uint8*)> Fill);
    bool CallManaged(FName FunctionName);
    bool BindManagedEvent(FName EventName, FName HandlerName);
    bool CaptureManagedUnits();
    bool RestoreManagedUnits();
    bool PrepareManagedEnemies(int32 Round, FString& Error);
    void RefreshManagedInteraction(bool bForce = false);
    void ManagedError(const FString& Message);
    UFUNCTION() void ManagedDeploymentRequested(int32 Limit, int32 LimitRoundNumber, FGuid RequestId);
    UFUNCTION() void ManagedPreparationRequested(int32 NextRoundNumber, FGuid RequestId);
    UFUNCTION() void ManagedCombatStartRequested(FGuid EncounterId, int32 RoundNumber);
    UFUNCTION() void ManagedCombatStopRequested(FGuid EncounterId, bool bTimedOut);
    UFUNCTION() void ManagedResolutionRequested(FGuid EncounterId, bool bTimedOut);
    void FinishManagedCombatResolution(FGuid EncounterId, bool bTimedOut);
    UFUNCTION() void ManagedFinalPolicyRequested(FGuid EncounterId);
    UFUNCTION() void ManagedPhaseChanged(uint8 Previous, uint8 Current);
    UFUNCTION() void ManagedAvailabilityChanged(bool bAllowed, FText Message);
    UFUNCTION() void ManagedConfigurationError(FText Message);
    UFUNCTION() void ManagedRewardRequested(int32 CompletedRoundNumber, FGuid RewardRequestId);
    UFUNCTION() void ManagedRewardReceived();
    UFUNCTION() void ReturnEquipmentFromBench(ABattleUnitBase* Unit);
    bool InitializeMainMapShop();
    bool GrantManagedClearGold();
    const FAutoBattleRoundDefinition* GetUnifiedRound(int32 Round) const;
    void SetBattleHUDHiddenForResult(bool bHideBattleHUD);
    UPROPERTY(Transient) TObjectPtr<UMainMapShopPlacement> MainMapShopPlacement;
    FGuid PendingShopRewardId;
    TWeakObjectPtr<UUserWidget> HiddenBattleHUD;
    ESlateVisibility SavedBattleHUDVisibility{};
    TArray<FIntegrationRoundParticipant>* ParticipantRecords() const;
    bool ManagedRequestMatches(FName Awaiting, FName IdProperty, FGuid Id) const;
    bool bManagedParticipantsRestored = true;
    FGuid ManagedEncounterId;
    FGuid LastAudioResultEncounter;
    FTimerHandle RoundClearTimer;
    bool bManagedStartAuthorized = false;
    bool bManagedUnitDragging = false;
    bool bManagedItemDragging = false;
    int32 LastManagedDeployedCount = -1;
    bool bLastManagedUnitDragging = false;
    bool bLastManagedItemDragging = false;
    void InitializeEncounter();
    void ReportBattleResult(EGamePhase Result);
    EGamePhase PendingBattleResult = EGamePhase::GameOver;
    bool bPreparationExpiryReported = false;
    bool bEncounterSetupOpen = false;
    void ClearEncounter();
    void ChangePhase(EGamePhase Phase);
};
