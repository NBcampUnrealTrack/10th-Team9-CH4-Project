// TheLastPageGameInstance.cpp


#include "TheLastPageGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TheLastPageGameState.h"
#include "TheLastPageSaveGame.h"

namespace
{
    const FString ProgressSlotName = TEXT("TheLastPage_Progress");
    constexpr int32 ProgressUserIndex = 0;

    bool IsValidQuestState(EQuestState State)
    {
        switch (State)
        {
        case EQuestState::NotStarted:
        case EQuestState::InProgress:
        case EQuestState::ReadyToTurnIn:
        case EQuestState::Completed:
            return true;
        default:
            return false;
        }
    }

    bool HasAllNormalStagesCleared(const TSet<int32>& ClearedStageIndices)
    {
        for (int32 StageIndex = 0; StageIndex < UTheLastPageGameInstance::NormalStageCount; ++StageIndex)
        {
            if (!ClearedStageIndices.Contains(StageIndex))
            {
                return false;
            }
        }

        return true;
    }
}

UTheLastPageGameInstance::UTheLastPageGameInstance()
{
    // 지원하는 네 종류만 등록하여 수집, 차감하고 None과 잘못된 값의 수집을 차단한다.
    SkillBookCounts.Add(ESkillBookType::Heal, 0);
    SkillBookCounts.Add(ESkillBookType::Area, 0);
    SkillBookCounts.Add(ESkillBookType::Single, 0);
    SkillBookCounts.Add(ESkillBookType::Wide, 0);

    // 강화 데스크가 지원하는 네 스킬 4종과 강화 상태 0강으로 시작.
    SkillUpgradeLevels.Add(EPlayerSkill::Heal, 0);
    SkillUpgradeLevels.Add(EPlayerSkill::AreaAttack, 0);
    SkillUpgradeLevels.Add(EPlayerSkill::SingleAttack, 0);
    SkillUpgradeLevels.Add(EPlayerSkill::WideAttack, 0);
}

// 스킬북 추가하기 위한 함수
bool UTheLastPageGameInstance::TryCollectSkillBook(
    ESkillBookType SkillBookType)
{
    // 월드에서 책 한 권을 획득할 때도 같은 지급 처리를 사용한다.
    return TryAddSkillBooks(SkillBookType, 1);
}

// 추가해야할 스킬북 타입과 갯수를 판단하는 함수 (일반 스테이지 클리어 시 2권씩 얻게하기 위함.)
bool UTheLastPageGameInstance::TryAddSkillBooks(
    ESkillBookType SkillBookType,
    int32 Amount)
{
    if (Amount <= 0)
    {
        return false;
    }

    int32* BookCount = SkillBookCounts.Find(SkillBookType);

    if (BookCount == nullptr)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("스킬 책 지급 실패: 지원하지 않는 종류입니다. Type=%d"),
            static_cast<int32>(SkillBookType)
        );

        return false;
    }

    // 요청한 수량 전체를 추가할 수 있을 때만 지급한다.
    if (*BookCount > MAX_int32 - Amount)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("스킬 책 지급 실패: 보유량 한도를 초과합니다. Type=%d, Amount=%d"),
            static_cast<int32>(SkillBookType),
            Amount
        );

        return false;
    }

    *BookCount += Amount;
    OnSkillBookCountChanged.Broadcast(SkillBookType, *BookCount);

    return true;
}

// 지원하는 책인지 찾아서 지원한다면 책의 보유량을 반환.
int32 UTheLastPageGameInstance::GetSkillBookCount(ESkillBookType SkillBookType) const
{
    const int32* BookCount = SkillBookCounts.Find(SkillBookType);

    if (BookCount == nullptr)
    {
        return 0;
    }

    return *BookCount;
}


bool UTheLastPageGameInstance::TryConsumeSkillBooks(
    ESkillBookType SkillBookType,
    int32 Amount)
{
    // 음수 차감으로 보유량이 증가하거나 0권 요청이 성공하는 것을 방지한다.
    // 차감되는 수량은 항상 양수일 것.
    if (Amount <= 0)
    {
        return false;
    }

    // 책 보유량이 nullptr이거나 차감해야한 수량보다 적을 경우 false로 반화하고
    int32* BookCount = SkillBookCounts.Find(SkillBookType);
    if (BookCount == nullptr || *BookCount < Amount)
    {
        return false;
    }

    // 조건에 안 걸렸을 경우, 보유량을 Amount만큼 차감 후 보유량이 갱신 되었음을 알림.
    *BookCount -= Amount;
    OnSkillBookCountChanged.Broadcast(SkillBookType, *BookCount);
    return true;
}

