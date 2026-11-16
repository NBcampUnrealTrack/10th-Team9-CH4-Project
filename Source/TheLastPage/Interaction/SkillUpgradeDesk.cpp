#include "Interaction/SkillUpgradeDesk.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/PickupItemBase.h"
#include "Components/BoxComponent.h"
#include "TheLastPageGameInstance.h"
#include "TheLastPageCharacter.h"
#include "Kismet/GameplayStatics.h"

ASkillUpgradeDesk::ASkillUpgradeDesk()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("RootComp"));
	SetRootComponent(SceneComp);

	BoxComp = CreateDefaultSubobject<UBoxComponent>(TEXT("BoxCollision"));
	BoxComp->SetupAttachment(SceneComp);
	// 박스 콜리전 크기 설정(임시)
	BoxComp->SetBoxExtent(FVector(100.f, 60.f, 80.f));

	// 콜리전 설정 세팅
	// 물리 충돌 없이 감지만 수행
	BoxComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// 박스 자체의 충돌 유형을 지정
	BoxComp->SetCollisionObjectType(ECC_WorldDynamic);
	// 모든 채널을 일단 무시
	BoxComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	// WorldDynamic 객체와 겹침 허용(어떤 채널에 반응할지)
	BoxComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	// Overlap 이벤트 생성 활성화
	BoxComp->SetGenerateOverlapEvents(true);

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("UpgradeDeskMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);
}

void ASkillUpgradeDesk::Interact_Implementation(AActor* Interactor)
{
	UE_LOG(LogTemp, Warning, TEXT("강화 데스크 오픈"));
}

bool ASkillUpgradeDesk::CanInteract_Implementation(AActor* Interactor)
{
	if (!IsValid(Interactor) || !IsValid(BoxComp))
	{
		return false;
	}

	bool bIsOverlapping = BoxComp->IsOverlappingActor(Interactor);
	return bIsOverlapping;
}

float ASkillUpgradeDesk::GetInteractionAngle_Implementation()
{
	return InteractionAngle;
}

float ASkillUpgradeDesk::GetInteractionDistance_Implementation()
{
	return InteractionDistance;
}

FText ASkillUpgradeDesk::GetInteractionText_Implementation()
{
	return FText::FromString(TEXT("스킬 강화"));
}

bool ASkillUpgradeDesk::ShouldShowInteractionOutline_Implementation()
{
	return true;
}

void ASkillUpgradeDesk::BeginPlay()
{
	Super::BeginPlay();

	// 플레이어가 박스에 진입했을 때 실행할 함수 등록
	BoxComp->OnComponentBeginOverlap.AddDynamic(
		this, &ASkillUpgradeDesk::OnBoxBeginOverlap
	);

	// 플레이어가 박스에서 벗어났을 때 실행할 함수 등록
	BoxComp->OnComponentEndOverlap.AddDynamic(
		this, &ASkillUpgradeDesk::OnBoxEndOverlap
	);
}

// 아래 두 함수는 스킬 강화 실행 함수를 위한 선행 작업
// 플레이어 스킬에 대응하는 스킬북 종류 반환
ESkillBookType ASkillUpgradeDesk::GetRequiredBookType(EPlayerSkill Skill)
{
	switch (Skill)
	{
	case EPlayerSkill::Heal:
		return ESkillBookType::Heal;

	case EPlayerSkill::AreaAttack:
		return ESkillBookType::Area;

	case EPlayerSkill::SingleAttack:
		return ESkillBookType::Single;

	case EPlayerSkill::WideAttack:
		return ESkillBookType::Wide;

	default:
		return ESkillBookType::None;
	}
}

// 현재 강화 레벨을 기준으로 다음 강화에 필요한 스킬북 수량 반환
int32 ASkillUpgradeDesk::GetRequiredBookCount(int32 CurrentLevel)
{
	switch (CurrentLevel)
	{
		// 1강에 필요한 책 개수 2개
	case 0:
		return 2;

		// 2강에 필요한 책 개수 3개
	case 1:
		return 3;

		// 3강에 필요한 책 개수 5개
	case 2:
		return 5;
		
		// 4강에 필요한 책 개수 8개
	case 3:
		return 8;
		// 5강에 필요한 책 개수 12개
	case 4:
		return 12;

		// 최대 강화 시 강화 불가
	default:
		return -1;
	}
}

