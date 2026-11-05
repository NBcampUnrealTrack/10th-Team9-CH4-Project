// Fill out your copyright notice in the Description page of Project Settings.


#include "TheLastPageGameState.h"

bool ATheLastPageGameState::InitializeStageState(ELevelType LevelType, int32 StageIndex)
{
    switch (LevelType)
    {
    case ELevelType::NormalStage:
        if (StageIndex < 0)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("GameState 초기화 실패: 일반 스테이지 인덱스가 잘못되었습니다. Index=%d"),
                StageIndex
            );

            return false;
        }
        break;

    case ELevelType::MainMenu:
    case ELevelType::Lobby:
    case ELevelType::BossStage:
    case ELevelType::Ending:
        if (StageIndex != INDEX_NONE)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("GameState 초기화 실패: 일반 스테이지가 아닌 맵은 INDEX_NONE을 사용해야 합니다. Index=%d"),
                StageIndex
            );

            return false;
        }
        break;

    default:
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("GameState 초기화 실패: 지원하지 않는 맵 종류입니다. Type=%d"),
            static_cast<int32>(LevelType)
        );

        return false;
    }

    // 검증이 모두 끝난 뒤 반영하여 실패 시 기존 상태를 유지한다.
    CurrentLevelType = LevelType;
    CurrentStageIndex = StageIndex;
    StagePhase = EStagePhase::Preparing;

    return true;
}

void ATheLastPageGameState::SetStagePhase(EStagePhase NewPhase)
{
    switch (NewPhase)
    {
    case EStagePhase::Preparing:
    case EStagePhase::Playing:
    case EStagePhase::Cleared:
    case EStagePhase::Transitioning:
        break;

    default:
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("진행 단계 변경 실패: 지원하지 않는 상태입니다. Phase=%d"),
            static_cast<int32>(NewPhase)
        );

        return;
    }

    if (CurrentLevelType == ELevelType::None)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("진행 단계 변경 실패: 먼저 맵 정보를 초기화해야 합니다.")
        );

        return;
    }

    if (StagePhase == NewPhase)
    {
        return;
    }

    StagePhase = NewPhase;
}

ELevelType ATheLastPageGameState::GetCurrentLevelType() const
{
    return CurrentLevelType;
}

int32 ATheLastPageGameState::GetCurrentStageIndex() const
{
    return CurrentStageIndex;
}

EStagePhase ATheLastPageGameState::GetStagePhase() const
{
    return StagePhase;
}