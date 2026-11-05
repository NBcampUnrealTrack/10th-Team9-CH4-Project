// Fill out your copyright notice in the Description page of Project Settings.


#include "TheLastPageGameInstance.h"

UTheLastPageGameInstance::UTheLastPageGameInstance()
{
    // 지원하는 네 종류만 등록하여 None과 잘못된 값의 수집을 차단한다.
    SkillBookCounts.Add(ESkillBookType::Heal, 0);
    SkillBookCounts.Add(ESkillBookType::Area, 0);
    SkillBookCounts.Add(ESkillBookType::Single, 0);
    SkillBookCounts.Add(ESkillBookType::StrongArea, 0);
}

bool UTheLastPageGameInstance::TryCollectSkillBook(ESkillBookType SkillBookType)
{
    int32* BookCount = SkillBookCounts.Find(SkillBookType);

    if (BookCount == nullptr)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("스킬 책 수집 실패: 지원하지 않는 종류입니다. Type=%d"),
            static_cast<int32>(SkillBookType)
        );

        return false;
    }

    // 정수 범위를 넘어서 수량이 잘못된 값으로 변경되는 것을 방지한다.
    if (*BookCount >= MAX_int32)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("스킬 책 수집 실패: 보유 수량이 최대값입니다. Type=%d"),
            static_cast<int32>(SkillBookType)
        );

        return false;
    }

    ++(*BookCount);

    return true;
}

int32 UTheLastPageGameInstance::GetSkillBookCount(ESkillBookType SkillBookType) const
{
    const int32* BookCount = SkillBookCounts.Find(SkillBookType);

    if (BookCount == nullptr)
    {
        return 0;
    }

    return *BookCount;
}