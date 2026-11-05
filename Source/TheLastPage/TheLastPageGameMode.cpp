// TheLastPageGameMode.cpp

#include "TheLastPageGameMode.h"
#include "TheLastPageGameState.h"
#include "Kismet/GameplayStatics.h"

ATheLastPageGameMode::ATheLastPageGameMode()
{
	// 현재 맵의 진행 상태를 관리할 GameState 클래스를 지정한다.
	GameStateClass = ATheLastPageGameState::StaticClass();
}

void ATheLastPageGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!ValidateLevelSettings())
    {
        return;
    }

    if (!InitializeCurrentLevelState())
    {
        return;
    }
}

bool ATheLastPageGameMode::ValidateLevelSettings() const
{
    if (LobbyLevelName.IsNone() || BossLevelName.IsNone())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("레벨 설정 오류: 로비와 보스 레벨 이름을 모두 지정해야 합니다.")
        );

        return false;
    }

    if (StageLevelNames.Num() != 4)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("레벨 설정 오류: 일반 스테이지는 4개를 등록해야 합니다. 현재 개수=%d"),
            StageLevelNames.Num()
        );

        return false;
    }

    if (LobbyLevelName == BossLevelName)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("레벨 설정 오류: 로비와 보스 레벨 이름이 중복됩니다.")
        );

        return false;
    }

    TSet<FName> RegisteredLevelNames;
    RegisteredLevelNames.Add(LobbyLevelName);
    RegisteredLevelNames.Add(BossLevelName);

    for (const FName& StageLevelName : StageLevelNames)
    {
        if (StageLevelName.IsNone())
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("레벨 설정 오류: 이름이 지정되지 않은 일반 스테이지가 있습니다.")
            );

            return false;
        }

        if (RegisteredLevelNames.Contains(StageLevelName))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("레벨 설정 오류: 레벨 이름이 중복됩니다. Name=%s"),
                *StageLevelName.ToString()
            );

            return false;
        }

        RegisteredLevelNames.Add(StageLevelName);
    }

    return true;
}

bool ATheLastPageGameMode::InitializeCurrentLevelState()
{
    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    if (!IsValid(CurrentGameState))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("GameState 초기화 실패: Game State Class 설정을 확인하세요.")
        );

        return false;
    }

    // PIE 실행 시 붙는 접두사를 제거하여 에디터의 맵 이름과 비교한다.
    const FString CurrentLevelNameString =
        UGameplayStatics::GetCurrentLevelName(this, true);

    const FName CurrentLevelName(*CurrentLevelNameString);

    ELevelType LevelType = ELevelType::None;
    int32 StageIndex = INDEX_NONE;

    if (CurrentLevelName == LobbyLevelName)
    {
        LevelType = ELevelType::Lobby;
    }
    else if (CurrentLevelName == BossLevelName)
    {
        LevelType = ELevelType::BossStage;
    }
    else
    {
        StageIndex = StageLevelNames.IndexOfByKey(CurrentLevelName);

        if (!StageLevelNames.IsValidIndex(StageIndex))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("GameState 초기화 실패: 등록되지 않은 레벨입니다. Name=%s"),
                *CurrentLevelNameString
            );

            return false;
        }

        LevelType = ELevelType::NormalStage;
    }

    if (!CurrentGameState->InitializeStageState(LevelType, StageIndex))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("GameState 초기화 실패: 맵 정보를 적용하지 못했습니다. Name=%s"),
            *CurrentLevelNameString
        );

        return false;
    }

    // 현재는 맵 정보 설정으로 준비를 완료한다.
    // 이후 별도의 준비 작업이 추가되면 해당 작업 완료 시점에 변경한다.
    CurrentGameState->SetStagePhase(EStagePhase::Playing);

    UE_LOG(
        LogTemp,
        Log,
        TEXT("GameState 초기화 완료: Level=%s, Type=%d, StageIndex=%d"),
        *CurrentLevelNameString,
        static_cast<int32>(LevelType),
        StageIndex
    );

    return true;
}