#include "Monster/MonsterBase.h"
#include "Monster/AI/MonsterAIController.h"            // 기본 AI Controller 지정
#include "Monster/Common/MonsterFXLibrary.h"
#include "Components/CapsuleComponent.h"               // 이동용 캡슐 콜리전 (사망 시 끄기)
#include "Components/SphereComponent.h"                // 커서 타겟팅용 구체 콜리전 
#include "Components/DecalComponent.h"
#include "GameFramework/CharacterMovementComponent.h"  // 이동 속도, 회전, RVO 회피
#include "GameFramework/DamageType.h"
#include "Engine/DamageEvents.h"                       // FDamageEvent (DamageTypeClass 읽기)
#include "Engine/World.h"                              // SpawnActor
#include "TimerManager.h"                              // 피격 번쩍임 타이머        
#include "Kismet/GameplayStatics.h"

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

	// 피, 텔레그래프 등 바닥 데칼이 몬스터 몸에 묻지 않게
	GetMesh()->SetReceivesDecals(false);

}

void AMonsterBase::PostInitializeComponents()
{
	// ★ Super보다 먼저 스탯을 읽는다.
	// APawn::PostInitializeComponents(Super) 안에서 AI Controller가 스폰/빙의되고 BT가 시작되기 때문에,
	// 그 전에 스탯이 준비되어 있어야 컨트롤러가 공격 간격 등을 올바르게 읽음.
	// (생성자에서는 BP에서 지정한 StatTable/StatRowName 값이 아직 반영되지 않아서 안 됨)
	LoadStats();

	Super::PostInitializeComponents();

	// 풀링: 원래 충돌 설정 기억 (재활용할 때 복원)
	DefaultCapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();
	DefaultTargetingCollision = TargetingCollision->GetCollisionEnabled();
}