// 현재 스킬의 강화 상태를 조회할 때 사용할 함수.
int32 UTheLastPageGameInstance::GetSkillUpgradeLevel(
    EPlayerSkill Skill) const
{
    // 지원하는 스킬인지 찾은 후 지원하지 않는 스킬이라면 INDEX_NONE(-1)로 반환하여
    // 강화 테이블쪽 코드 중 조건인 if(RequiredCount <= 0) return false; 로 강화가 진행되지 않도록 함.
    const int32* CurrentLevel = SkillUpgradeLevels.Find(Skill);
    if (CurrentLevel == nullptr)
    {
        return INDEX_NONE;
    }

    return *CurrentLevel;
}

// 지원하는 스킬인지 확인하여서 너가 찾으려는 스킬의 레벨은 아예 없는 것이거나 음수 단위의 레벨일 경우 false.
// 지원이 되는 스킬이고 지원이 되는 NewLevel이라면 현재 레벨로 갱신해주는 함수 
bool UTheLastPageGameInstance::SetSkillUpgradeLevel(
    EPlayerSkill Skill,
    int32 NewLevel)
{
    int32* CurrentLevel = SkillUpgradeLevels.Find(Skill);
    if (CurrentLevel == nullptr || NewLevel < 0)
    {
        return false;
    }

    *CurrentLevel = NewLevel;
    return true;
}

bool UTheLastPageGameInstance::MarkStageCleared(int32 StageIndex)
{
    if (StageIndex < 0 || StageIndex >= NormalStageCount)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("클리어 기록 실패: 잘못된 스테이지 인덱스입니다. Index=%d"),
            StageIndex
        );

        return false;
    }

    ClearedStageIndices.Add(StageIndex);

    return true;
}

bool UTheLastPageGameInstance::IsStageCleared(int32 StageIndex) const
{
    if (StageIndex < 0 || StageIndex >= NormalStageCount)
    {
        return false;
    }

    return ClearedStageIndices.Contains(StageIndex);
}

int32 UTheLastPageGameInstance::GetMainQuestStageIndex() const
{
    return MainQuestStageIndex;
}

EQuestState UTheLastPageGameInstance::GetMainQuestState() const
{
    return MainQuestState;
}

bool UTheLastPageGameInstance::StartMainQuest()
{
    if (MainQuestStageIndex < 0
        || MainQuestStageIndex >= NormalStageCount
        || MainQuestState != EQuestState::NotStarted)
    {
        return false;
    }

    MainQuestState = EQuestState::InProgress;
    OnMainQuestStateChanged.Broadcast(MainQuestStageIndex, MainQuestState);
    return true;
}

bool UTheLastPageGameInstance::MarkMainQuestReadyToTurnIn(int32 StageIndex)
{
    if (StageIndex < 0
        || StageIndex >= NormalStageCount
        || StageIndex != MainQuestStageIndex
        || MainQuestState != EQuestState::InProgress
        || !IsStageCleared(StageIndex))
    {
        return false;
    }

    MainQuestState = EQuestState::ReadyToTurnIn;
    OnMainQuestStateChanged.Broadcast(MainQuestStageIndex, MainQuestState);
    return true;
}

bool UTheLastPageGameInstance::TurnInMainQuest()
{
    if (MainQuestStageIndex < 0
        || MainQuestStageIndex >= NormalStageCount
        || MainQuestState != EQuestState::ReadyToTurnIn)
    {
        return false;
    }

    ++MainQuestStageIndex;
    MainQuestState = MainQuestStageIndex == NormalStageCount
        ? EQuestState::Completed
        : EQuestState::NotStarted;

    OnMainQuestStateChanged.Broadcast(MainQuestStageIndex, MainQuestState);
    return true;
}

bool UTheLastPageGameInstance::CanEnterStage(int32 StageIndex) const
{
    if (StageIndex < 0 || StageIndex >= NormalStageCount)
    {
        return false;
    }

    // 과거에 클리어한 스테이지는 봉인문 재도전을 위해 다시 입장할 수 있다.
    if (IsStageCleared(StageIndex))
    {
        return true;
    }

    return StageIndex == MainQuestStageIndex
        && MainQuestState == EQuestState::InProgress;
}

