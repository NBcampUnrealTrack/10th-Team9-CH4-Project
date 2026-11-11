// TheLastPageGameMode.cpp

#include "TheLastPageGameMode.h"
#include "Interaction/CorruptionObject.h"
#include "Kismet/GameplayStatics.h"
#include "TheLastPageGameInstance.h"
#include "TheLastPageGameState.h"

namespace
{
    const FName StageClearTargetTag(TEXT("StageClearTarget"));
}

ATheLastPageGameMode::ATheLastPageGameMode()
{
	// 현재 맵의 진행 상태를 관리할 GameState 클래스를 지정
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

    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    if (!IsValid(CurrentGameState))
    {
        return;
    }

    if (CurrentGameState->GetCurrentLevelType() == ELevelType::NormalStage)
    {
        // 목표 등록에 실패하면 Preparing 상태를 유지한다.
        if (!RegisterStageClearTarget())
        {
            return;
        }
    }

    // 맵 정보와 필요한 목표 등록이 모두 성공한 뒤 진행 상태로 전환한다.
    CurrentGameState->SetStagePhase(EStagePhase::Playing);
}

void ATheLastPageGameMode::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (ACorruptionObject* Target = StageClearTarget.Get())
    {
        Target->OnCorruptionDestroyed.RemoveDynamic(
            this,
            &ATheLastPageGameMode::HandleStageClearTargetDestroyed
        );
    }

    StageClearTarget.Reset();

    Super::EndPlay(EndPlayReason);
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

    if (StageLevelNames.Num() != UTheLastPageGameInstance::NormalStageCount)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("레벨 설정 오류: 일반 스테이지는 %d개를 등록해야 합니다. 현재 개수=%d"),
            UTheLastPageGameInstance::NormalStageCount,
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

    UE_LOG(
        LogTemp,
        Log,
        TEXT("GameState 맵 정보 초기화 완료: Level=%s, Type=%d, StageIndex=%d"),
        *CurrentLevelNameString,
        static_cast<int32>(LevelType),
        StageIndex
    );

    return true;
}

bool ATheLastPageGameMode::IsLobbyReadyForTravel() const
{
    const ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    return IsValid(CurrentGameState)
        && CurrentGameState->GetCurrentLevelType() == ELevelType::Lobby
        && CurrentGameState->GetStagePhase() == EStagePhase::Playing;
}

bool ATheLastPageGameMode::CanEnterStage(int32 StageIndex) const
{
    if (!IsLobbyReadyForTravel() || !StageLevelNames.IsValidIndex(StageIndex))
    {
        return false;
    }

    const UTheLastPageGameInstance* GameInstance =
        GetGameInstance<UTheLastPageGameInstance>();

    return IsValid(GameInstance) && GameInstance->CanEnterStage(StageIndex);
}

bool ATheLastPageGameMode::RequestEnterStage(int32 StageIndex)
{
    if (!CanEnterStage(StageIndex))
    {
        return false;
    }

    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    if (!IsValid(CurrentGameState))
    {
        return false;
    }

    CurrentGameState->SetStagePhase(EStagePhase::Transitioning);
    UGameplayStatics::OpenLevel(this, StageLevelNames[StageIndex]);
    return true;
}

bool ATheLastPageGameMode::CanEnterBossStage() const
{
    if (!IsLobbyReadyForTravel() || BossLevelName.IsNone())
    {
        return false;
    }

    const UTheLastPageGameInstance* GameInstance =
        GetGameInstance<UTheLastPageGameInstance>();

    return IsValid(GameInstance) && GameInstance->CanEnterBossStage();
}

bool ATheLastPageGameMode::RequestEnterBossStage()
{
    if (!CanEnterBossStage())
    {
        return false;
    }

    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    if (!IsValid(CurrentGameState))
    {
        return false;
    }

    CurrentGameState->SetStagePhase(EStagePhase::Transitioning);
    UGameplayStatics::OpenLevel(this, BossLevelName);
    return true;
}

bool ATheLastPageGameMode::RegisterStageClearTarget()
{
    UTheLastPageGameInstance* GameInstance =
        GetGameInstance<UTheLastPageGameInstance>();

    if (!IsValid(GameInstance))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("클리어 목표 등록 실패: Game Instance Class를 확인하세요.")
        );

        return false;
    }

    TArray<AActor*> CorruptionActors;
    UGameplayStatics::GetAllActorsOfClass(
        this,
        ACorruptionObject::StaticClass(),
        CorruptionActors
    );

    ACorruptionObject* FoundTarget = nullptr;

    for (AActor* Actor : CorruptionActors)
    {
        ACorruptionObject* Corruption = Cast<ACorruptionObject>(Actor);

        if (!IsValid(Corruption)
            || !Corruption->ActorHasTag(StageClearTargetTag))
        {
            continue;
        }

        // 핵심 목표가 여러 개면 임의로 선택하지 않고 설정 오류로 처리한다.
        if (FoundTarget != nullptr)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("클리어 목표 등록 실패: StageClearTarget 태그는 오염체 한 개에만 지정해야 합니다.")
            );

            return false;
        }

        FoundTarget = Corruption;
    }

    if (!IsValid(FoundTarget))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("클리어 목표 등록 실패: StageClearTarget 태그가 있는 오염체가 없습니다.")
        );

        return false;
    }

    StageClearTarget = FoundTarget;
    bClearProcessedThisVisit = false;

    FoundTarget->OnCorruptionDestroyed.AddDynamic(
        this,
        &ATheLastPageGameMode::HandleStageClearTargetDestroyed
    );

    return true;
}

