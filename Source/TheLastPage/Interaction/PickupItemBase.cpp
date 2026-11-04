#include "Interaction/PickupItemBase.h"

APickupItemBase::APickupItemBase()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneComp);

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BookMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);
}

void APickupItemBase::Interact_Implementation(AActor* Interactor)
{
	switch (ItemType)
	{
	case EPickupItemType::SkillBook:
		// 스킬북일 때 실행
		if (SkillBookType == ESkillBookType::None)
		{
			return;
		}

		break;

	case EPickupItemType::SealScroll:
		// 봉인문 스크롤일 때 실행
		break;

	default:
		return;
	}
}

bool APickupItemBase::CanInteract_Implementation(AActor* Interactor)
{
	return true;
}

float APickupItemBase::GetInteractionAngle_Implementation()
{
	return InteractionAngle;
}
