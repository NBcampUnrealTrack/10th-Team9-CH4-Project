// TheLastPageGameMode.cpp

#include "TheLastPageGameMode.h"
#include "Interaction/CorruptionObject.h"
#include "Monster/Boss/BossBase.h"
#include "Monster/MonsterBase.h"
#include "Kismet/GameplayStatics.h"
#include "TheLastPageGameInstance.h"
#include "TheLastPageGameState.h"
#include "TheLastPageCharacter.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    // 일반 스테이지의 클리어 대상 오염체를 구분한다.
    const FName StageClearTargetTag(TEXT("StageClearTarget"));

    // 보스 스테이지의 클리어 대상을 구분한다.
    const FName BossClearTargetTag(TEXT("BossClearTarget"));
}

ATheLastPageGameMode::ATheLastPageGameMode()
{
    // 현재 맵의 진행 상태를 관리할 GameState 클래스를 지정
    GameStateClass = ATheLastPageGameState::StaticClass();
}

void ATheLastPageGameMode::StartPlay()
{
    Super::StartPlay();

    // 모든 액터의 BeginPlay 이후, 맵에 미리 배치하여 자동 빙의한 플레이어도 등록한다.
    BindPlayerDeath(Cast<ATheLastPageCharacter>(
        UGameplayStatics::GetPlayerCharacter(this, 0)));
}

void ATheLastPageGameMode::RestartPlayer(AController* NewPlayer)
{
    Super::RestartPlayer(NewPlayer);

    // GameMode가 플레이어를 생성하고 빙의시킨 경우에는 이 시점에 연결한다.
    if (IsValid(NewPlayer))
    {
        BindPlayerDeath(Cast<ATheLastPageCharacter>(NewPlayer->GetPawn()));
    }
}

void ATheLastPageGameMode::BindPlayerDeath(ATheLastPageCharacter* Player)
{
    // 아직 플레이어가 생성되지 않았다면 이후 StartPlay/RestartPlayer에서 등록한다.
    if (!IsValid(Player))
    {
        return;
    }

    if (RegisteredPlayer.Get() != Player)
    {
        // 플레이어가 교체되었다면 이전 캐릭터의 사망 알림을 더 이상 받지 않는다.
        if (ATheLastPageCharacter* PreviousPlayer = RegisteredPlayer.Get())
        {
            PreviousPlayer->OnPlayerDied.RemoveDynamic(
                this, &ATheLastPageGameMode::HandlePlayerDied);
        }

        RegisteredPlayer = Player;
        Player->OnPlayerDied.AddUniqueDynamic(
            this, &ATheLastPageGameMode::HandlePlayerDied);
    }

    // 구독하기 전에 사망한 경우도 놓치지 않도록 현재 HP를 확인한다.
    if (Player->GetCurrentHP() <= 0.0f)
    {
        HandlePlayerDied();
    }
}

void ATheLastPageGameMode::HandlePlayerDied()
{
    ATheLastPageGameState* CurrentGameState = GetGameState<ATheLastPageGameState>();
    ATheLastPageCharacter* Player = RegisteredPlayer.Get();

    // 유효한 플레이어의 실제 사망만 처리한다.
    if (!IsValid(CurrentGameState) || !IsValid(Player) || Player->GetCurrentHP() > 0.0f)
    {
        return;
    }

    const ELevelType LevelType = CurrentGameState->GetCurrentLevelType();
    // 로비 등 전투 스테이지가 아닌 곳에서는 게임오버를 발생시키지 않는다.
    if (LevelType != ELevelType::NormalStage && LevelType != ELevelType::BossStage)
    {
        return;
    }

    // 확정된 결과는 중복 처리하지 않는다. 클리어 유예 중에는 Playing 상태다.
    if (CurrentGameState->GetStagePhase() != EStagePhase::Playing)
    {
        return;
    }

    // 아직 보상·진행 기록을 반영하기 전이므로 클리어 예약만 취소하면 된다.
    GetWorldTimerManager().ClearTimer(StageClearDecisionTimerHandle);
    bStageClearPending = false;
    bPendingBossClear = false;
    CurrentGameState->SetStagePhase(EStagePhase::Failed);

    Player->SetCanBeDamaged(false);
    Player->GetCharacterMovement()->StopMovementImmediately();
    Player->GetCharacterMovement()->DisableMovement();

    if (APlayerController* PlayerController = Cast<APlayerController>(Player->GetController()))
    {
        // 이동 경로와 게임 입력을 중단하고 게임오버 위젯을 조작할 수 있게 한다.
        PlayerController->StopMovement();
        PlayerController->SetIgnoreMoveInput(true);
        PlayerController->SetIgnoreLookInput(true);
        FInputModeUIOnly InputMode;
        PlayerController->SetInputMode(InputMode);
        PlayerController->bShowMouseCursor = true;
    }

    // 실패 판정과 입력 차단은 유지하고, 사망 연출 동안 월드는 계속 실행한다.
    GetWorldTimerManager().SetTimer(
        PlayerDeathTimerHandle,
        this,
        &ATheLastPageGameMode::FinishPlayerDeath,
        FMath::Clamp(PlayerDeathDelay, 2.0f, 10.0f),
        false
    );

    // 이미 주운 강화북과 과거 진행 기록은 GameInstance에 그대로 유지한다.
    UE_LOG(LogTemp, Log, TEXT("플레이어 사망: 스테이지 실패"));
}

