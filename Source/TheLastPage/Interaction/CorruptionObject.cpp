#include "Interaction/CorruptionObject.h"
#include "Monster/MonsterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "NiagaraComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"

ACorruptionObject::ACorruptionObject()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneComp = CreateDefaultSubobject<USceneComponent>(TEXT("RootComp"));
	SetRootComponent(SceneComp);

	// 길막/물리용 캡슐
	CapsuleComp = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleCollision"));
	CapsuleComp->SetupAttachment(SceneComp);
	CapsuleComp->InitCapsuleSize(200.f, 400.f);
	CapsuleComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CapsuleComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	CapsuleComp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	// 하단 스킬 피격용 박스
	SkillHitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("SkillHitBox"));
	SkillHitBox->SetupAttachment(SceneComp);
	SkillHitBox->SetBoxExtent(FVector(180.f, 180.f, 100.f));
	SkillHitBox->SetRelativeLocation(FVector(0.f, 0.f, -250.f));
	SkillHitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SkillHitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	SkillHitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CorruptionMesh"));
	StaticMeshComp->SetupAttachment(SceneComp);

	NiagaraComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	NiagaraComp->SetupAttachment(SceneComp);
}

void ACorruptionObject::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// 에디터에서는 배치를 바꾸지 않고, 후보가 지정된 레벨의 게임 실행에서만 적용한다.
	if (!GetWorld()->IsGameWorld() || !HasAuthority() || SpawnPoints.IsEmpty())
	{
		return;
	}

	TArray<ATargetPoint*> ValidSpawnPoints;
	for (ATargetPoint* SpawnPoint : SpawnPoints)
	{
		if (IsValid(SpawnPoint) && SpawnPoint->GetWorld() == GetWorld())
		{
			ValidSpawnPoints.AddUnique(SpawnPoint);
		}
	}

	if (ValidSpawnPoints.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: 유효한 오염체 스폰 지점이 없어 기존 위치를 유지합니다."), *GetName());
		return;
	}

	const int32 SelectedIndex = FMath::RandRange(0, ValidSpawnPoints.Num() - 1);
	const ATargetPoint* SelectedPoint = ValidSpawnPoints[SelectedIndex];
	// 레벨에서 설정한 오염체 크기는 유지하고 위치와 방향만 후보 지점에 맞춘다.
	if (SetActorLocationAndRotation(SelectedPoint->GetActorLocation(), SelectedPoint->GetActorRotation(),
		false, nullptr, ETeleportType::TeleportPhysics))
	{
		UE_LOG(LogTemp, Log, TEXT("%s: 오염체 스폰 지점 선택 %s"), *GetName(), *SelectedPoint->GetName());
	}
}

// 오염체가 데미지를 받았을 때 호출되는 함수
// BeginPlay에서 OnTakeAnyDamage 델리게이트에 등록된다.
//
// DamagedActor : 데미지를 받은 액터
// Damage       : 전달된 데미지 수치
// DamageType   : 데미지 종류
// InstigatedBy : 공격을 유발한 컨트롤러
// DamageCauser : 실제 데미지를 발생시킨 액터
// ApplyDamage로 들어온 데미지를 처리해주는 함수
void ACorruptionObject::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// 오염체가 파괴되었거나, Hp가 0보다 작거나 같을때
	// 혹은 데미지가 들어오지 않았을 경우 종료한다.
	if (bIsDestroyed == true || CorruptionHp <= 0 || Damage <= 0)
	{
		return;
	}

	// 몬스터가 발생시킨 데미지인지 확인
	// Cast 성공 = AMonsterBase 또는 이를 상속한 몬스터
	// 몬스터 공격이라면 오염체의 HP를 감소시키지 않고 종료
	if (Cast<AMonsterBase>(DamageCauser))
	{
		return;
	}

	CorruptionHp -= Damage;

	CorruptionHp = FMath::Max(0.f, CorruptionHp);
	

	if (CorruptionHp > 0)
	{
		// 살이 있다면 피격 연출 실행
		OnHitFlash();
	}
	//HP가 모두 소진되면 파괴 처리 함수 호출
	else
	{
		DestroyCorruption();
	}
}

// 오염체의 파괴 상태를 처리하는 함수
// 중복 파괴 방지 -> 외부 시스템 알림 -> 액터 제거 순서로 실행
void ACorruptionObject::DestroyCorruption()
{
	// 아직 파괴 처리가 시작되지 않은 경우에만 실행
	if (!bIsDestroyed)
	{
		// 먼저 파괴 상태를 기록해 중복 호출을 방지
		bIsDestroyed = true;

		// 오염체 파괴 이벤트를 구독 중인 객체에 알림
		// this는 파괴된 오염체 자신을 의미한다.
		// 실제 스테이지 시스템과의 연결은 추후 구현
		OnCorruptionDestroyed.Broadcast(this);
		
		// 파괴 요청을 BP에서 하도록 변경
		OnDestroyEffect();
	}
}

void ACorruptionObject::BeginPlay()
{
	Super::BeginPlay();
	
	CorruptionHp = CorruptionMaxHP;

	// 액터가 데미지를 받을 때 HandleDamage가 실행되도록 등록
	// ApplyDamage → TakeDamage → OnTakeAnyDamage → HandleDamage
	OnTakeAnyDamage.AddDynamic(this, &ACorruptionObject::HandleDamage);
}
