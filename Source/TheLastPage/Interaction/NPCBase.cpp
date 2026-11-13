#include "Interaction/NPCBase.h"
#include "Interaction/NPCDialogueTypes.h"
#include "Interaction/InteractionComponent.h"
#include "TheLastPageGameInstance.h"
#include "Kismet/GameplayStatics.h"

ANPCBase::ANPCBase()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneComp);
}


void ANPCBase::Interact_Implementation(AActor* Interactor)
{
    // 상호작용을 요청한 액터의 유효성 검사
    if (!IsValid(Interactor))
    {
        return;
    }

    // 플레이어의 상호작용 컴포넌트 가져오기
    UInteractionComponent* InteractionComp =
        Interactor->FindComponentByClass<UInteractionComponent>();

    if (!IsValid(InteractionComp))
    {
        return;
    }

    // 퀘스트 및 엔딩 진행도를 관리하는 GameInstance 가져오기
    UTheLastPageGameInstance* GameInstance =
        Cast<UTheLastPageGameInstance>(
            UGameplayStatics::GetGameInstance(GetWorld()));

    if (!IsValid(GameInstance))
    {
        return;
    }

    // 현재 출력할 대사 배열
    const TArray<FDialogueLine>* SelectedLine = nullptr;

    // 현재 메인 퀘스트 진행 단계와 상태
    const int32 QuestStage = GameInstance->GetMainQuestStageIndex();
    const EQuestState QuestState = GameInstance->GetMainQuestState();

    // 현재 엔딩 조건 확인
    const EEndingType Ending = GameInstance->GetAvailableEndingType();

    // 메인 NPC는 엔딩 대사를 가장 우선적으로 선택한다.
    if (bIsMainNPC)
    {
        if (Ending == EEndingType::NormalEnding)
        {
            SelectedLine = &NormalEndingDialogues;
        }
        else if (Ending == EEndingType::TrueEnding)
        {
            SelectedLine = &TrueEndingDialogues;
        }
    }

    // 엔딩 대사가 선택되지 않았다면 일반 대사 선택
    if (SelectedLine == nullptr)
    {
        // 기본적으로 현재 퀘스트 단계를 사용한다.
        int32 DialogueStage = QuestStage;

        // 현재 구역 클리어 후 보고 대기 상태라면
        // 다음 구역의 메인 대사를 출력한다.
        if (QuestState == EQuestState::ReadyToTurnIn)
        {
            DialogueStage = QuestStage + 1;
        }

        // 해당 단계에 등록된 대사 묶음 찾기
        const FStageDialogue* SelectedDialogue =
            FindStageDialogue(DialogueStage);

        if (!SelectedDialogue)
        {
            return;
        }

        // 퀘스트 진행 중 또는 모든 일반 구역 완료 상태라면
        // 재대화 안내 멘트를 출력한다.
        if (QuestState == EQuestState::InProgress ||
            QuestState == EQuestState::Completed)
        {
            SelectedLine = &SelectedDialogue->RepeatDialogueLines;
        }
        else
        {
            // 최초 대화 또는 다음 구역으로 넘어가는 메인 대화
            SelectedLine = &SelectedDialogue->DialogueLines;
        }
    }

    // 출력할 대사가 없다면 상호작용 종료
    if (SelectedLine == nullptr || SelectedLine->IsEmpty())
    {
        return;
    }

    // 아직 출력할 대사가 남아 있다면
    if (SelectedLine->IsValidIndex(CurrentDialogueIndex))
    {
        // 현재 인덱스에 해당하는 대사 가져오기
        const FDialogueLine& Dialogue =
            (*SelectedLine)[CurrentDialogueIndex];

        // 디버그 로그 출력
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("NPC Dialogue [%d] : %s"),
            CurrentDialogueIndex,
            *Dialogue.DialogueText.ToString()
        );

        // 현재 대사를 UI에 전달
        InteractionComp->NotifyDialogueLine(Dialogue);

        // 다음 대사 인덱스로 이동
        CurrentDialogueIndex++;
    }
    else
    {
        // 모든 대사를 출력했으므로 대화 종료
        UE_LOG(LogTemp, Warning, TEXT("대화종료"));

        // 대화 종료 이벤트 전달
        InteractionComp->NotifyDialogueEnded();

        // 메인 NPC의 엔딩 대화 완료 처리
        if (bIsMainNPC && Ending != EEndingType::None)
        {
            InteractionComp->NotifyEndingDialogueCompleted(Ending);
        }

        // 엔딩이 아닌 메인 NPC 대화에서 퀘스트 진행 처리
        if (bIsMainNPC && Ending == EEndingType::None)
        {
            if (QuestState == EQuestState::ReadyToTurnIn)
            {
                // 현재 구역 퀘스트 완료 보고
                if (GameInstance->TurnInMainQuest())
                {
                    // 다음 구역이 존재하면 퀘스트 시작
                    // 마지막 일반 구역 완료 시에는 Completed이므로 시작되지 않음
                    GameInstance->StartMainQuest();
                }
            }
            else if (QuestState == EQuestState::NotStarted)
            {
                // 첫 메인 대화 종료 후 퀘스트 시작
                GameInstance->StartMainQuest();
            }

            // InProgress, Completed에서는 퀘스트 상태를 변경하지 않는다.
        }

        // 다음 대화를 처음부터 출력하도록 초기화
        CurrentDialogueIndex = 0;
    }
}


// NPC가 현재 상호작용 가능한 상태인지 검사
bool ANPCBase::CanInteract_Implementation(AActor* Interactor)
{
	// 아직 NPC별 제한 조건이 없으므로 상호작용 허용
	return true;
}

// NPC가 허용하는 상호작용 각도를 반환
float ANPCBase::GetInteractionAngle_Implementation()
{
	// NPC에 설정된 각도를 공통 상호작용 시스템에 전달
	return InteractionAngle;
}

float ANPCBase::GetInteractionDistance_Implementation()
{
	return InteractionDistance;
}

// NPC가 플레이어에게 표시할 상호작용 안내 문구 반환
FText ANPCBase::GetInteractionText_Implementation()
{
	return FText::FromString(TEXT("대화하기"));
}

// NPC가 상호작용 대상으로 선택되었을 때 외곽선을 표시할지 결정
bool ANPCBase::ShouldShowInteractionOutline_Implementation()
{
	return true;
}

// 클리어한 스테이지에 해당하는 대사 묶음을 찾아 반환
const FStageDialogue* ANPCBase::FindStageDialogue(int32 ClearedStage)
{
	// 등록된 스테이지별 대사 묶음을 순회
	for (const FStageDialogue& CurrentStage : StageDialogues)
	{
		// 현재 클리어 개수와 일치하는 대사 묶음을 반환
		if (CurrentStage.RequiredStage == ClearedStage)
		{
			return &CurrentStage;
		}
	}

	// 일치하는 대사 묶음이 없으면 nullptr 반환
	return nullptr;
}

void ANPCBase::BeginPlay()
{
	Super::BeginPlay();
	
}
