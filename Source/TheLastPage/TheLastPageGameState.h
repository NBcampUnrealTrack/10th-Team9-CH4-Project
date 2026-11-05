// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TheLastPageGameState.generated.h"


// 현재 맵의 역할을 구분한다.
UENUM(BlueprintType)
enum class ELevelType : uint8
{
    None        UMETA(DisplayName = "미설정"),
    MainMenu    UMETA(DisplayName = "메인 메뉴"),
    Lobby       UMETA(DisplayName = "로비"),
    NormalStage UMETA(DisplayName = "일반 스테이지"),
    BossStage   UMETA(DisplayName = "보스 스테이지"),
    Ending      UMETA(DisplayName = "엔딩")
};

// 현재 맵에서의 진행 단계를 나타낸다.
UENUM(BlueprintType)
enum class EStagePhase : uint8
{
    Preparing     UMETA(DisplayName = "준비 중"),
    Playing       UMETA(DisplayName = "진행 중"),
    Cleared       UMETA(DisplayName = "클리어"),
    Transitioning UMETA(DisplayName = "전환 중")
};

/**
 * 
 */
UCLASS()
class THELASTPAGE_API ATheLastPageGameState : public AGameStateBase
{
	GENERATED_BODY()
	
public:
    // 맵 정보를 설정하고 진행 단계를 준비 상태로 초기화한다.
    // 일반 스테이지는 0 이상의 인덱스, 나머지는 INDEX_NONE을 전달한다.
    bool InitializeStageState(
        ELevelType LevelType,
        int32 StageIndex
    );

    // 진행 단계를 변경한다. 변경 가능 시점은 호출하는 GameMode가 판단한다.
    void SetStagePhase(EStagePhase NewPhase);

    // 현재 맵의 종류를 반환한다.
    UFUNCTION(BlueprintPure, Category = "Stage")
    ELevelType GetCurrentLevelType() const;

    // 일반 스테이지가 아닌 경우 INDEX_NONE을 반환한다.
    UFUNCTION(BlueprintPure, Category = "Stage")
    int32 GetCurrentStageIndex() const;

    // 현재 진행 단계를 반환한다.
    UFUNCTION(BlueprintPure, Category = "Stage")
    EStagePhase GetStagePhase() const;

private:
    UPROPERTY(Transient)
    ELevelType CurrentLevelType = ELevelType::None;

    UPROPERTY(Transient)
    int32 CurrentStageIndex = INDEX_NONE;

    UPROPERTY(Transient)
    EStagePhase StagePhase = EStagePhase::Preparing;
};