bool UTheLastPageGameInstance::CanEnterBossStage() const
{
    return MainQuestStageIndex == NormalStageCount
        && MainQuestState == EQuestState::Completed
        && HasAllNormalStagesCleared(ClearedStageIndices);
}

bool UTheLastPageGameInstance::MarkBossStageCleared()
{
    if (bBossStageCleared)
    {
        return true;
    }

    if (!CanEnterBossStage())
    {
        return false;
    }

    bBossStageCleared = true;
    OnBossStageClearStateChanged.Broadcast(true);
    return true;
}

bool UTheLastPageGameInstance::IsBossStageCleared() const
{
    return bBossStageCleared;
}

bool UTheLastPageGameInstance::TryCollectSeal(FName SealId)
{
    if (SealId.IsNone() || CollectedSealIds.Contains(SealId))
    {
        return false;
    }

    CollectedSealIds.Add(SealId);
    OnSealCollectionChanged.Broadcast(SealId, true);
    return true;
}

bool UTheLastPageGameInstance::HasCollectedSeal(FName SealId) const
{
    return !SealId.IsNone() && CollectedSealIds.Contains(SealId);
}

int32 UTheLastPageGameInstance::GetCollectedSealCount() const
{
    return CollectedSealIds.Num();
}

EEndingType UTheLastPageGameInstance::GetAvailableEndingType() const
{
    // 봉인문을 모두 모았더라도 보스 클리어하기 전에는 엔딩 제공 X.
    if (!IsBossStageCleared())
    {
        return EEndingType::None;
    }

    int32 CollectedStageSealCount = 0;

    for (int32 StageIndex = 0; StageIndex < NormalStageCount; ++StageIndex)
    {
        const FName SealId(
            *FString::Printf(TEXT("StageSeal_%d"), StageIndex)
        );

        if (HasCollectedSeal(SealId))
        {
            ++CollectedStageSealCount;
        }
    }
    
    if (CollectedStageSealCount == NormalStageCount)
    {
        return EEndingType::TrueEnding;
    }

    return EEndingType::NormalEnding;
}

void UTheLastPageGameInstance::ResetProgressForNewGame()
{
    // 새 게임 시작시 조작 가이드에 대한 필요 여부를 true로 만들어줌.
    bPendingControlsGuide = true;

    for (TPair<ESkillBookType, int32>& Entry : SkillBookCounts)
    {
        if (Entry.Value != 0)
        {
            Entry.Value = 0;
            OnSkillBookCountChanged.Broadcast(Entry.Key, 0);
        }
    }

    for (TPair<EPlayerSkill, int32>& Entry : SkillUpgradeLevels)
    {
        Entry.Value = 0;
    }

    ClearedStageIndices.Empty();
    MainQuestStageIndex = 0;
    MainQuestState = EQuestState::NotStarted;
    bBossStageCleared = false;

    const TSet<FName> PreviousSealIds = MoveTemp(CollectedSealIds);
    CollectedSealIds.Empty();
    for (FName SealId : PreviousSealIds)
    {
        OnSealCollectionChanged.Broadcast(SealId, false);
    }

    OnMainQuestStateChanged.Broadcast(MainQuestStageIndex, MainQuestState);
    OnBossStageClearStateChanged.Broadcast(false);
    OnProgressReset.Broadcast();
}

bool UTheLastPageGameInstance::ConsumePendingControlsGuide()
{
    const bool bShouldShowGuide = bPendingControlsGuide;
    bPendingControlsGuide = false;
    return bShouldShowGuide;
}

// 현재의 상황에서 Save가 가능한 상황인지 파악하는 함수
bool UTheLastPageGameInstance::CanSaveProgress() const
{
    const UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return false;
    }

    const ATheLastPageGameState* GameState =
        World->GetGameState<ATheLastPageGameState>();

    if (!IsValid(GameState))
    {
        return false;
    }

    // 로비에서도 준비 중이거나 레벨 전환 중이면 저장하지 않는다.
    return GameState->GetCurrentLevelType() == ELevelType::Lobby
        && GameState->GetStagePhase() == EStagePhase::Playing;
}

// 이어받기 할 Save Date가 있는가? 파악하는 함수
bool UTheLastPageGameInstance::HasSaveData() const
{
    return UGameplayStatics::DoesSaveGameExist(
        ProgressSlotName,
        ProgressUserIndex
    );
}

