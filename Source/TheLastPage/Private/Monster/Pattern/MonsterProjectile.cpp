#include "Monster/Pattern/MonsterProjectile.h"

#include "Monster/MonsterBase.h"
#include "Monster/Common/MonsterFXLibrary.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

AMonsterProjectile::AMonsterProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	// 1. 판정 구체: Pawn과는 겹침(Overlap), 벽(WorldStatic)과는 막힘(Block), 나머지는 무시
	//    → Visibility도 무시라서 커서 타겟팅을 가리지 않음.
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(25.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetCanEverAffectNavigation(false);

	// 2. 모양
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);        // 탄이 많아도 가볍게
	Mesh->SetReceivesDecals(false);    // 텔레그래프 빨간색이 묻지 않게

	// 3. 이동: 중력 없음, Fire()에서 킴
	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bAutoActivate = false;
}

void AMonsterProjectile::BeginPlay()
{
	Super::BeginPlay();

	SetLifeSpan(MaxLifeTime);
	Collision->OnComponentBeginOverlap.AddDynamic(this, &AMonsterProjectile::OnOverlap);
	Collision->OnComponentHit.AddDynamic(this, &AMonsterProjectile::OnHit);
}

void AMonsterProjectile::Fire(const FVector& Direction, float Speed, float InDamage)
{
	FVector Dir = Direction;
	Dir.Z = 0.f;  // 탑뷰: 수평으로만
	if (!Dir.Normalize())
	{
		Dir = GetActorForwardVector();
	}

	Damage = InDamage;
	SetActorRotation(Dir.Rotation());
	Movement->Velocity = Dir * Speed;
	Movement->Activate(true);

	// 사운드도 20개가 나오기 때문에 너무 시끄러우면 FireSound를 비우고, 몽타주 노티파이로 한 번만 재생.
	UMonsterFXLibrary::PlayFXAtLocation(this, nullptr, FireSound, GetActorLocation(), GetActorRotation());
}

void AMonsterProjectile::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 이미 맞췄거나, 쏜 본인/다른 몬스터면 통과
	if (bHit || !OtherActor || OtherActor == GetInstigator() || OtherActor->IsA<AMonsterBase>())
	{
		return;
	}
	bHit = true;

	AActor* Causer = GetInstigator() ? Cast<AActor>(GetInstigator()) : this;
	UGameplayStatics::ApplyDamage(OtherActor, Damage, GetInstigatorController(), Causer, UDamageType::StaticClass());

	UMonsterFXLibrary::ShakeIfPlayer(OtherActor, HitCameraShake);

	// TODO: 피격 이펙트 / 사운드
	Destroy();
}

void AMonsterProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	// 벽/기둥에 막힘
	Destroy();
}

void AMonsterProjectile::HitAndDestroy()
{
	UMonsterFXLibrary::PlayFXAtLocation(this, HitEffect, HitSound, GetActorLocation(), GetActorRotation());
	Destroy();
}