void AMonsterBase::LoadStats()
{
	// 행을 못 찾으면(테이블 미지정, 행 미선택, 행 삭제 등) 경고를 남기고 구조체 기본값으로 동작한다.
	if (const FMonsterStatRow* Row = StatRow.GetRow<FMonsterStatRow>(TEXT("MonsterStat")))
	{
		Stats = *Row;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: StatRow is not set or not found. Using default stats."), *GetName());
	}

	// 체력을 최대치로 채우고, 이동 속도를 스탯에 맞춘다.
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

	// 스킬인지 일반 공격인지 먼저 판정 (OnHit에서 이펙트/사운드를 나눠 쓰기 위해)
	bLastHitWasSkill = IsSkillDamage(DamageEvent, DamageCauser);

	// 체력 감소. Clamp로 0 아래 / 최대치 위로 벗어나지 않게 함.
	CurrentHP = FMath::Clamp(CurrentHP - Actual, 0.f, Stats.MaxHP);
	BroadcastHealth();  // HP바 갱신 (사망 처리보다 먼저 → 0이 된 것도 UI에 반영)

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
	// 때린 쪽 찾기 (DamageCauser = 플레이어 캐릭터 or 플레이어가 쏜 발사체 → 발사체면 Instigator가 플레이어)
	AActor* Attacker = (DamageCauser && DamageCauser->GetInstigator()) ? DamageCauser->GetInstigator() : DamageCauser;

	if (bLastHitWasSkill)
	{
		// 스킬: 이펙트 + 사운드. 공격자 쪽 몸 표면에서 터지고, 캡슐에 붙여서 몬스터가 움직여도 따라가게.
		FVector HitLoc = GetActorLocation();
		if (Attacker)
		{
			FVector ToAttacker = Attacker->GetActorLocation() - HitLoc;
			ToAttacker.Z = 0.f;  // 높이는 무시하고 수평 방향만
			HitLoc += ToAttacker.GetSafeNormal() * GetCapsuleComponent()->GetScaledCapsuleRadius();
		}
		UMonsterFXLibrary::PlayFXAttached(this, HitEffect, HitSound, GetCapsuleComponent(), HitLoc, HitEffectScale);
	}
	else if (BasicHitSound)
	{
		// 일반 공격(근접): 사운드만
		UGameplayStatics::PlaySoundAtLocation(this, BasicHitSound, GetActorLocation());
	}

	// [테스트용] 판정 확인 로그. 확인 끝나면 지워도 됨.
	UE_LOG(LogTemp, Log, TEXT("[Hit] %s <- %s (%s)"), *GetName(),
		DamageCauser ? *DamageCauser->GetName() : TEXT("None"),
		bLastHitWasSkill ? TEXT("Skill") : TEXT("Basic"));

	// 때린 쪽이 플레이어면 그 화면을 살짝 흔듦
	UMonsterFXLibrary::ShakeIfPlayer(Attacker, HitByPlayerCameraShake);

	// 피격 번쩍임 (탑뷰에서 "맞았다"를 가장 확실하게 보여주는 연출)
	PlayHitFlash();

	// 피격 몽타주. 단, 공격 몽타주 재생 중이면 생략함.
	// → 플레이어 공격(0.5초)이 몬스터 공격(2초)보다 빨라서, 피격마다 공격이 끊기면 무한 경직이 생김.
	if (HitMontage && GetCurrentMontage() != GetAttackMontage())
	{
		PlayAnimMontage(HitMontage);
	}

	// TODO: 넉백, 데미지 숫자 표시

	// 확률로 피 데칼
	if (FMath::FRand() < HitBloodChance)
	{
		SpawnBloodDecal(1.f);
	}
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

	// 풀 몬스터: 컨트롤러는 재사용하니까 삭제하지 않고 AI만 멈춤.
	// 일반 몬스터(레벨 배치, 보스): 기존처럼 컨트롤러 분리
	if (bPooled)
	{
		if (AMonsterAIController* AIC = Cast<AMonsterAIController>(GetController()))
		{
			AIC->StopAI();
		}
	}
	else
	{
		DetachFromControllerPendingDestroy();
	}

	// 사망 몽타주 재생
	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);
	}

	UMonsterFXLibrary::PlayFXAtLocation(this, DeathEffect, DeathSound, GetActorLocation(), GetActorRotation());

	SpawnBloodDecal(DeathBloodScale);

	// 드랍 → 알림 순서: 구독자(스테이지 클리어 판정 등)가 알림을 받는 시점에 드랍은 이미 끝나 있게.
	SpawnDrops();
	OnMonsterDied.Broadcast(this);

	// 사망 연출(DeathDestroyDelay초)이 끝나면: 풀 몬스터는 반납, 일반 몬스터는 삭제
	if (bPooled)
	{
		GetWorldTimerManager().SetTimer(ReturnToPoolTimer, this, &AMonsterBase::ReturnToPool, DeathDestroyDelay, false);
	}
	else
	{
		SetLifeSpan(DeathDestroyDelay);
	}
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

UAnimMontage* AMonsterBase::PickAttackMontage()
{
	// 비어 있는 칸은 빼고 후보 모으기
	TArray<UAnimMontage*> Candidates;
	for (UAnimMontage* Montage : AttackMontageVariants)
	{
		if (Montage)
		{
			Candidates.Add(Montage);
		}
	}

	// 후보가 있으면 랜덤, 없으면 기본 AttackMontage
	CurrentAttackMontage = (Candidates.Num() > 0)
		? Candidates[FMath::RandRange(0, Candidates.Num() - 1)]
		: AttackMontage.Get();

	return CurrentAttackMontage;
}

void AMonsterBase::PlayHitFlash()
{
	// 오버레이 머티리얼: 원래 머티리얼 위에 한 겹 덮어씌움. (UE5.1+)
	// → 에셋 머티리얼에 파라미터를 추가하지 않아도 모든 몬스터에 같은 효과를 줄 수 있음.
	if (!HitFlashMaterial) return;
	GetMesh()->SetOverlayMaterial(HitFlashMaterial);

	// HitFlashDuration초 뒤 ClearHitFlash 호출. 연속으로 맞으면 타이머가 갱신되어 번쩍임이 이어짐.
	GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AMonsterBase::ClearHitFlash, HitFlashDuration, false);
}

void AMonsterBase::ClearHitFlash()
{
	// 오버레이 제거 → 원래 모습으로
	GetMesh()->SetOverlayMaterial(nullptr);
}

void AMonsterBase::ReturnToPool()
{
	DeactivateToPool();
	OnReturnedToPool.Broadcast(this);  // 풀 관리자에게 "빈자리 생김"
}

