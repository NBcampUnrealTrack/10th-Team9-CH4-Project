#include "Interaction/InteractionComponent.h"
#include "Interaction/InteractableInterface.h"
#include "Interaction/NPCBase.h"
#include "Components/MeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
// float 자료형이 표현할 수 있는 최댓값을 사용하기 위한 헤더
#include "Math/NumericLimits.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UInteractionComponent::IsDialogueActive() const
{
	// 현재 대화 중인 NPC가 유효하면 true
	return ActiveDialogueNPC.IsValid();
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	// 상호작용 대상 갱신 (0.1초 간격)
	GetWorld()->GetTimerManager().SetTimer(
		UpdateTargetHandle,
		this,
		&UInteractionComponent::UpdateInteractionTarget,
		0.1f,
		true
	);

	// 외곽선 표시 대상 갱신(0.1초 간격)
	GetWorld()->GetTimerManager().SetTimer(
		UpdateOutlineTargetHandle,
		this,
		&UInteractionComponent::UpdateOutlineTargets,
		0.1f,
		true
	);
}

// 주변 액터 탐색 및 상호작용 가능 여부 검사
AActor* UInteractionComponent::FindInteractionTarget()
{
	// 목록에 무효한 약한 참조가 있다면 제거한다.
	CandidateList.RemoveAll(
		[](const TWeakObjectPtr<AActor>& Target)
		{
			return !Target.IsValid();
		}
	);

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


	// CandidateList 순회해서 후보를 가져온다.
	for (const TWeakObjectPtr<AActor>& Target : CandidateList)
	{
		AActor* TargetActor = Target.Get();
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

		// 모든 검사를 통과한 후보를 반환
		return TargetActor;
	}

	// 최종적으로 상호작용할 대상 액터
	AActor* BestTarget = nullptr;
	// 가장 가까운 대상을 찾기 위해 비교 기준을 최대값으로 초기화
	float BestDistanceSq = TNumericLimits<float>::Max();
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

	bool bHasOverlap = World->OverlapMultiByObjectType(
		OverlapResults,					// 검색 결과를 저장할 배열
		Owner->GetActorLocation(),		// 탐색 중심 위치
		FQuat::Identity,				// 구체의 회전값 (구체는 회전해도 모양이 같음)
		ObjectQueryParams,				// 검색할 Object Channel
		SphereShape,					// 탐색할 구체 모양과 크기
		QueryParams						// 자기 자신 제외 등 추가 조건
	);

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

		float AllowedDistance = IInteractableInterface::Execute_GetInteractionDistance(TargetActor);

		if (DistanceSq > FMath::Square(AllowedDistance))
		{
			continue;
		}

		// 높이 차이를 무시하고 수평 방향만 비교
		ToTarget.Z = 0.f;
		Forward.Z = 0.f;

		// 방향 비교를 위해 벡터 길이를 1로 Z축 제거 후 정규화
		ToTarget.Normalize();
		Forward.Normalize();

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

// 상호작용 입력을 처리하는 함수
void UInteractionComponent::TryInteract()
{
	// 이미 NPC와 대화 중이라면 새로운 상호작용 대상을 탐색하지 않는다.
	// 현재 대화 중인 NPC의 다음 대사만 진행한다.
	if (ActiveDialogueNPC.IsValid())
	{
		AdvanceDialogue();
		return;
	}

	// 다른 지속형 상호작용이 진행 중이라면 입력을 무시한다.
	if (bIsInteracting)
	{
		return;
	}

	// 주변에서 거리, 방향 등의 조건을 만족하는 상호작용 대상을 탐색한다.
	AActor* TargetActor = FindInteractionTarget();

	// 상호작용 대상이 없으며 종료
	if (!IsValid(TargetActor))
	{
		return;
	}

	// 선택한 대상이 NPC라면 현재 대화 대상으로 지정한다.
	// 일반 아이템이나 강화 데스크는 저장하지 않는다.
	if (Cast<ANPCBase>(TargetActor))
	{
		ActiveDialogueNPC = TargetActor;
	}

	// 선택한 액터의 Interact() 함수를 호출한다.
	// NPC라면 대사를 출력하고, 다른 액터라면 기존 상호작용을 실행한다.
	IInteractableInterface::Execute_Interact(TargetActor, GetOwner());

	// NPC와 상호작용했지만 실제 대사가 시작되지 않는 경우
	// 저장된 NPC 참조를 해제한다.
	if (ActiveDialogueNPC.IsValid() && !bIsInteracting)
	{
		ActiveDialogueNPC.Reset();
	}
}

// 현재 대화 중인 NPC의 다음 대사를 진행한다.
void UInteractionComponent::AdvanceDialogue()
{
	// 약한 참조에서 실제 NPC 액터를 가져온다.
	AActor* NPC = ActiveDialogueNPC.Get();

	// 대화 도중 NPC가 제거되었거나 유효하지 않다면
	// 대화 상태를 초기화하고 종료한다.
	if (!IsValid(NPC))
	{
		NotifyDialogueEnded();
		return;
	}

	// 현재 NPC의 Interact()를 다시 호출한다.
	// NPCBase에서 CurrentDialogueIndex를 이용해 다음 대사를 출력한다.
	IInteractableInterface::Execute_Interact(NPC, GetOwner());
}

// 지속형 상호작용이 시작되면 중복 입력을 막도록 잠금
void UInteractionComponent::BeginInteraction()
{
	if (bIsInteracting)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());

	if (OwnerPawn)
	{
		if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			PC->SetIgnoreMoveInput(true);
		}
	}

	bIsInteracting = true;
}

