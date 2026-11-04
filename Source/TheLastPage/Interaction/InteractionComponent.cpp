#include "Interaction/InteractionComponent.h"
#include "Interaction/InteractableInterface.h"

#include "Engine/OverlapResult.h"
// float 자료형이 표현할 수 있는 최댓값을 사용하기 위한 헤더
#include "Math/NumericLimits.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
}

// 주변 액터 탐색 및 상호작용 가능 여부 검사
AActor* UInteractionComponent::FindInteractionTarget()
{
	// 최종적으로 상호작용할 대상 액터
	AActor* BestTarget = nullptr;
	// 가장 가까운 대상을 찾기 위해 비교 기준을 최대값으로 초기화
	float BestDistanceSq = TNumericLimits<float>::Max();

	// 탐색 중심이 될 액터 확보
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// 충돌 검사를 실행할 월드 확보
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// 구체 형태를 나타내는 구조체 값을 만들어 반환하기 때문에 포인터가 아님.
	// 실제 충돌 컴포넌트를 생성한게 아니라 검사에 사용할 모양만 정의한 것.
	FCollisionShape SphereShape = FCollisionShape::MakeSphere(InteractionRadius);

	// 탐색할 충돌 오브젝트 유형 설정
	FCollisionObjectQueryParams ObjectQueryParams;

	// 움직이는 오브젝트와 Pawn을 검색 대상으로 추가
	ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn);

	// 충돌 검사에 적용할 추가 조건
	FCollisionQueryParams QueryParams;

	// 탐색할 때 자기 자신은 제외
	QueryParams.AddIgnoredActor(Owner);

	// 새로운 배열 객체 생성
	// 충돌 검사 결과를 받아오기 위해 미리 만들어 둔 빈 배열
	TArray<FOverlapResult> OverlapResults;

	for (const FOverlapResult& Result : OverlapResults)
	{
		// 충돌 결과에서 액터 가져오기
		AActor* TargetActor = Result.GetActor();

		// 액터가 유효하지 않으면 다음 결과 확인(유효성 검사)
		if (!IsValid(TargetActor))
		{
			continue;
		}

		// 상호작용 인터페이스를 구현하지 않은 액터는 제외(인터페이스 검사)
		if (!TargetActor->GetClass()->ImplementsInterface(
			UInteractableInterface::StaticClass()))
		{
			continue;
		}

		// 대상 액터가 현재 상호작용을 허용하는지 확인(CanInteract 검사)
		if (!IInteractableInterface::Execute_CanInteract(TargetActor, Owner))
		{
			// 상호작용할 수 없다면 다른 후보를 탐색
			continue;
		}

		// 플레이어가 바라보는 방향 벡터
		FVector Forward = Owner->GetActorForwardVector();

		// 플레이어 위치에서 대상 위치까지 향하는 벡터
		FVector ToTarget = TargetActor->GetActorLocation() - Owner->GetActorLocation();

		// 대상까지의 거리 제곱 계산(정규화 전에 계산해야 함)
		float DistanceSq = ToTarget.SizeSquared();

		// 방향 비교를 위해 벡터 길이를 1로 정규화
		ToTarget.Normalize();

		// 플레이어 정면과 대상 방향이 얼마나 일치하는지 계산
		float Dot = FVector::DotProduct(Forward, ToTarget);

		// 대상 액터가 허용하는 상호작용 각도 가져오기
		float AllowedAngle = IInteractableInterface::Execute_GetInteractionAngle(TargetActor);

		// 허용 각도를 내적 비교에 사용할 코사인 값으로 변환
		float MinDot = FMath::Cos(FMath::DegreesToRadians(AllowedAngle));

		// 허용 각도 밖에 있는 대상은 제외
		if (Dot < MinDot)
		{
			continue;
		}

		// 현재까지 찾은 대상보다 더 가까우면 최종 후보 교체
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			BestTarget = TargetActor;
		}

	}
	// 상호작용 가능한 액터 발견
	return BestTarget;
}

// 선택한 대상의 Interact() 호출
void UInteractionComponent::TryInteract()
{
	// 이미 지속형 상호작용이 진행 중이라면 새 입력 무시
	if (bIsInteracting)
	{
		return;
	}

	// 주변에서 방향과 거리 조건을 만족하는 최적 대상 탐색
	AActor* TargetActor = FindInteractionTarget();

	// 상호작용 대상이 없으며 종료
	if (!IsValid(TargetActor))
	{
		return;
	}

	// 선택한 액터의 상호작용 함수 실행
	IInteractableInterface::Execute_Interact(TargetActor, GetOwner());
}

// 지속형 상호작용이 시작되면 중복 입력을 막도록 잠금
void UInteractionComponent::BeginInteraction()
{
	bIsInteracting = true;
}

// 지속형 상호작용이 종료되면 다시 입력을 받을 수 있도록 해제
void UInteractionComponent::EndInteraction()
{
	bIsInteracting = false;
}

// 현재 상호작용 진행 상태 반환
bool UInteractionComponent::IsInteracting() const
{
	return bIsInteracting;
}

//void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
//{
//	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
//}

