#include "Interaction/PickupItemBase.h"
#include "Components/SphereComponent.h"
#include "NiagaraComponent.h"
#include "TheLastPageGameInstance.h"

APickupItemBase::APickupItemBase()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneComp);

	// 겹친 서적 범위 지정용 콜리전
	SphereComp = CreateDefaultSubobject<USphereComponent>(TEXT("SphereCollision"));
	SphereComp->SetupAttachment(SceneComp);
	SphereComp->SetSphereRadius(50.f);

	// 콜리전 설정 세팅
	// 물리 충돌 없이 감지만 수행
	SphereComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// 박스 자체의 충돌 유형을 지정
	SphereComp->SetCollisionObjectType(ECC_WorldDynamic);
	// 모든 채널을 일단 무시
	SphereComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	// WorldDynamic 객체와 겹침 허용(어떤 채널에 반응할지)
	SphereComp->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	// Overlap 이벤트 생성 활성화
	SphereComp->SetGenerateOverlapEvents(true);

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BookMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);
	StaticMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NiagaraComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	NiagaraComp->SetupAttachment(SceneComp);
}

// F키 상호작용 시 호출되는 함수
// 스킬북이 아닌 None 타입은 제외하고 겹친 책 탐색 실행
void APickupItemBase::Interact_Implementation(AActor* Interactor)
{
	if (SkillBookType == ESkillBookType::None)
	{
		return;
	}

	PickupOverlappingItems();

}

bool APickupItemBase::CanInteract_Implementation(AActor* Interactor)
{
	return true;
}

float APickupItemBase::GetInteractionAngle_Implementation()
{
	return InteractionAngle;
}

float APickupItemBase::GetInteractionDistance_Implementation()
{
	return InteractionDistance;
}

FText APickupItemBase::GetInteractionText_Implementation()
{
	return FText::FromString(TEXT("스킬북 획득"));
}

bool APickupItemBase::ShouldShowInteractionOutline_Implementation()
{
	return false;
}

void APickupItemBase::PickupOverlappingItems()
{
	// 겹친 책을 담을 배열
	TArray<AActor*> OverlappingBooks;

	// 겹친 책을 담는다.
	SphereComp->GetOverlappingActors(OverlappingBooks);

	// 겹친 액터 목록에 자기 자신이 포함되지 않을 수 있으므로 직접 추가
	// AddUnique를 사용해 중복 등록 방지
	OverlappingBooks.AddUnique(this);

	// GameInstance에 저장된 스킬북 보유 정보를 변경하기 위해 참조 획득
	UTheLastPageGameInstance* GameInstance = Cast<UTheLastPageGameInstance>(GetGameInstance());
	if (!GameInstance)
	{
		UE_LOG(LogTemp, Error, TEXT("GameInstance cast failed!"));
		return;
	}

	// 겹친 모든 액터를 순회하며 획득 가능한 스킬북 탐색
	for (AActor* Item : OverlappingBooks)
	{
		// 겹친 액터가 스킬북 클래스인지 확인
		// 다른 액터라면 건너뛰기
		APickupItemBase* Book = Cast<APickupItemBase>(Item);
		if (!Book)
		{
			continue;
		}

		// None 타입은 획득할 수 없는 스킬북이므로 제외
		if (Book->SkillBookType == ESkillBookType::None)
		{
			continue;
		}
		
		UE_LOG(LogTemp, Warning, TEXT("Pickup Book Type: %d"), static_cast<int32>(Book->SkillBookType));


		// GameInstance에 스킬북 수집을 요청하고 성공 여부 확인
		bool bSuccess = GameInstance->TryCollectSkillBook(Book->SkillBookType);
		
		if (bSuccess)
		{
			// 획득 성공 후 현재 보유 수량 확인
			int32 CurrentCount = GameInstance->GetSkillBookCount(Book->SkillBookType);

			UE_LOG(LogTemp, Warning,
				TEXT("Book Type: %d | Current Count: %d"),
				static_cast<int32>(Book->SkillBookType),
				CurrentCount);

			Book->Destroy();
		}
	}
}