// 지속형 상호작용이 종료되면 다시 입력을 받을 수 있도록 해제
void UInteractionComponent::EndInteraction()
{
	if (!bIsInteracting)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());

	if (OwnerPawn)
	{
		if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			PC->SetIgnoreMoveInput(false);
		}
	}

	bIsInteracting = false;
}

// 상호작용 상태를 반환하여 외부에서 중복 입력 여부를 확인할 수 있도록 함
bool UInteractionComponent::IsInteracting() const
{
	return bIsInteracting;
}

// 일정 간격으로 가장 적합한 상호작용 대상을 찾아 갱신
void UInteractionComponent::UpdateInteractionTarget()
{
	// 현재 조건에 맞는 상호작용 대상 탐색
	AActor* NewTarget = FindInteractionTarget();

	// 이전 대상과 달라졌을 때만 변경 처리
	if (CurrentTarget != NewTarget)
	{
		// 새로운 상호작용 대상을 저장
		CurrentTarget = NewTarget;

		// UI 등에 대상 변경 사실을 알림
		OnInteractionTargetChanged.Broadcast(CurrentTarget.Get());
	}
}

// 주변의 외곽선 표시 가능 액터를 탐색하고
// 이전 탐색 결과와 비교하여 외곽선을 활성화하거나 비활성화
void UInteractionComponent::UpdateOutlineTargets()
{
	TArray<TObjectPtr<AActor>> NewOutlineTargets;

	// 탐색 중심이 될 액터 확보
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// 충돌 검사를 실행할 월드 확보
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 구체 형태를 나타내는 구조체 값을 만들어 반환하기 때문에 포인터가 아님.
	// 실제 충돌 컴포넌트를 생성한게 아니라 검사에 사용할 모양만 정의한 것.
	FCollisionShape SphereShape = FCollisionShape::MakeSphere(OutlineDetectionRadius);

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

	World->OverlapMultiByObjectType(
		OverlapResults,					// 검색 결과를 저장할 배열
		Owner->GetActorLocation(),		// 탐색 중심 위치
		FQuat::Identity,				// 구체의 회전값 (구체는 회전해도 모양이 같음)
		ObjectQueryParams,				// 검색할 Object Channel
		SphereShape,					// 탐색할 구체 모양과 크기
		QueryParams						// 자기 자신 제외 등 추가 조건
	);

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

		// 대상 액터가 외곽선 표시를 허용하는지 검사
		if (!IInteractableInterface::Execute_ShouldShowInteractionOutline(TargetActor))
		{
			// 외곽선 표시 대상이 아니면 다음 후보 검사
			continue;
		}
		
		// 모든 검사를 통과하고 같은 값이 없다면 배열에 추가
		NewOutlineTargets.AddUnique(TargetActor);
	}

	// 이전에 외곽선이 켜져 있던 액터들을 순회
	for (const TObjectPtr<AActor> OutlienTarget : CurrentOutlineTargets)
	{
		// 이번 탐색 결과에 없는 액터라면 외곽선 비활성화
		if (!NewOutlineTargets.Contains(OutlienTarget))
		{
			SetTargetOutline(OutlienTarget.Get(), false);
		}
	}

	// 이번 탐색에서 발견한 액터들을 순회
	for (const TObjectPtr<AActor> NewTarget : NewOutlineTargets)
	{
		// 이번 탐색 결과에 없던 새로운 액터라면 외곽선 활성화
		if (!CurrentOutlineTargets.Contains(NewTarget))
		{
			SetTargetOutline(NewTarget.Get(), true);
		}
	}
	
	// 이번 탐색 결과를 저장해 다음 탐색에서 이전 상태로 사용
	CurrentOutlineTargets = NewOutlineTargets;
}

