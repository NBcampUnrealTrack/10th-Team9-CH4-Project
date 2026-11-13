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

// NPC와 상호작용했을 때 실행되는 함수
void ANPCBase::Interact_Implementation(AActor* Interactor)
{
	// 상호작용을 요청한 액터가 유효한지 검사
	if (!IsValid(Interactor))
	{
		return;
	}

	// 상호작용한 액터에서 IntreractionComponent를 찾아 가져온다.
	UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>();
	// 컴포넌트가 없다면 대화를 진행하지 않음
	if (!IsValid(InteractionComp))
	{
		return;
	}

	// 스테이지 클리어 기록을 확인하기 위해 게임 인스턴스를 가져온다
	UTheLastPageGameInstance* GameInstance = Cast<UTheLastPageGameInstance>(
		UGameplayStatics::GetGameInstance(GetWorld())
	);

	if (!IsValid(GameInstance))
	{
		return;
	}

	const TArray<FDialogueLine>* SelectedLine = nullptr;

	EEndingType Ending = GameInstance->GetAvailableEndingType();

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

	// 엔딩 대사가 선택되지 않았을 때만 일반스테이지 대사 탐색
	if(SelectedLine == nullptr)
	{
		// 게임 시스템에서 클리어 스테이지 기록을 가져올 예정
		int32 ClearedStage = 0;

		// 전체 일반 스테이지를 순회
		for (int32 StageIndex = 0;
			StageIndex < UTheLastPageGameInstance::NormalStageCount;
			++StageIndex)
		{
			// 해당 스테이지를 클리어했다면 개수 증가
			if (GameInstance->IsStageCleared(StageIndex))
			{
				++ClearedStage;
			}
		}

		// 조건에 맞는 대사 묶음을 가리킬 포인터
		// 조건에 맞는 대사가 없으면 nullptr이 반환됨
		const FStageDialogue* SelectedDialogue;
		SelectedDialogue = FindStageDialogue(ClearedStage);

		// 조건에 맞는 대사 묶음을 찾지 못했다면 종료
		if (!SelectedDialogue)
		{
			return;
		}

		// 스테이지 대사 배열의 주소를 연결
		SelectedLine = &SelectedDialogue->DialogueLines;
	}

	// 등록된 대사가 없다면 상호작용 종료
	if (SelectedLine->IsEmpty())
	{
		return;
	}

	// 현재 인덱스에 해당하는 대사가 존재하는지 확인
	if (SelectedLine->IsValidIndex(CurrentDialogueIndex))
	{
		// 현재 출력할 대사를 복사 없이 참조
		const FDialogueLine& Dialogue = (*SelectedLine)[CurrentDialogueIndex];

		// 현재 대사 로그 출력
		UE_LOG(LogTemp, Warning, TEXT("NPC Dialogue [%d] : %s"),
			CurrentDialogueIndex,
			*Dialogue.DialogueText.ToString());

		// InteractionComponent를 통해 UI에 현재 대사 전달
		InteractionComp->NotifyDialogueLine(Dialogue);

		// 다음 상호작용에서 다음 대사를 출력하도록 인덱스 증가
		CurrentDialogueIndex++;
	}
	else
	{
		// 대화종료 알림
		UE_LOG(LogTemp, Warning, TEXT("대화종료"));

		// 모든 대사를 출력했다면 UI에 대화 종료 알림
		InteractionComp->NotifyDialogueEnded();

		// 메인 NPC고 엔딩 조건을 충족했다면 엔딩 UI에 알림 전달
		if (bIsMainNPC && Ending != EEndingType::None)
		{
			InteractionComp->NotifyEndingDialogueCompleted(Ending);
		}

		// 엔딩이 아닐 때만 기존 메인 퀘스트 처리
		if (bIsMainNPC && Ending == EEndingType::None)
		{
			// 현재 메인 퀘스트 상태를 GameInstance에서 가져옴
			EQuestState QuestState = GameInstance->GetMainQuestState();

			if (QuestState == EQuestState::ReadyToTurnIn)
			{
				// 완료한 퀘스트를 보고하고 다음 단계로 진행
				if (GameInstance->TurnInMainQuest())
				{
					// 다음 스테이지 퀘스트 시작
					GameInstance->StartMainQuest();
				}
			}

			else if (QuestState == EQuestState::NotStarted)
			{
				// 최초 대화 또는 다음 퀘스트 시작
				GameInstance->StartMainQuest();
			}
		}

		// 다음 대화를 위해 인덱스 초기화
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
