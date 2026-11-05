// TheLastPageGameMode.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TheLastPageGameMode.generated.h"


UCLASS(abstract)
class ATheLastPageGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATheLastPageGameMode();

protected:
    virtual void BeginPlay() override;

private:
    // 필요한 레벨 이름이 모두 설정되었으며 서로 중복되지 않는지 검사한다.
    bool ValidateLevelSettings() const;

    // 현재 레벨 이름에 맞춰 GameState를 초기화한다.
    bool InitializeCurrentLevelState();

    // 일반 스테이지 1~4의 레벨 이름을 진행 순서대로 설정한다.
    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    TArray<FName> StageLevelNames;

    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    FName LobbyLevelName = NAME_None;

    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    FName BossLevelName = NAME_None;
};