void UInteractionComponent::SetTargetOutline(AActor* Target, bool bEnable)
{
	// 유효성 검사
	if (!IsValid(Target))
	{
		return;
	}

	// 대상 액터가 소유한 메시 컴포넌트를 저장할 배열
	TArray<UMeshComponent*> MeshComponents;
	// 대상 액터에서 메시 컴포넌트를 찾아 배열에 저장
	Target->GetComponents<UMeshComponent>(MeshComponents);

	for (UMeshComponent* Mesh : MeshComponents)
	{
		if (!IsValid(Mesh))
		{
			continue;
		}

		// 외곽선 대상 식별값 설정
		Mesh->SetCustomDepthStencilValue(1);
		// Custom Depth 렌더링 On/Off
		Mesh->SetRenderCustomDepth(bEnable);
	}
}

// 오버랩 된 타겟이 유효하면 리스트에 저장한다. AddUnique로 중복 저장이 되지 않도록 작성
void UInteractionComponent::RegisterOverlapTarget(AActor* TargetActor)
{
	if (!IsValid(TargetActor))
	{
		return;
	}

	CandidateList.AddUnique(TargetActor);
}

// 오버랩이 해제된 타겟을 리스트에서 삭제한다.
void UInteractionComponent::UnregisterOverlapTarget(AActor* TargetActor)
{
	if (!IsValid(TargetActor))
	{
		return;
	}

	CandidateList.Remove(TWeakObjectPtr<AActor>(TargetActor));
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	
	if (!bShowDebugRange || !GetWorld() || !GetOwner())
	{
		return;
	}

	DrawDebugSphere(
		GetWorld(),
		GetOwner()->GetActorLocation(),
		InteractionRadius,
		24,
		FColor::Green,
		false,
		0.f,
		0,
		1.f
	);
}

// NPC가 전달한 대사 정보를 델리게이트를 통해 UI에 알린다.
void UInteractionComponent::NotifyDialogueLine(const FDialogueLine& DialogueLine)
{
	// 대사가 출력되었으므로 대화 진행 상태로 변경한다.
	// 일반 상호작용과 구분하기 위해 bIsInteracting을 true로 설정한다.
	BeginInteraction();

	// UI에 현재 대사 정보를 전달한다.
	// SpeakerName과 DialogueText가 함께 전달된다.
	OnDialogueLineChanged.Broadcast(DialogueLine);
}

// NPC 대화가 종료되었음을 델리게이트를 통해 UI에 알림
void UInteractionComponent::NotifyDialogueEnded()
{
	// 현재 대화 중인 NPC 참조를 해제한다.
	ActiveDialogueNPC.Reset();

	// 상호작용 상태를 해제하여 새로운 상호작용을 허용한다.
	EndInteraction();

	// UI에 대화 종료를 알린다.
	// 대화창을 닫는 등의 처리는 UI에서 담당한다.
	OnDialogueEnded.Broadcast();
}

void UInteractionComponent::NotifyEndingDialogueCompleted(EEndingType EndingType)
{
	// 엔딩 대화 종료 시 엔딩 종류를 로그로 출력
	UE_LOG(LogTemp, Warning, TEXT("엔딩 대화 종료! EndingType: %d"),
		static_cast<int32>(EndingType));

	// 엔딩 종류를 UI에 전달하는 델리게이트 실행
	OnEndingDialogueCompleted.Broadcast(EndingType);
}
