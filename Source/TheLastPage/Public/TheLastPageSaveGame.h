// TheLastPageSaveGame.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Interaction/PickupItemBase.h"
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
};