bool UTheLastPageGameInstance::IsSkillUnlocked(
    EPlayerSkill Skill) const
{

#if WITH_EDITOR
    // 에디터에서 스킬 테스트 시 모든 스킬을 임시 해금한다.
    return true;
#else

    switch (Skill)
    {
    case EPlayerSkill::Heal:
        return MainQuestStageIndex >= 1;

    case EPlayerSkill::AreaAttack:
        return MainQuestStageIndex >= 2;

    case EPlayerSkill::SingleAttack:
        return MainQuestStageIndex >= 3;

    case EPlayerSkill::WideAttack:
        return MainQuestStageIndex >= 4;

    default:
        return false;
    }
#endif
}

// Save한 후 성공 여부를 반환하는 함수
bool UTheLastPageGameInstance::SaveProgress()
{
    // UI를 거치지 않은 직접 호출에도 같은 저장 제한을 적용한다.
    // Save 가능한 상태인지 확인.
    if (!CanSaveProgress())
    {
        return false;
    }

    // 상태 확인 후 SaveData를 생성
    UTheLastPageSaveGame* SaveData = Cast<UTheLastPageSaveGame>(
        UGameplayStatics::CreateSaveGameObject(
            UTheLastPageSaveGame::StaticClass()
        )
    );
    // SaveData 생성의 유효성 검사
    if (!IsValid(SaveData))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("진행 데이터 저장 실패: SaveGame 생성 실패")
        );

        return false;
    }

    // SaveData의 값들을 현재의 값들로 초기화.
    SaveData->SkillBookCounts = SkillBookCounts;
    SaveData->SkillUpgradeLevels = SkillUpgradeLevels;
    SaveData->ClearedStageIndices = ClearedStageIndices;
    SaveData->MainQuestStageIndex = MainQuestStageIndex;
    SaveData->MainQuestState = MainQuestState;
    SaveData->bBossStageCleared = bBossStageCleared;
    SaveData->CollectedSealIds = CollectedSealIds;

    // SaveData를 슬롯 이름, 인덱스로 하여 저장이 잘되었는지 여부를 bool로 반환
    const bool bSaved = UGameplayStatics::SaveGameToSlot(
        SaveData,
        ProgressSlotName,
        ProgressUserIndex
    );

    // 잘 저장되었는지 bool값에 따라 성공/ 실패 반환
    if (!bSaved)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("진행 데이터 저장 실패: 슬롯 기록 실패")
        );
    }

    return bSaved;
}


