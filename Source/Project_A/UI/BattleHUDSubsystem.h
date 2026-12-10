#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BattleHUDSubsystem.generated.h"

class UBattleHUDWidget;
class UBattleNoticeWidget;
class AShopTransactionManager;
class ABattleUnitBase;
class UPauseMenu;
class UProjectUITheme;
class IInputProcessor;

UCLASS()
class PROJECT_A_API UBattleHUDSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickableInEditor() const override { return false; }
    virtual void Deinitialize() override;
    UBattleHUDWidget* GetHUD() const { return HUD; }
    bool IsActive() const;
    bool IsOverUI(FVector2D ViewportPosition) const;
    UFUNCTION(BlueprintCallable, Category="Battle UI") void TogglePauseMenu();
    void HandleEscape();
    UFUNCTION(BlueprintPure, Category="Battle UI") bool IsPauseMenuOpen() const { return bPausedByMenu; }
    bool HasPauseMenuFocus() const;
    UFUNCTION(BlueprintCallable, Category="Battle UI") bool ResumeGame();
    AShopTransactionManager* GetTransactions();
    FGuid FindRosterId(const ABattleUnitBase* Unit);
    UFUNCTION(BlueprintCallable, Category="Battle UI")
    void ShowNotice(const FString& Message);
private:
    UPROPERTY(Transient) TObjectPtr<UPauseMenu> PauseMenu;
    UPROPERTY(Transient) TObjectPtr<UProjectUITheme> PauseTheme;
    TSharedPtr<IInputProcessor> PauseInput;
    bool bPausedByMenu = false;
    bool bCursorBeforePause = true;
    void RegisterPauseInput();
    void ResetPauseMenu();
    void RestartMatch();
    void ReturnToTitle();
    void QuitGame();
    UPROPERTY(Transient) TObjectPtr<UBattleNoticeWidget> Notice = nullptr;
    UPROPERTY(Transient) TObjectPtr<UBattleHUDWidget> HUD = nullptr;
    TWeakObjectPtr<AShopTransactionManager> Transactions;
};
