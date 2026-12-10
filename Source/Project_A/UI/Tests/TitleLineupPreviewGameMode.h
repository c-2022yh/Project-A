#pragma once

#include "GameFramework/GameModeBase.h"
#include "TitleLineupPreviewGameMode.generated.h"

UCLASS()
class ATitleLineupPreviewGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ATitleLineupPreviewGameMode();
    virtual void PostLogin(APlayerController* Player) override;
};
