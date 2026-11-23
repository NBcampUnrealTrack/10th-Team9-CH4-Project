// TheLastPageSaveGame.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Interaction/PickupItemBase.h"
#include "Interaction/NPCDialogueTypes.h"
#include "TheLastPageCharacter.h"
#include "TheLastPageSaveGame.generated.h"


UCLASS()
class THELASTPAGE_API UTheLastPageSaveGame : public USaveGame
{
	GENERATED_BODY()
	
public:
    // 저장 시점에 보유한 스킬북 수량을 책 종류별로 기록
    UPROPERTY(SaveGame)
    TMap<ESkillBookType, int32> SkillBookCounts;

    // 저장 시점의 강화 레벨을 플레이어 스킬별로 기록
    UPROPERTY(SaveGame)
    TMap<EPlayerSkill, int32> SkillUpgradeLevels;

    // 저장 시점까지 클리어한 일반 스테이지의 인덱스를 기록한다.
    UPROPERTY(SaveGame)
    TSet<int32> ClearedStageIndices;

    // 현재 순서의 메인 퀘스트 진행 상태. 0~3은 일반 스테이지, 4는 메인 퀘스트 완료.
    UPROPERTY(SaveGame)
    int32 MainQuestStageIndex = 0;

    UPROPERTY(SaveGame)
    EQuestState MainQuestState = EQuestState::NotStarted;

    // 보스 클리어 기록과 보유한 스테이지별 고유 봉인문 ID.
    UPROPERTY(SaveGame)
    bool bBossStageCleared = false;

    UPROPERTY(SaveGame)
    TSet<FName> CollectedSealIds;
};
