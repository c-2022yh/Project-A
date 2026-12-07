#pragma once

#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "ProjectTitleScreen.generated.h"

class UProjectGameGuide;
class UProjectUITheme;
class UVerticalBox;

UCLASS()
class UProjectTitleScreen : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY(Transient) TObjectPtr<UProjectUITheme> Theme;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> MenuColumn;
    UPROPERTY(Transient) TObjectPtr<UProjectGameGuide> Guide;

    void StartGame();
    void OpenGuide();
    void CloseGuide();
};

UCLASS()
class AProjectTitleGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AProjectTitleGameMode();
    virtual void PostLogin(APlayerController* Player) override;

protected:
    virtual void BeginPlay() override;
};
