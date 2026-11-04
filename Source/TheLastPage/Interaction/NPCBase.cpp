#include "Interaction/NPCBase.h"
#include "Interaction/NPCDialogueTypes.h"

ANPCBase::ANPCBase()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneComp);

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatueMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);
}

// NPC와 상호작용했을 때 실행되는 함수
void ANPCBase::Interact_Implementation(AActor* Interactor)
{
	// 플레이어가 NPC와 상호작용했는지 확인하기 위한 임시 로그
	UE_LOG(LogTemp, Log, TEXT("NPC Interacted: %s"), *GetName());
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

void ANPCBase::BeginPlay()
{
	Super::BeginPlay();
	
}