void ATheLastPageGameMode::HandleStageClearTargetDestroyed(
    ACorruptionObject* DestroyedCorruption)
{
    if (bClearProcessedThisVisit)
    {
        return;
    }

    // 등록된 핵심 오염체의 파괴 알림만 처리한다.
    if (!IsValid(DestroyedCorruption)
        || DestroyedCorruption != StageClearTarget.Get())
    {
        return;
    }

    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    UTheLastPageGameInstance* GameInstance =
        GetGameInstance<UTheLastPageGameInstance>();

    if (!IsValid(CurrentGameState) || !IsValid(GameInstance))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("스테이지 클리어 실패: GameState 또는 GameInstance가 유효하지 않습니다.")
        );

        return;
    }

    if (CurrentGameState->GetCurrentLevelType() != ELevelType::NormalStage
        || CurrentGameState->GetStagePhase() != EStagePhase::Playing)
    {
        return;
    }

    const int32 StageIndex = CurrentGameState->GetCurrentStageIndex();

    if (!StageLevelNames.IsValidIndex(StageIndex))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("스테이지 클리어 실패: 잘못된 인덱스입니다. Index=%d"),
            StageIndex
        );

        return;
    }

    // 후속 보상이나 알림이 추가되더라도 중복 처리되지 않도록 먼저 표시한다.
    bClearProcessedThisVisit = true;

    if (!GameInstance->MarkStageCleared(StageIndex))
    {
        bClearProcessedThisVisit = false;
        return;
    }

    // 메인 퀘스트 대상 스테이지일 때만 보고 가능 상태로 전환한다.
    // 재입장 클리어 등으로 전환되지 않아도 스테이지 클리어는 계속 처리한다.
    GameInstance->MarkMainQuestReadyToTurnIn(StageIndex);

    CurrentGameState->SetStagePhase(EStagePhase::Cleared);

    UE_LOG(
        LogTemp,
        Log,
        TEXT("일반 스테이지 클리어: StageIndex=%d, 표시 번호=%d"),
        StageIndex,
        StageIndex + 1
    );

    // 클리어 연출과 로비 이동은 별도 흐름에서 연결한다.
    // 실제 슬롯 저장은 로비에서 SaveProgress를 호출할 때 수행한다.

    OnStageCleared.Broadcast(StageIndex);
}

bool ATheLastPageGameMode::CanReturnToLobby() const
{
    if (!bClearProcessedThisVisit || LobbyLevelName.IsNone())
    {
        return false;
    }

    const ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    const UTheLastPageGameInstance* GameInstance =
        GetGameInstance<UTheLastPageGameInstance>();

    if (!IsValid(CurrentGameState) || !IsValid(GameInstance))
    {
        return false;
    }

    if (CurrentGameState->GetCurrentLevelType() != ELevelType::NormalStage
        || CurrentGameState->GetStagePhase() != EStagePhase::Cleared)
    {
        return false;
    }

    const int32 StageIndex = CurrentGameState->GetCurrentStageIndex();

    if (!StageLevelNames.IsValidIndex(StageIndex))
    {
        return false;
    }

    return GameInstance->IsStageCleared(StageIndex);
}

bool ATheLastPageGameMode::RequestReturnToLobby()
{
    // UI 외부에서 호출해도 동일한 이동 조건을 적용한다.
    if (!CanReturnToLobby())
    {
        return false;
    }

    ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    if (!IsValid(CurrentGameState))
    {
        return false;
    }

    // 연속 클릭이나 다른 경로의 중복 요청을 먼저 차단한다.
    CurrentGameState->SetStagePhase(EStagePhase::Transitioning);

    // 결과창에서 게임을 일시정지했다면 이동 전에 해제한다.
    if (UGameplayStatics::IsGamePaused(this))
    {
        if (!UGameplayStatics::SetGamePaused(this, false))
        {
            CurrentGameState->SetStagePhase(EStagePhase::Cleared);

            UE_LOG(
                LogTemp,
                Warning,
                TEXT("로비 복귀 실패: 일시정지를 해제하지 못했습니다.")
            );

            return false;
        }
    }

    UE_LOG(
        LogTemp,
        Log,
        TEXT("로비 이동 요청: Level=%s"),
        *LobbyLevelName.ToString()
    );

    // 기존 레벨 설정에 등록된 로비 이름을 사용한다.
    UGameplayStatics::OpenLevel(this, LobbyLevelName);

    return true;
}