void ATheLastPageGameMode::FinishPlayerDeath()
{
    const ATheLastPageGameState* CurrentGameState =
        GetGameState<ATheLastPageGameState>();

    // 대기 중 로비 이동 등으로 상태가 바뀌었다면 결과 화면을 표시하지 않는다.
    if (!IsValid(CurrentGameState)
        || CurrentGameState->GetStagePhase() != EStagePhase::Failed)
    {
        return;
    }

    // 사망 연출 대기 후 게임을 정지한다. 로비 복귀 함수에서 해제한다.
    if (!UGameplayStatics::SetGamePaused(this, true))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("게임오버 처리: 일시정지 요청에 실패했습니다.")
        );
    }

    // 퍼즈 요청 후 사망 UI를 표시하도록 알린다.
    OnStageFailed.Broadcast();
}

void ATheLastPageGameMode::QueueStageClear(bool bBossClear)
{
    // 같은 목표의 중복 알림으로 타이머를 재설정하거나 보상을 중복 지급하지 않는다.
    if (bClearProcessedThisVisit || bStageClearPending)
    {
        return;
    }

    const ATheLastPageGameState* CurrentGameState = GetGameState<ATheLastPageGameState>();
    // 사망이 먼저 처리됐다면 Failed이므로 클리어 예약을 받지 않는다.
    if (!IsValid(CurrentGameState) || CurrentGameState->GetStagePhase() != EStagePhase::Playing)
    {
        return;
    }

    const ELevelType ExpectedLevelType = bBossClear
        ? ELevelType::BossStage : ELevelType::NormalStage;
    if (CurrentGameState->GetCurrentLevelType() != ExpectedLevelType)
    {
        return;
    }

    bStageClearPending = true;
    bPendingBossClear = bBossClear;
    GetWorldTimerManager().SetTimer(
        StageClearDecisionTimerHandle, this,
        &ATheLastPageGameMode::ResolvePendingStageClear,
        FMath::Max(ClearDecisionDelay, 0.01f), false);
}