// 선택한 스킬의 강화 실행 및 성공 여부 반환
bool ASkillUpgradeDesk::TryUpgradeSkill(EPlayerSkill Skill)
{
	// 현재 GameInstance를 프로젝트 전용 GameInstance로 형변환
	UTheLastPageGameInstance* GameInstance = Cast<UTheLastPageGameInstance>(GetGameInstance());

	// GameInstance가 유효하지 않으면 종료
	if (!GameInstance)
	{
		UE_LOG(LogTemp, Error, TEXT("GameInstance cast failed!"));
		return false;
	}

	// 잠긴 스킬은 강화할 수 없으며, 재료도 소모하지 않는다.
	if (!GameInstance->IsSkillUnlocked(Skill))
	{
		return false;
	}

	// 선택한 스킬의 현재 강화 레벨 조회(함수 이름은 임시 지정)
	int32 CurrentLV = GameInstance->GetSkillUpgradeLevel(Skill);

	// 다음 강화에 필요한 책 권수 계산
	int32 RequiredCount = GetRequiredBookCount(CurrentLV);

	// 강화할 수 없는 상태라면 종료
	if (RequiredCount <= 0)
	{
		return false;
	}

	// Skill에 해당하는 스킬북 종류를 찾아서 저장.
	ESkillBookType BookType = GetRequiredBookType(Skill);

	// 선택한 스킬에 대응하는 스킬북 종류가 유효한지 검사
	if (BookType == ESkillBookType::None)
	{
		return false;
	}

	// 강화에 필요한 스킬북을 충분히 보유하고 있는지 확인
	if (GameInstance->GetSkillBookCount(BookType) < RequiredCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("스킬북 수량 부족!"));
		return false;
	}

	// 실제 강화 레벨 변경
	if (!GameInstance->SetSkillUpgradeLevel(Skill, CurrentLV + 1))
	{
		UE_LOG(LogTemp, Error, TEXT("스킬 강화 레벨 변경 실패!"));
		return false;
	}

	// 강화 성공 후 스킬북 차감
	if (!GameInstance->TryConsumeSkillBooks(BookType, RequiredCount))
	{
		// 차감 실패 시 이전 강화 레벨로 복구
		if (!GameInstance->SetSkillUpgradeLevel(Skill, CurrentLV))
		{
			UE_LOG(LogTemp, Error, TEXT("강화 레벨 복구 실패!"));
		}

		UE_LOG(LogTemp, Error, TEXT("스킬북 차감 실패!"));
		return false;
	}

	return true;
}

// 선택한 스킬의 강화 정보를 조회하여 UI에 전달하는 함수
FSkillUpgradeInfo ASkillUpgradeDesk::GetSkillUpgradeInfo(EPlayerSkill Skill)
{
	// 강화 정보를 저장할 구조체 생성(기본값으로 초기화)
	FSkillUpgradeInfo Info;

	// 현재 게임의 GameInstance를 가져와 프로젝트 전용 GameInstance로 형변환
	UTheLastPageGameInstance* GameInstance = Cast<UTheLastPageGameInstance>(GetGameInstance());
	if (!GameInstance)
	{
		UE_LOG(LogTemp, Error, TEXT("GameInstance cast failed!"));
		return Info;
	}

	Info.bIsUnlocked = GameInstance->IsSkillUnlocked(Skill);

	// 선택한 스킬의 현재 강화 레벨 조회
	Info.CurrentLevel = GameInstance->GetSkillUpgradeLevel(Skill);

	// 현재 강화 레벨을 기준으로 다음 강화에 필요한 스킬북 수량 조회
	Info.RequiredCount = GetRequiredBookCount(Info.CurrentLevel);

	// 선택한 스킬에 대응하는 스킬북 종류 조회
	ESkillBookType BookType = GetRequiredBookType(Skill);

	// 유효하지 않은 스킬북 종류라면 기본 강화 정보를 반환
	if (BookType == ESkillBookType::None)
	{
		return Info;
	}

	// 해당 종류의 스킬북을 현재 몇 권 보유하고 있는지 조회
	Info.OwnedCount = GameInstance->GetSkillBookCount(BookType);

	// 해금된 스킬이며, 강화에 필요한 재료가 충분할 때만 허용한다.
	if (Info.bIsUnlocked
		&& Info.RequiredCount > 0
		&& Info.RequiredCount <= Info.OwnedCount)
	{
		Info.bCanUpgrade = true;
	}

	// 현재 레벨, 필요 수량, 보유 수량, 강화 가능 여부를 담은 구조체 반환
	return Info;
}

void ASkillUpgradeDesk::OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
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

	// 플레이어의 상호작용 후보 목록에 강화 데스크 등록
	InteractionComp->RegisterOverlapTarget(this);

	UE_LOG(LogTemp, Warning, TEXT("강화데스크 상호작용 가능"));
}

void ASkillUpgradeDesk::OnBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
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

	// 플레이어가 범위를 벗어나면 상호작용 후보 목록에서 제거
	InteractionComp->UnregisterOverlapTarget(this);

	UE_LOG(LogTemp, Warning, TEXT("강화데스크 상호작용 불가"));
}
