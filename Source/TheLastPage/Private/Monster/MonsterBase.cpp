#include "Monster/MonsterBase.h"
#include "Monster/AI/MonsterAIController.h"            // 기본 AI Controller 지정

#include "Components/CapsuleComponent.h"               // 이동용 캡슐 콜리전 (사망 시 끄기)
#include "Components/SphereComponent.h"                // 커서 타겟팅용 구체 콜리전 
#include "GameFramework/CharacterMovementComponent.h"  // 이동 속도, 회전, RVO 회피
#include "Engine/World.h"                              // SpawnActor
#include "TimerManager.h"                              // 피격 번쩍임 타이머        

AMonsterBase::AMonsterBase()
{
 	
	// 몬스터의 판단은 BT가 하므로 매 프레임 Tick이 필요 없음. (마리 수가 많을 때 성능 절약)
	PrimaryActorTick.bCanEverTick = false;

	// 플레이어 쪽(커서 타겟팅 등)에서 적을 구분하는 태그.
	// 베이스에 넣어서 모든 몬스터(일반/정예/보스)가 자동으로 가지게 한다.
	Tags.Add(FName("Enemy"));

	// 레벨에 직접 배치하든, 스포너로 스폰하든 AI Controller가 자동으로 빙의(Possess)하게 함.
	// 기본값(PlacedInWorld)이면 스폰한 몬스터가 컨트롤러 없이 가만히 서 있는 문제가 생김.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 빙의할 AI Controller 클래스. 모든 몬스터가 AMonsterAIController를 기본으로 씀.
	// (특정 몬스터만 다른 컨트롤러가 필요하면 자식 BP의 디테일 패널에서 바꿀 수 있다)
	AIControllerClass = AMonsterAIController::StaticClass();

	// ---- 회전 설정 ----
	
	// 컨트롤러 회전을 따라가지 않고, 이동하는 방향을 바라보며 회전함.
	// (공격 직전 타겟 방향으로 돌고, 공격 중에는 회전을 고정하는 처리는 BT/패턴에서 따로 함)
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	// 이동 방향으로 몸을 돌림
	Move->bOrientRotationToMovement = true;         
	// 초당 회전 속도(Yaw). 클수록 빠르게 돔.
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);  

	// RVO 회피: 몬스터끼리 서로 비켜가게 한다. 좁은 책장 통로에서 한 줄로 막히는 걸 줄여줌.
	// 더 확실한 회피가 필요하면 나중에 AI Controller를 DetourCrowdAIController로 바꿈.
	Move->bUseRVOAvoidance = true;

	// ---- 커서 타겟팅 콜리전 ----

	TargetingCollision = CreateDefaultSubobject<USphereComponent>(TEXT("TargetingCollision"));
	// 캡슐(루트)을 따라다님
	TargetingCollision->SetupAttachment(RootComponent);  
	// 캡슐보다 크게. 몬스터 크기에 따라 자식 BP에서 조절
	TargetingCollision->SetSphereRadius(80.f);           
	// 트레이스 판정만, 물리 충돌 X
	TargetingCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);  
	// 일단 전부 무시하고
	TargetingCollision->SetCollisionResponseToAllChannels(ECR_Ignore);      
	// 커서 판정 채널만 막는다
	TargetingCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); 
	// ※ PlayerController의 GetHitResultUnderCursor 기본 채널이 Visibility.
	// 캐릭터 담당이 다른 채널을 쓰면 여기를 그 채널로 바꿈.

}

void AMonsterBase::PostInitializeComponents()
{
	// ★ Super보다 먼저 스탯을 읽는다.
	// APawn::PostInitializeComponents(Super) 안에서 AI Controller가 스폰/빙의되고 BT가 시작되기 때문에,
	// 그 전에 스탯이 준비되어 있어야 컨트롤러가 공격 간격 등을 올바르게 읽음.
	// (생성자에서는 BP에서 지정한 StatTable/StatRowName 값이 아직 반영되지 않아서 안 됨)
	LoadStats();

	Super::PostInitializeComponents();
}

void AMonsterBase::LoadStats()
{
	if (StatTable && !StatRowName.IsNone())
	{
		// FindRow: 행 이름으로 DataTable에서 한 줄을 찾고, 없으면 nullptr.
		// 두 번째 인자는 실패 시 로그에 찍힐 문맥 문자열.
		if (const FMonsterStatRow* Row = StatTable->FindRow<FMonsterStatRow>(StatRowName, TEXT("MonsterStat")))
		{
			Stats = *Row;  // 찾은 행을 통째로 복사
		}
		else
		{
			// 행 이름 오타가 제일 흔한 실수라 경고를 남김. 이 경우 구조체 기본값으로 동작함.
			UE_LOG(LogTemp, Warning, TEXT("%s: StatRow '%s' not found"), *GetName(), *StatRowName.ToString());
		}
	}

	// 체력을 최대치로 채우고, 이동 속도를 스탯에 맞춤.
	CurrentHP = Stats.MaxHP;
	GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed;
}

float AMonsterBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	// 이미 죽었으면 더 이상 데미지를 받지 않음. (사망 몽타주 중 추가 타격 등)
	if (bIsDead) return 0.f;

	// 부모 처리를 먼저 호출 (OnTakeAnyDamage 같은 엔진 이벤트가 정상적으로 불리게)
	const float Actual = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Actual <= 0.f) return 0.f;

	// 체력 감소. Clamp로 0 아래 / 최대치 위로 벗어나지 않게 함.
	CurrentHP = FMath::Clamp(CurrentHP - Actual, 0.f, Stats.MaxHP);

	if (CurrentHP <= 0.f)
	{
		Die(DamageCauser);  // 체력 0 → 사망
	}
	else
	{
		OnHit(Actual, DamageCauser);  // 아직 살아 있음 → 피격 연출
	}
	return Actual;
}

void AMonsterBase::OnHit(float Damage, AActor* DamageCauser)
{
	// 피격 번쩍임 (탑뷰에서 "맞았다"를 가장 확실하게 보여주는 연출)
	PlayHitFlash();

	// 피격 몽타주. 단, 공격 몽타주 재생 중이면 생략함.
	// → 플레이어 공격(0.5초)이 몬스터 공격(2초)보다 빨라서, 피격마다 공격이 끊기면 무한 경직이 생김.
	if (HitMontage && GetCurrentMontage() != AttackMontage)
	{
		PlayAnimMontage(HitMontage);
	}

	// TODO: 넉백, 데미지 숫자 표시
}

void AMonsterBase::Die(AActor* Killer)
{
	// 같은 프레임에 데미지가 여러 번 들어와도 사망 처리는 한 번만
	if (bIsDead) return;
	bIsDead = true;
	// 플레이어 쪽 공격 대상 검사(CanBeDamaged)에서 죽은 몬스터가 걸러지게 함.
	// → 시체를 때려서 MP/쿨타임만 소모되는 문제 방지
	SetCanBeDamaged(false);

	// 더 이상 움직이지 않게 이동을 끔.
	GetCharacterMovement()->DisableMovement();

	// 시체가 플레이어 길을 막거나, 커서/공격에 맞지 않게 콜리전을 모두 끔.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TargetingCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// AI Controller와의 연결을 끊는다. → BT가 멈춰서 죽은 몬스터가 공격하는 일이 없음.
	DetachFromControllerPendingDestroy();

	// 사망 몽타주 재생
	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);
	}

	// 드랍 → 알림 순서: 구독자(스테이지 클리어 판정 등)가 알림을 받는 시점에 드랍은 이미 끝나 있게.
	SpawnDrops();
	OnMonsterDied.Broadcast(this);

	// DeathDestroyDelay초 뒤 자동으로 Destroy됨. (사망 몽타주가 끝까지 보이도록 여유를 둠)
	SetLifeSpan(DeathDestroyDelay);
}


void AMonsterBase::SpawnDrops()
{
	// 드랍할 액터가 아직 지정되지 않았으면 아무것도 하지 않음.
	if (!BookDropClass) return;

	// FRand(): 0.0 ~ 1.0 사이 난수. BookDropChance가 0.1이면 10% 확률로 통과.
	if (FMath::FRand() < Stats.BookDropChance)
	{
		FActorSpawnParameters Params;

		// 스폰 위치에 다른 콜리전이 겹쳐 있어도 위치를 살짝 조정해서 반드시 스폰되게 함.
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		GetWorld()->SpawnActor<AActor>(BookDropClass, GetActorLocation(), FRotator::ZeroRotator, Params);
	}
}

float AMonsterBase::GetDistance2DTo(const AActor* Other) const
{
	// Dist2D: X, Y만으로 거리 계산 (Z 무시). 대상이 없으면 "무한히 멀다"로 처리.
	return Other ? FVector::Dist2D(GetActorLocation(), Other->GetActorLocation()) : TNumericLimits<float>::Max();
}

void AMonsterBase::PlayHitFlash()
{
	// 메시의 모든 머티리얼에서 HitFlashParamName 파라미터를 1로 설정.
	// (필요하면 엔진이 Dynamic Material Instance를 자동으로 만들어줌)
	// 머티리얼에 해당 파라미터가 없으면 아무 일도 일어나지 않음. (에러 X)
	GetMesh()->SetScalarParameterValueOnMaterials(HitFlashParamName, 1.f);

	// HitFlashDuration초 뒤 ClearHitFlash 호출. 같은 핸들로 다시 SetTimer하면 기존 타이머가 갱신됨.
	GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AMonsterBase::ClearHitFlash, HitFlashDuration, false);
}

void AMonsterBase::ClearHitFlash()
{
	// 번쩍임 끄기 (파라미터를 0으로 되돌림)
	GetMesh()->SetScalarParameterValueOnMaterials(HitFlashParamName, 0.f);
}