void ATheLastPageGameMode::ResolvePendingStageClear()
{
    // 사망이나 레벨 종료로 취소된 예약은 처리하지 않는다.
    if (!bStageClearPending)
    {
        return;
    }

    const bool bBossClear = bPendingBossClear;
    bStageClearPending = false;
    bPendingBossClear = false;

    ATheLastPageGameState* CurrentGameState = GetGameState<ATheLastPageGameState>();
    if (!IsValid(CurrentGameState) || CurrentGameState->GetStagePhase() != EStagePhase::Playing)
    {
        return;
    }

    // 캐릭터 교체나 사망 이벤트 누락에 대비해 현재 플레이어의 HP도 직접 확인한다.
    ATheLastPageCharacter* Player = Cast<ATheLastPageCharacter>(
        UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!IsValid(Player))
    {
        UE_LOG(LogTemp, Error, TEXT("클리어 확정 실패: 플레이어를 찾을 수 없습니다."));
        return;
    }

    BindPlayerDeath(Player);
    if (Player->GetCurrentHP() <= 0.0f)
    {
        HandlePlayerDied();
        return;
    }

    // 대상 액터는 이미 제거됐을 수 있다. 예약 당시 확인한 종류로 결과를 확정한다.
    if (bBossClear)
    {
        FinalizeBossStageClear();
    }
    else
    {
        FinalizeNormalStageClear();
    }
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
    else if (CurrentGameState->GetCurrentLevelType() == ELevelType::BossStage)
    {
        if (!RegisterBossClearTarget())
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

    if (ABossBase* Target = BossClearTarget.Get())
    {
        Target->OnMonsterDied.RemoveDynamic(
            this,
            &ATheLastPageGameMode::HandleBossClearTargetDied
        );
    }

    BossClearTarget.Reset();

    // 맵 종료 후 예약된 클리어나 이전 플레이어의 사망 콜백이 실행되지 않게 정리한다.
    GetWorldTimerManager().ClearTimer(StageClearDecisionTimerHandle);
    GetWorldTimerManager().ClearTimer(PlayerDeathTimerHandle);
    if (ATheLastPageCharacter* Player = RegisteredPlayer.Get())
    {
        Player->OnPlayerDied.RemoveDynamic(this, &ATheLastPageGameMode::HandlePlayerDied);
    }
    RegisteredPlayer.Reset();
    bStageClearPending = false;
    bPendingBossClear = false;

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

    if (StageRewardBookTypes.Num()
        != UTheLastPageGameInstance::NormalStageCount)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("보상 설정 오류: 스테이지별 강화북 종류를 4개 등록해야 합니다.")
        );

        return false;
    }

    for (const ESkillBookType BookType : StageRewardBookTypes)
    {
        switch (BookType)
        {
        case ESkillBookType::Heal:
        case ESkillBookType::Area:
        case ESkillBookType::Single:
        case ESkillBookType::Wide:
            break;

        default:
            UE_LOG(
                LogTemp,
                Error,
                TEXT("보상 설정 오류: 지원하지 않는 강화북 종류입니다. Type=%d"),
                static_cast<int32>(BookType)
            );

            return false;
        }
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

        // 유효한 오염체 중 StageClearTarget 태그가 있는 대상만 등록한다.
        if (!IsValid(Corruption)
            || !Corruption->ActorHasTag(StageClearTargetTag))
        {
            continue;
        }

        // 오염체는 여러 개 있어도 되지만, 클리어 대상 태그는 한 개에만 지정한다.
        if (FoundTarget != nullptr)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("클리어 목표 등록 실패: StageClearTarget 태그가 있는 오염체가 여러 개입니다. 한 개만 지정하세요.")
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
    // 등록된 핵심 오염체의 파괴 알림만 처리한다.
    if (!IsValid(DestroyedCorruption)
        || DestroyedCorruption != StageClearTarget.Get())
    {
        return;
    }

    // 여기서는 기록·보상 없이 예약만 한다. 유예 시간 내 사망하면 취소된다.
    QueueStageClear(false);
}

void ATheLastPageGameMode::FinalizeNormalStageClear()
{
    if (bClearProcessedThisVisit)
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

    // 스테이지 인덱스로 고유한 봉인문 ID를 만든다.
    // StageIndex 0~3은 각각 StageSeal_0~StageSeal_3에 대응한다.
    const FName SealId(
        *FString::Printf(TEXT("StageSeal_%d"), StageIndex)
    );

    // 이미 보유한 봉인문은 확률 판정을 하지 않는다.
    if (!GameInstance->HasCollectedSeal(SealId))
    {
        const float DropChance = FMath::Clamp(SealDropChance, 0.0f, 1.0f);

        // 확률이 1이면 반드시 성공하고, 0이면 반드시 실패한다.
        const bool bShouldCollectSeal =
            DropChance >= 1.0f
            || (DropChance > 0.0f && FMath::FRand() < DropChance);

        if (bShouldCollectSeal)
        {
            if (GameInstance->TryCollectSeal(SealId))
            {
                UE_LOG(
                    LogTemp,
                    Log,
                    TEXT("봉인문 획득 성공: StageIndex=%d, SealId=%s"),
                    StageIndex,
                    *SealId.ToString()
                );
            }
        }
        else
        {
            UE_LOG(
                LogTemp,
                Log,
                TEXT("봉인문 확률 판정 실패: StageIndex=%d, 확률=%.2f"),
                StageIndex,
                DropChance
            );
        }
    }

    // 봉인문 획득 여부와 관계없이 클리어 보상을 지급한다.
    constexpr int32 StageClearBookRewardAmount = 2;

    if (StageRewardBookTypes.IsValidIndex(StageIndex))
    {
        const ESkillBookType RewardBookType =
            StageRewardBookTypes[StageIndex];

        if (GameInstance->TryAddSkillBooks(
            RewardBookType,
            StageClearBookRewardAmount))
        {
            UE_LOG(
                LogTemp,
                Log,
                TEXT("클리어 강화북 지급: StageIndex=%d, Type=%d, Amount=%d"),
                StageIndex,
                static_cast<int32>(RewardBookType),
                StageClearBookRewardAmount
            );
        }
        else
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("클리어 강화북 지급 실패: StageIndex=%d"),
                StageIndex
            );
        }
    }
    else
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("클리어 강화북 지급 실패: 보상 설정이 없습니다. StageIndex=%d"),
            StageIndex
        );
    }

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


