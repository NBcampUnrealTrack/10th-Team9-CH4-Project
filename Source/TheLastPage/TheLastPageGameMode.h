// TheLastPageGameMode.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Interaction/PickupItemBase.h"
#include "TimerManager.h"
#include "TheLastPageGameMode.generated.h"

class ACorruptionObject;
class ABossBase;
class AMonsterBase;
class ATheLastPageCharacter;

// 일반 스테이지 클리어 처리가 완료되었음을 UI에 알린다.
// StageIndex는 0부터 시작하는 내부 인덱스다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnStageCleared,
    int32, StageIndex
);

// 이번 보스 스테이지의 클리어 처리가 완료되었음을 알린다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBossStageCleared);

// 이번 스테이지가 플레이어 사망으로 실패했음을 UI에 알린다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStageFailed);

UCLASS(abstract)
class ATheLastPageGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ATheLastPageGameMode();

public:

    // 로비에서 일반 스테이지 입장이 가능한지 확인.
    //
    UFUNCTION(BlueprintPure, Category = "Stage Entry")
    bool CanEnterStage(int32 StageIndex) const;

    // 조건을 다시 확인한 뒤 해당 일반 스테이지로 이동 요청을 보냄.
    UFUNCTION(BlueprintCallable, Category = "Stage Entry")
    bool RequestEnterStage(int32 StageIndex);

    // 로비에서 보스 스테이지 입장이 가능한지 확인.
    UFUNCTION(BlueprintPure, Category = "Stage Entry")
    bool CanEnterBossStage() const;

    // 조건을 다시 확인한 뒤 보스 스테이지로 이동 요청을 보낸다.
    UFUNCTION(BlueprintCallable, Category = "Stage Entry")
    bool RequestEnterBossStage();

    // 일반 또는 보스 스테이지가 클리어·실패하여 로비 복귀가 가능한지 확인한다.
    UFUNCTION(BlueprintPure, Category = "Stage")
    bool CanReturnToLobby() const;

    // 클리어 또는 실패 후 로비 이동을 요청한다.
    // true는 이동 요청을 시작했다는 의미이며, 로비 로딩 완료를 뜻하지 않는다.
    UFUNCTION(BlueprintCallable, Category = "Stage")
    bool RequestReturnToLobby();

    // 클리어 기록과 GameState 반영이 끝난 뒤 발생한다.
    UPROPERTY(BlueprintAssignable, Category = "Stage")
    FOnStageCleared OnStageCleared;

    // 보스 스테이지를 클리어 하였음을 알리기 위함.
    UPROPERTY(BlueprintAssignable, Category = "Stage")
    FOnBossStageCleared OnBossStageCleared;

    UPROPERTY(BlueprintAssignable, Category = "Stage")
    FOnStageFailed OnStageFailed;

protected:
    virtual void StartPlay() override;
    virtual void RestartPlayer(AController* NewPlayer) override;

    virtual void BeginPlay() override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    // 생성·빙의된 플레이어의 사망 이벤트를 연결한다. 같은 플레이어는 중복 구독하지 않는다.
    void BindPlayerDeath(ATheLastPageCharacter* Player);

    UFUNCTION()
    void HandlePlayerDied();

    // 사망 연출 대기 후 게임을 정지하고 실패 UI에 알린다.
    void FinishPlayerDeath();

    FTimerHandle PlayerDeathTimerHandle;

    // 사망 모션을 보여준 뒤 결과 화면으로 전환하기까지의 대기 시간이다.
    UPROPERTY(
        EditDefaultsOnly,
        Category = "Stage",
        meta = (ClampMin = "2.0", ClampMax = "10.0")
    )
    float PlayerDeathDelay = 2.5f;

    // 대상 파괴와 플레이어 사망이 가까운 시점에 발생하면 사망을 우선한다.
    void QueueStageClear(bool bBossClear);
    void ResolvePendingStageClear();

    // 유예 시간이 지난 후 생존이 확인되었을 때만 기록·보상을 반영한다.
    void FinalizeNormalStageClear();
    void FinalizeBossStageClear();

    UPROPERTY(Transient)
    TWeakObjectPtr<ATheLastPageCharacter> RegisteredPlayer;

    FTimerHandle StageClearDecisionTimerHandle;
    bool bStageClearPending = false;
    bool bPendingBossClear = false;

    // 기본 0.1초 동안 클리어를 보류한다. 그 사이 사망하면 보상을 지급하지 않는다.
    UPROPERTY(EditDefaultsOnly, Category = "Stage", meta = (ClampMin = "0.01"))
    float ClearDecisionDelay = 0.1f;

    // 로비가 입장 요청을 받을 수 있는 상태인지 확인한다.
    bool IsLobbyReadyForTravel() const;

    // 필요한 레벨 이름이 모두 설정되었으며 서로 중복되지 않는지 검사한다.
    bool ValidateLevelSettings() const;

    // 현재 레벨 이름에 맞춰 GameState를 초기화한다.
    bool InitializeCurrentLevelState();

    // 일반 스테이지의 핵심 오염체를 찾고 파괴 이벤트를 구독한다.
    bool RegisterStageClearTarget();

    // 등록된 핵심 오염체가 파괴되면 이번 스테이지를 완료한다.
    UFUNCTION()
    void HandleStageClearTargetDestroyed(ACorruptionObject* DestroyedCorruption);

    // 일반 스테이지 1~4의 레벨 이름을 진행 순서대로 설정한다.
    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    TArray<FName> StageLevelNames;

    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    FName LobbyLevelName = NAME_None;

    UPROPERTY(EditDefaultsOnly, Category = "Level Settings")
    FName BossLevelName = NAME_None;

    // 일반 스테이지 클리어 시 미보유 봉인문을 획득할 확률이다.
    // 0.0은 획득 불가, 1.0은 반드시 획득이다.
    UPROPERTY(
        EditDefaultsOnly,
        Category = "Stage Reward",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float SealDropChance = 0.25f;

    // 일반 스테이지 1~4에서 지급할 강화북 종류를 순서대로 설정한다.
    // 배열 인덱스는 StageIndex와 같다.
    UPROPERTY(EditDefaultsOnly, Category = "Stage Reward")
    TArray<ESkillBookType> StageRewardBookTypes;

    // 핵심 오염체의 수명을 유지하지 않는 약한 참조
    UPROPERTY(Transient)
    TWeakObjectPtr<ACorruptionObject> StageClearTarget;

    // 과거 클리어 기록과 별개로 이번 입장의 중복 처리를 방지.
    bool bClearProcessedThisVisit = false;

    // 보스 스테이지의 클리어 대상을 찾고 사망 이벤트를 구독한다.
    bool RegisterBossClearTarget();

    // 등록된 보스의 사망 알림을 받아 클리어를 처리한다.
    UFUNCTION()
    void HandleBossClearTargetDied(AMonsterBase* DeadMonster);

    // 보스의 수명을 유지하지 않는 약한 참조다.
    UPROPERTY(Transient)
    TWeakObjectPtr<ABossBase> BossClearTarget;
};