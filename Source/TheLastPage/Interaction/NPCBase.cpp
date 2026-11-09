#include "Interaction/NPCBase.h"
#include "Interaction/NPCDialogueTypes.h"
#include "Interaction/InteractionComponent.h"

ANPCBase::ANPCBase()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneComp);

	/*StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatueMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);*/
}

// NPC와 상호작용했을 때 실행되는 함수
void ANPCBase::Interact_Implementation(AActor* Interactor)
{
	if (!IsValid(Interactor))
	{
		return;
	}

	UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>();
	if (!IsValid(InteractionComp))
	{
		return;
	}

	if (DialogueLines.IsEmpty())
	{
		return;
	}

	if (DialogueLines.IsValidIndex(CurrentDialogueIndex))
	{
		const FDialogueLine& Dialogue = DialogueLines[CurrentDialogueIndex];

		InteractionComp->NotifyDialogueLine(Dialogue);

		CurrentDialogueIndex++;
	}
	else
	{
		InteractionComp->NotifyDialogueEnded();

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

FText ANPCBase::GetInteractionText_Implementation()
{
	return FText::FromString("대화하기");
}

bool ANPCBase::ShouldShowInteractionOutline_Implementation()
{
	return true;
}

void ANPCBase::BeginPlay()
{
	Super::BeginPlay();
	
}