bool ATheLastPageGameMode::RegisterBossClearTarget()
{
    TArray<AActor*> BossActors;
    UGameplayStatics::GetAllActorsOfClass(
        this,
        ABossBase::StaticClass(),
        BossActors
    );

    ABossBase* FoundTarget = nullptr;

    for (AActor* Actor : BossActors)
    {
        ABossBase* Boss = Cast<ABossBase>(Actor);

        if (!IsValid(Boss) || !Boss->ActorHasTag(BossClearTargetTag))
        {
            continue;
        }

        if (FoundTarget != nullptr)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("보스 목표 등록 실패: BossClearTarget 태그는 보스 한 개에만 지정해야 합니다.")
            );

            return false;
        }

        FoundTarget = Boss;
    }

    if (!IsValid(FoundTarget) || FoundTarget->IsDead())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("보스 목표 등록 실패: BossClearTarget 태그가 있는 살아 있는 보스가 필요합니다.")
        );

        return false;
    }

    BossClearTarget = FoundTarget;
    bClearProcessedThisVisit = false;

    FoundTarget->OnMonsterDied.AddDynamic(
        this,
        &ATheLastPageGameMode::HandleBossClearTargetDied
    );

    return true;
}

void ATheLastPageGameMode::HandleBossClearTargetDied(
    AMonsterBase* DeadMonster)
{
    // 등록된 보스의 실제 사망 알림만 처리한다.
    if (!IsValid(DeadMonster)
        || DeadMonster != BossClearTarget.Get()
        || !DeadMonster->IsDead())
    {
        return;
    }

    QueueStageClear(true);
}

void ATheLastPageGameMode::FinalizeBossStageClear()
{
    if (bClearProcessedThisVisit)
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
            TEXT("보스 클리어 실패: GameState 또는 GameInstance가 유효하지 않습니다.")
        );

        return;
    }

    if (CurrentGameState->GetCurrentLevelType() != ELevelType::BossStage
        || CurrentGameState->GetStagePhase() != EStagePhase::Playing)
    {
        return;
    }

    // 델리게이트에서 다시 호출되더라도 중복 처리되지 않도록 먼저 표시한다.
    bClearProcessedThisVisit = true;

    if (!GameInstance->MarkBossStageCleared())
    {
        bClearProcessedThisVisit = false;

        UE_LOG(
            LogTemp,
            Error,
            TEXT("보스 클리어 기록 실패: 일반 스테이지 클리어 및 메인 퀘스트 보고 상태를 확인하세요.")
        );

        return;
    }

    CurrentGameState->SetStagePhase(EStagePhase::Cleared);

    UE_LOG(
        LogTemp,
        Log,
        TEXT("보스 스테이지 클리어: 로비 복귀 가능")
    );

    // 결과창이나 클리어 연출에서 로비 복귀를 요청한다.
    OnBossStageCleared.Broadcast();
}

// 해당 스테이지의 상태를 체크하여 로비에 복귀할 수 있는지의 여부 반환 함수
bool ATheLastPageGameMode::CanReturnToLobby() const
{
    if (LobbyLevelName.IsNone())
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

    const ELevelType LevelType = CurrentGameState->GetCurrentLevelType();
    if (LevelType != ELevelType::NormalStage && LevelType != ELevelType::BossStage)
    {
        return false;
    }

    // 실패 시에는 이번 입장의 클리어 기록 없이도 로비로 돌아갈 수 있다.
    if (CurrentGameState->GetStagePhase() == EStagePhase::Failed)
    {
        return true;
    }

    if (CurrentGameState->GetStagePhase() != EStagePhase::Cleared
        || !bClearProcessedThisVisit)
    {
        return false;
    }

    if (CurrentGameState->GetCurrentLevelType() == ELevelType::BossStage)
    {
        return GameInstance->IsBossStageCleared();
    }

    if (CurrentGameState->GetCurrentLevelType() != ELevelType::NormalStage)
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

    // 실패/클리어 중 어떤 상태에서 요청했는지 보관하여 이동 실패 시 정확히 복원한다.
    const EStagePhase PreviousPhase = CurrentGameState->GetStagePhase();
    // 연속 클릭이나 다른 경로의 중복 요청을 먼저 차단한다.
    CurrentGameState->SetStagePhase(EStagePhase::Transitioning);

    // 결과창에서 게임을 일시정지했다면 이동 전에 해제한다.
    if (UGameplayStatics::IsGamePaused(this))
    {
        if (!UGameplayStatics::SetGamePaused(this, false))
        {
            CurrentGameState->SetStagePhase(PreviousPhase);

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