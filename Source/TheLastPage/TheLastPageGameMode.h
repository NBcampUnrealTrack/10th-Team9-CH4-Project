// TheLastPageGameMode.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TheLastPageGameMode.generated.h"

class ACorruptionObject;

// 일반 스테이지 클리어 처리가 완료되었음을 UI에 알린다.
// StageIndex는 0부터 시작하는 내부 인덱스다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnStageCleared,
    int32, StageIndex
);

UCLASS(abstract)
class ATheLastPageGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATheLastPageGameMode();

public:

    // 로비에서 일반 스테이지 입장이 가능한지 확인한다.
    //
    UFUNCTION(BlueprintPure, Category = "Stage Entry")
    bool CanEnterStage(int32 StageIndex) const;

    // 조건을 다시 확인한 뒤 해당 일반 스테이지로 이동 요청을 보낸다.
    UFUNCTION(BlueprintCallable, Category = "Stage Entry")
    bool RequestEnterStage(int32 StageIndex);

    // 로비에서 보스 스테이지 입장이 가능한지 확인한다.
    UFUNCTION(BlueprintPure, Category = "Stage Entry")
    bool CanEnterBossStage() const;

    // 조건을 다시 확인한 뒤 보스 스테이지로 이동 요청을 보낸다.
    UFUNCTION(BlueprintCallable, Category = "Stage Entry")
    bool RequestEnterBossStage();

    // 이번 일반 스테이지를 클리어하여 로비 복귀가 가능한지 확인한다.
    UFUNCTION(BlueprintPure, Category = "Stage")
    bool CanReturnToLobby() const;

    // 클리어 후 로비 이동을 요청한다.
    // true는 이동 요청을 시작했다는 의미이며, 로비 로딩 완료를 뜻하지 않는다.
    UFUNCTION(BlueprintCallable, Category = "Stage")
    bool RequestReturnToLobby();

    // 클리어 기록과 GameState 반영이 끝난 뒤 발생한다.
    UPROPERTY(BlueprintAssignable, Category = "Stage")
    FOnStageCleared OnStageCleared;

protected:
    virtual void BeginPlay() override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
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

    // 핵심 오염체의 수명을 유지하지 않는 약한 참조
    UPROPERTY(Transient)
    TWeakObjectPtr<ACorruptionObject> StageClearTarget;

    // 과거 클리어 기록과 별개로 이번 입장의 중복 처리를 방지.
    bool bClearProcessedThisVisit = false;
};