void AMonsterBase::SpawnBloodDecal(float SizeScale)
{
	if (!BloodDecal)
	{
		return;  // 머티리얼 미지정 → 안 뿌림
	}

	// 위치: 발밑(캡슐 바닥) + 살짝 흩뿌리기
	FVector Location = GetActorLocation();
	Location.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Location += FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0.f);

	// 회전: 바닥을 향하게(Pitch -90) + 랜덤으로 돌려서 매번 다른 모양
	const FRotator Rotation(-90.f, 0.f, FMath::FRandRange(0.f, 360.f));

	// 크기: 배율 × 랜덤(0.8~1.2)
	const FVector Size = BloodDecalSize * SizeScale * FMath::FRandRange(0.8f, 1.2f);

	// LifeSpan은 0으로 두고, 아래 SetFadeOut으로 "유지 → 서서히 사라짐 → 삭제"를 처리
	if (UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(this, BloodDecal, Size, Location, Rotation, 0.f))
	{
		Decal->SortOrder = BloodDecalSortOrder;
		Decal->SetFadeOut(BloodDecalLifeSpan * 0.7f, BloodDecalLifeSpan * 0.3f, false);
	}
}

void AMonsterBase::DeactivateToPool()
{
	bInPool = true;

	// 남아 있는 타이머/연출 정리
	GetWorldTimerManager().ClearTimer(ReturnToPoolTimer);
	ClearHitFlash();
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->StopAllMontages(0.f);
	}

	// AI 정지 (컨트롤러는 유지)
	if (AMonsterAIController* AIC = Cast<AMonsterAIController>(GetController()))
	{
		AIC->StopAI();
	}

	// 숨기기 + 충돌/이동/애니메이션 정지 → 대기 중에는 아무 비용이 들지 않게
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	GetMesh()->SetComponentTickEnabled(false);
}

void AMonsterBase::ActivateFromPool(const FVector& Location, const FRotator& Rotation)
{
	bInPool = false;

	// [초기화 체크리스트] ↓ 하나라도 빠지면 "죽은 채로 나오는" 버그

	// 1. 위치 (텔레포트)
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	// 2. 생존 상태: 사망 해제, HP 최대, 데미지 받기 ON
	bIsDead = false;
	CurrentHP = Stats.MaxHP;
	SetCanBeDamaged(true);
	BroadcastHealth();

	// 3. 연출 정리: 번쩍임, 몽타주(사망 몽타주가 남아 있을 수 있음)
	ClearHitFlash();
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->StopAllMontages(0.f);
	}

	// 4. 충돌 복원 (Die에서 꺼둔 것)
	SetActorEnableCollision(true);
	GetCapsuleComponent()->SetCollisionEnabled(DefaultCapsuleCollision);
	TargetingCollision->SetCollisionEnabled(DefaultTargetingCollision);

	// 5. 이동/애니메이션 다시 켜기
	GetMesh()->SetComponentTickEnabled(true);
	GetCharacterMovement()->SetComponentTickEnabled(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed;

	// 6. 보이기
	SetActorHiddenInGame(false);

	// 7. AI 다시 시작 (BT 처음부터 + BB 초기화)
	if (AMonsterAIController* AIC = Cast<AMonsterAIController>(GetController()))
	{
		AIC->RestartAI();
	}
}

bool AMonsterBase::IsSkillDamage(const FDamageEvent& DamageEvent, AActor* DamageCauser) const
{
	// 1순위: DamageType으로 구분 (캐릭터 쪽이 스킬용 DamageType을 넘기는 경우)
	if (const UClass* TypeClass = DamageEvent.DamageTypeClass.Get())
	{
		for (const TSubclassOf<UDamageType>& SkillType : SkillDamageTypes)
		{
			if (SkillType && TypeClass->IsChildOf(SkillType))
			{
				return true;
			}
		}
	}

	// 2순위: 때린 액터가 Pawn(플레이어 본인)이 아니면 → 투사체/스킬 액터로 보고 스킬 처리
	if (DamageCauser && !DamageCauser->IsA<APawn>())
	{
		return true;
	}

	// 그 외: 플레이어가 직접 때린 일반 공격
	return false;
}