#include "Interaction/StageTransitionActor.h"
#include "Interaction/InteractionComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "TheLastPageGameMode.h"
#include "Kismet/GameplayStatics.h"

AStageTransitionActor::AStageTransitionActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("RootComp"));
	SetRootComponent(SceneComp);
	
	BoxComp = CreateDefaultSubobject<UBoxComponent>(TEXT("BoxComp"));
	BoxComp->SetupAttachment(SceneComp);
	BoxComp->SetBoxExtent(FVector(100.f, 60.f, 80.f));

	// 콜리전 설정 세팅
	// 물리 충돌 없이 감지만 수행
	BoxComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// 박스 자체의 충돌 유형을 지정
	BoxComp->SetCollisionObjectType(ECC_WorldDynamic);
	// 모든 채널을 일단 무시
	BoxComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	// Pawn 객체와 겹침 허용(어떤 채널에 반응할지)
	BoxComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	// Overlap 이벤트 생성 활성화
	BoxComp->SetGenerateOverlapEvents(true);
}

void AStageTransitionActor::Interact_Implementation(AActor* Interactor)
{
	// 게임모드를 가져오기
	ATheLastPageGameMode* GM = Cast<ATheLastPageGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	if (!IsValid(GM))
	{
		return;
	}

	// 임시 테스트: 스테이지 클리어 후 로비 귀환
	if (bReturnToLobby)
	{
		const bool bReturned = GM->RequestReturnToLobby();

		UE_LOG(LogTemp, Warning, TEXT("임시 로비 귀환: %s"),
			bReturned ? TEXT("성공") : TEXT("실패"));

		return;
	}

	// 보스 포탈이라면 보스 스테이지 진입 조건 확인 후 이동
	if (bIsBossPortal)
	{
		if (!GM->CanEnterBossStage())
		{
			return;
		}

		// 일반 스테이지 포탈의 진입 조건을 만족하면 해당 스테이지로 이동
		GM->RequestEnterBossStage();
		return;
	}

	// 스테이지 진입 가능 여부
	if (!GM->CanEnterStage(StageIndex))
	{
		return;
	}

	GM->RequestEnterStage(StageIndex);
}

bool AStageTransitionActor::CanInteract_Implementation(AActor* Interactor)
{
	if (!IsValid(Interactor) || !IsValid(BoxComp))
	{
		return false;
	}

	bool bIsOverlapping = BoxComp->IsOverlappingActor(Interactor);
	return bIsOverlapping;
}

float AStageTransitionActor::GetInteractionAngle_Implementation()
{
	return 0.0f;
}

float AStageTransitionActor::GetInteractionDistance_Implementation()
{
	return 0.0f;
}

FText AStageTransitionActor::GetInteractionText_Implementation()
{
	// 게임모드를 가져오기
	ATheLastPageGameMode* GM = Cast<ATheLastPageGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	if (!IsValid(GM))
	{
		return FText::GetEmpty();
	}

	if (bReturnToLobby)
	{
		return FText::FromString(TEXT("로비로 돌아가기"));
	}

	if (bIsBossPortal)
	{
		if (!GM->CanEnterBossStage())
		{
			return FText::FromString(TEXT("보스 스테이지(잠김)"));
		}

		return FText::FromString(TEXT("보스 스테이지로 이동"));
	}

	// 스테이지 진입 가능 여부
	if (!GM->CanEnterStage(StageIndex))
	{
		return FText::Format(
			NSLOCTEXT("StageTransition", "StageLocked", "스테이지 {0} (잠김)"),
			StageIndex + 1
		);
	}

	return FText::Format(
		NSLOCTEXT("StageTransition", "StageUnlocked", "스테이지 {0}(으)로 이동"),
		StageIndex + 1
	);
}

void AStageTransitionActor::OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 현재 월드의 인덱스 0번의 플레이어 캐릭터를 가져온다.
	// GetPlayerCharacter(): 해당 플레이어가 조종하는 Character를 반환
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	if (!IsValid(Player) || OtherActor != Player)
	{
		return;
	}

	// 플레이어가 가진 상호작용 컴포넌트 가져오기
	UInteractionComponent* InteractionComp =
		Player->FindComponentByClass<UInteractionComponent>();

	if (!IsValid(InteractionComp))
	{
		return;
	}

	// 플레이어가 포탈 범위에 진입하면 상호작용 후보로 등록
	InteractionComp->RegisterOverlapTarget(this);

	UE_LOG(LogTemp, Warning, TEXT("스테이지 입구에 들어감"));
}

void AStageTransitionActor::OnBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	// 현재 월드의 인덱스 0번의 플레이어 캐릭터를 가져온다.
// GetPlayerCharacter(): 해당 플레이어가 조종하는 Character를 반환
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	if (!IsValid(Player) || OtherActor != Player)
	{
		return;
	}

	// 플레이어가 가진 상호작용 컴포넌트 가져오기
	UInteractionComponent* InteractionComp =
		Player->FindComponentByClass<UInteractionComponent>();

	if (!IsValid(InteractionComp))
	{
		return;
	}

	// 플레이어가 포탈 범위를 벗어나면 상호작용 후보에서 제거
	InteractionComp->UnregisterOverlapTarget(this);

	UE_LOG(LogTemp, Warning, TEXT("스테이지 입구에서 나감"));
}

void AStageTransitionActor::BeginPlay()
{
	Super::BeginPlay();

	// BoxComp와 오버랩 됐을 때
	BoxComp->OnComponentBeginOverlap.AddDynamic(
		this, &AStageTransitionActor::OnBoxBeginOverlap
	);

	// BoxComp와 오버랩이 해제됐을 때
	BoxComp->OnComponentEndOverlap.AddDynamic(
		this, &AStageTransitionActor::OnBoxEndOverlap
	);
}

