// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Interaction/PickupItemBase.h"
#include "TheLastPageGameInstance.generated.h"

/**
 * 
 */
UCLASS()
class THELASTPAGE_API UTheLastPageGameInstance : public UGameInstance
{
	GENERATED_BODY()
	
public:
    UTheLastPageGameInstance();

    // 유효한 스킬 책의 보유 수량을 1 증가시키고 처리 성공 여부를 반환
    UFUNCTION(BlueprintCallable, Category = "Skill Book")
    bool TryCollectSkillBook(ESkillBookType SkillBookType);

    // 해당 스킬 책의 보유 수량을 반환하고 지원하지 않는 종류는 0을 반환
    UFUNCTION(BlueprintPure, Category = "Skill Book")
    int32 GetSkillBookCount(ESkillBookType SkillBookType) const;

private:
    // 실행 중 유지하는 책 수량이며, 파일 저장은 별도의 SaveGame에서 처리
    UPROPERTY(Transient)
    TMap<ESkillBookType, int32> SkillBookCounts;
};
