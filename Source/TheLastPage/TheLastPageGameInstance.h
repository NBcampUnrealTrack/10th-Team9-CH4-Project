// TheLastPageGameInstance.h

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Interaction/PickupItemBase.h"
#include "Interaction/NPCDialogueTypes.h"
#include "TheLastPageCharacter.h"
#include "TheLastPageGameInstance.generated.h"

UENUM(BlueprintType)
enum class EEndingType : uint8
{
    None        UMETA(DisplayName = "엔딩 조건 미충족"),
    NormalEnding UMETA(DisplayName = "노멀 엔딩 - 불완전한 봉인"),
    TrueEnding  UMETA(DisplayName = "진 엔딩 - 완전한 봉인")
};

// 책 보유량이 변경되면 해당 책 종류와 변경 후 총보유량을 전달한다.
// 인자로 변경된 스킬북 타입(이름)과 새로 갱신된 갯수를 인자로 넣음.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSkillBookCountChanged,
    ESkillBookType, SkillBookType,
    int32, NewCount
);

// 저장된 진행 데이터의 복원이 모두 끝났음을 알리기 위한 Delegate.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnProgressLoaded);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMainQuestStateChanged,
    int32, MainQuestStageIndex,
    EQuestState, NewState
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSealCollectionChanged,
    FName, SealId,
    bool, bCollected
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnBossStageClearStateChanged,
    bool, bCleared
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnProgressReset);

UCLASS()
class THELASTPAGE_API UTheLastPageGameInstance : public UGameInstance
{
	GENERATED_BODY()
	
public:
    UTheLastPageGameInstance();

    // 현재 기획에서 사용하는 일반 스테이지 수다.
    static constexpr int32 NormalStageCount = 4;

    // 유효한 스킬 책의 보유 수량을 1 증가시키고 처리 성공 여부를 반환
    UFUNCTION(BlueprintCallable, Category = "Skill Book")
    bool TryCollectSkillBook(ESkillBookType SkillBookType);

    // 요청한 수량을 한 번에 추가하고 변경된 총보유량을 알린다.
    // 실패하면 보유량을 변경하지 않는다.
    UFUNCTION(BlueprintCallable, Category = "Skill Book")
    bool TryAddSkillBooks(ESkillBookType SkillBookType, int32 Amount);

    // 해당 스킬 책의 보유 수량을 반환하고 지원하지 않는 종류는 0을 반환
    UFUNCTION(BlueprintPure, Category = "Skill Book")
    int32 GetSkillBookCount(ESkillBookType SkillBookType) const;

    // 보유량이 충분할 때만 요청한 권수를 모두 차감하고 true를 반환한다.
    UFUNCTION(BlueprintCallable, Category = "Skill Book")
    bool TryConsumeSkillBooks(ESkillBookType SkillBookType, int32 Amount);

    // 스킬의 현재 강화 레벨을 반환한다. 지원하지 않는 스킬은 INDEX_NONE을 반환한다.
    UFUNCTION(BlueprintPure, Category = "Skill Upgrade")
    int32 GetSkillUpgradeLevel(EPlayerSkill Skill) const;

    // 강화 데스크에서 결정한 최종 레벨을 기록하고 성공 여부를 반환한다.
    UFUNCTION(BlueprintCallable, Category = "Skill Upgrade")
    bool SetSkillUpgradeLevel(EPlayerSkill Skill, int32 NewLevel);

    // 유효한 스테이지의 클리어 기록을 반영한다.
    // 이미 클리어한 스테이지도 기록이 유지되므로 true를 반환한다.
    bool MarkStageCleared(int32 StageIndex);

    // 해당 일반 스테이지의 클리어 여부를 반환한다.
    UFUNCTION(BlueprintPure, Category = "Stage Progress")
    bool IsStageCleared(int32 StageIndex) const;

    // 현재 순서의 메인 퀘스트를 조회하고 수락/보고 처리한다.
    UFUNCTION(BlueprintPure, Category = "Main Quest")
    int32 GetMainQuestStageIndex() const;

    UFUNCTION(BlueprintPure, Category = "Main Quest")
    EQuestState GetMainQuestState() const;

    UFUNCTION(BlueprintCallable, Category = "Main Quest")
    bool StartMainQuest();

    UFUNCTION(BlueprintCallable, Category = "Main Quest")
    bool MarkMainQuestReadyToTurnIn(int32 StageIndex);

    UFUNCTION(BlueprintCallable, Category = "Main Quest")
    bool TurnInMainQuest();

    // 이미 클리어한 일반 스테이지는 재입장을 허용한다.
    UFUNCTION(BlueprintPure, Category = "Stage Progress")
    bool CanEnterStage(int32 StageIndex) const;

    UFUNCTION(BlueprintPure, Category = "Stage Progress")
    bool CanEnterBossStage() const;