bool UTheLastPageGameInstance::LoadProgress()
{
    if (!HasSaveData())
    {
        return false;
    }

    const UTheLastPageSaveGame* SaveData = Cast<UTheLastPageSaveGame>(
        UGameplayStatics::LoadGameFromSlot(
            ProgressSlotName,
            ProgressUserIndex
        )
    );

    if (!IsValid(SaveData))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("진행 데이터 불러오기 실패: 파일 또는 클래스 확인 필요")
        );

        return false;
    }

    // 현재 등록된 종류만 복원하며, 저장 파일에 없는 항목은 0으로 처리한다.
    TMap<ESkillBookType, int32> LoadedBookCounts;

    for (const TPair<ESkillBookType, int32>& Entry : SkillBookCounts)
    {
        const int32* SavedCount =
            SaveData->SkillBookCounts.Find(Entry.Key);

        const int32 NewCount = SavedCount != nullptr ? *SavedCount : 0;

        if (NewCount < 0)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("진행 데이터 불러오기 실패: 음수 스킬북 보유량")
            );

            return false;
        }

        LoadedBookCounts.Add(Entry.Key, NewCount);
    }

    TMap<EPlayerSkill, int32> LoadedUpgradeLevels;

    for (const TPair<EPlayerSkill, int32>& Entry : SkillUpgradeLevels)
    {
        const int32* SavedLevel =
            SaveData->SkillUpgradeLevels.Find(Entry.Key);

        const int32 NewLevel = SavedLevel != nullptr ? *SavedLevel : 0;

        if (NewLevel < 0)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("진행 데이터 불러오기 실패: 음수 강화 레벨")
            );

            return false;
        }

        LoadedUpgradeLevels.Add(Entry.Key, NewLevel);
    }

    TSet<int32> LoadedClearedStageIndices;

    for (int32 StageIndex : SaveData->ClearedStageIndices)
    {
        if (StageIndex < 0 || StageIndex >= NormalStageCount)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("진행 데이터 불러오기 실패: 잘못된 클리어 스테이지 인덱스입니다. Index=%d"),
                StageIndex
            );

            return false;
        }

        LoadedClearedStageIndices.Add(StageIndex);
    }

    const int32 LoadedMainQuestStageIndex = SaveData->MainQuestStageIndex;
    const EQuestState LoadedMainQuestState = SaveData->MainQuestState;

    if (LoadedMainQuestStageIndex < 0
        || LoadedMainQuestStageIndex > NormalStageCount
        || !IsValidQuestState(LoadedMainQuestState))
    {
        UE_LOG(LogTemp, Warning, TEXT("진행 데이터 불러오기 실패: 메인 퀘스트 상태가 잘못되었습니다."));
        return false;
    }

    const bool bFinalMainQuestCompleted =
        LoadedMainQuestStageIndex == NormalStageCount
        && LoadedMainQuestState == EQuestState::Completed
        && HasAllNormalStagesCleared(LoadedClearedStageIndices);

    const bool bIntermediateMainQuestStateValid =
        LoadedMainQuestStageIndex < NormalStageCount
        && LoadedMainQuestState != EQuestState::Completed
        && (LoadedMainQuestState != EQuestState::ReadyToTurnIn
            || LoadedClearedStageIndices.Contains(LoadedMainQuestStageIndex));

    if (!bFinalMainQuestCompleted && !bIntermediateMainQuestStateValid)
    {
        UE_LOG(LogTemp, Warning, TEXT("진행 데이터 불러오기 실패: 메인 퀘스트 단계와 상태가 일치하지 않습니다."));
        return false;
    }

    TSet<FName> LoadedSealIds;
    for (FName SealId : SaveData->CollectedSealIds)
    {
        if (SealId.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("진행 데이터 불러오기 실패: 봉인문 ID가 비어 있습니다."));
            return false;
        }

        LoadedSealIds.Add(SealId);
    }

    if (SaveData->bBossStageCleared
        && (!bFinalMainQuestCompleted
            || !HasAllNormalStagesCleared(LoadedClearedStageIndices)))
    {
        UE_LOG(LogTemp, Warning, TEXT("진행 데이터 불러오기 실패: 보스 클리어 조건이 충족되지 않았습니다."));
        return false;
    }

    // 모든 검증이 끝나기 전에는 현재 데이터를 변경하지 않는다.
    const TMap<ESkillBookType, int32> PreviousBookCounts = SkillBookCounts;
    const int32 PreviousMainQuestStageIndex = MainQuestStageIndex;
    const EQuestState PreviousMainQuestState = MainQuestState;
    const bool bPreviousBossStageCleared = bBossStageCleared;
    const TSet<FName> PreviousSealIds = CollectedSealIds;

    bPendingControlsGuide = false;
    SkillBookCounts = LoadedBookCounts;
    SkillUpgradeLevels = MoveTemp(LoadedUpgradeLevels);
    ClearedStageIndices = MoveTemp(LoadedClearedStageIndices);
    MainQuestStageIndex = LoadedMainQuestStageIndex;
    MainQuestState = LoadedMainQuestState;
    bBossStageCleared = SaveData->bBossStageCleared;
    CollectedSealIds = MoveTemp(LoadedSealIds);

    // 두 맵을 모두 반영한 후 변경된 책 수량을 알린다.
    for (const TPair<ESkillBookType, int32>& Entry : LoadedBookCounts)
    {
        const int32* PreviousCount = PreviousBookCounts.Find(Entry.Key);

        if (PreviousCount == nullptr || *PreviousCount != Entry.Value)
        {
            OnSkillBookCountChanged.Broadcast(Entry.Key, Entry.Value);
        }
    }

    if (PreviousMainQuestStageIndex != MainQuestStageIndex
        || PreviousMainQuestState != MainQuestState)
    {
        OnMainQuestStateChanged.Broadcast(MainQuestStageIndex, MainQuestState);
    }

    if (bPreviousBossStageCleared != bBossStageCleared)
    {
        OnBossStageClearStateChanged.Broadcast(bBossStageCleared);
    }

    for (FName SealId : PreviousSealIds)
    {
        if (!CollectedSealIds.Contains(SealId))
        {
            OnSealCollectionChanged.Broadcast(SealId, false);
        }
    }

    for (FName SealId : CollectedSealIds)
    {
        if (!PreviousSealIds.Contains(SealId))
        {
            OnSealCollectionChanged.Broadcast(SealId, true);
        }
    }

    // 책 수량이 같더라도 강화 정보 등 전체 화면을 다시 조회할 수 있게 한다.
    OnProgressLoaded.Broadcast();

    return true;
}