    UFUNCTION(BlueprintCallable, Category = "Stage Progress")
    bool MarkBossStageCleared();

    UFUNCTION(BlueprintPure, Category = "Stage Progress")
    bool IsBossStageCleared() const;

    // SealId는 스테이지별로 고유해야 한다. 이미 보유한 ID는 다시 추가하지 않는다.
    UFUNCTION(BlueprintCallable, Category = "Seal Collection")
    bool TryCollectSeal(FName SealId);

    UFUNCTION(BlueprintPure, Category = "Seal Collection")
    bool HasCollectedSeal(FName SealId) const;

    UFUNCTION(BlueprintPure, Category = "Seal Collection")
    int32 GetCollectedSealCount() const;

    // 보스 클리어와 봉인문 수집 상태를 기준으로 엔딩 종류를 반환한다.
    UFUNCTION(BlueprintPure, Category = "Ending")
    EEndingType GetAvailableEndingType() const;

    // 저장 슬롯은 삭제하지 않고 메모리상의 새 게임 진행만 초기화한다.
    UFUNCTION(BlueprintCallable, Category = "New Game")
    void ResetProgressForNewGame();

    // 새 게임의 첫 로비에서 조작 안내 표시 요청을 한 번 가져온다.
    UFUNCTION(BlueprintCallable, Category = "New Game")
    bool ConsumePendingControlsGuide();

    // 로비 초기화가 완료되어 저장 가능한 상태인지 확인
    UFUNCTION(BlueprintPure, Category = "Save Game")
    bool CanSaveProgress() const;

    // 현재 스킬북 보유량과 강화 레벨을 저장하고 성공 여부를 반환
    UFUNCTION(BlueprintCallable, Category = "Save Game")
    bool SaveProgress();

    // 불러오기한 저장 데이터를 검증한 뒤 복원하고 성공 여부를 반환
    UFUNCTION(BlueprintCallable, Category = "Save Game")
    bool LoadProgress();

    // 이어하기 버튼을 눌렀을 때 사용할 저장 슬롯 존재 여부를 반환
    UFUNCTION(BlueprintPure, Category = "Save Game")
    bool HasSaveData() const;

    // 회복 스킬은 기본 해금 상태, 나머지는 메인 퀘스트 완료 보고 진행도로 판단한다.
    UFUNCTION(BlueprintPure, Category = "Skill Unlock")
    bool IsSkillUnlocked(EPlayerSkill Skill) const;

    // TryConsumeSkillBooks함수 안에서 책 보유량이 바뀌면 해당 책의 보유량을 갱신되었음을 UI가 알 수 있도록
    // UI가 책 수량 변경을 구독할 때 사용한다.
    UPROPERTY(BlueprintAssignable, Category = "Skill Book")
    FOnSkillBookCountChanged OnSkillBookCountChanged;

    // 두 데이터의 복원이 끝난 뒤 UI 등의 구독자에게 알림(Delegate로 UI한테 갱신했다고 알림)
    UPROPERTY(BlueprintAssignable, Category = "Save Game")
    FOnProgressLoaded OnProgressLoaded;

    UPROPERTY(BlueprintAssignable, Category = "Main Quest")
    FOnMainQuestStateChanged OnMainQuestStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "Seal Collection")
    FOnSealCollectionChanged OnSealCollectionChanged;

    UPROPERTY(BlueprintAssignable, Category = "Stage Progress")
    FOnBossStageClearStateChanged OnBossStageClearStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "New Game")
    FOnProgressReset OnProgressReset;

private:
    // 실행 중 유지하는 책 수량이며, 파일 저장은 별도의 SaveGame에서 처리
    // 책 보유량 저장 Map
    UPROPERTY(Transient)
    TMap<ESkillBookType, int32> SkillBookCounts;

    // 플레이어 스킬별 강화 레벨을 레벨 이동 중에도 유지한다.
    // 지금 스킬들 강화 상태 저장 Map
    UPROPERTY(Transient)
    TMap<EPlayerSkill, int32> SkillUpgradeLevels;

    // 과거에 클리어한 일반 스테이지의 인덱스를 중복 없이 보관한다.
    UPROPERTY(Transient)
    TSet<int32> ClearedStageIndices;

    UPROPERTY(Transient)
    int32 MainQuestStageIndex = 0;

    UPROPERTY(Transient)
    EQuestState MainQuestState = EQuestState::NotStarted;

    UPROPERTY(Transient)
    bool bBossStageCleared = false;

    UPROPERTY(Transient)
    TSet<FName> CollectedSealIds;

    // 새 게임을 시작한 뒤 첫 로비에서만 사용하는 임시 상태.
    UPROPERTY(Transient)
    bool bPendingControlsGuide = false;
};
