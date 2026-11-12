#include "Monster/MonsterSpawnVolume.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Monster/MonsterBase.h"

AMonsterSpawnVolume::AMonsterSpawnVolume()
{
	SpawnBounds = CreateDefaultSubobject<UBoxComponent>(
		TEXT("SpawnBounds")
	);

	SetRootComponent(SpawnBounds);

	PrimaryActorTick.bCanEverTick = false;

	SpawnBounds->SetBoxExtent(FVector(500.0f, 500.0f, 300.0f));
	SpawnBounds->ShapeColor = FColor::Green;

	// 플레이어의 이동은 막지 않고 Pawn의 진입만 감지한다.
	SpawnBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SpawnBounds->SetCollisionObjectType(ECC_WorldDynamic);
	SpawnBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	SpawnBounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SpawnBounds->SetGenerateOverlapEvents(true);

	SpawnBounds->OnComponentBeginOverlap.AddDynamic(
		this,
		&AMonsterSpawnVolume::HandleSpawnBoundsBeginOverlap
	);
}

void AMonsterSpawnVolume::HandleSpawnBoundsBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult
)
{
	if (!HasAuthority() || bHasTriggered)
	{
		return;
	}

	const APawn* PlayerPawn = Cast<APawn>(OtherActor);

	// 몬스터도 Pawn이므로 플레이어가 조종하는 Pawn인지 확인한다.
	if (!IsValid(PlayerPawn) || !PlayerPawn->IsPlayerControlled())
	{
		return;
	}

	if (!MonsterClass || SpawnCount <= 0 || MaxSpawnAttempts <= 0)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("%s: 몬스터 클래스 또는 스폰 수 설정을 확인하세요."),
			*GetName()
		);
		return;
	}

	// 생성 과정에서 추가 오버랩이 발생해도 다시 실행되지 않게 한다.
	bHasTriggered = true;

	SpawnBounds->SetGenerateOverlapEvents(false);
	SpawnBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const int32 SpawnedCount = SpawnMonsters();

	if (SpawnedCount < SpawnCount)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("%s: 몬스터 %d/%d마리 생성. 바닥 충돌과 공간을 확인하세요."),
			*GetName(),
			SpawnedCount,
			SpawnCount
		);
	}
}

int32 AMonsterSpawnVolume::SpawnMonsters()
{
	UWorld* World = GetWorld();

	if (!World || !MonsterClass)
	{
		return 0;
	}

	const AMonsterBase* DefaultMonster =
		MonsterClass.GetDefaultObject();

	if (!IsValid(DefaultMonster))
	{
		return 0;
	}

	const UCapsuleComponent* CapsuleComponent =
		DefaultMonster->GetCapsuleComponent();

	if (!IsValid(CapsuleComponent))
	{
		return 0;
	}

	const float CapsuleHalfHeight =
		CapsuleComponent->GetScaledCapsuleHalfHeight();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;

	// 다른 액터와 겹치면 생성하지 않고 새로운 위치를 시도한다.
	SpawnParameters.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

	const FRotator SpawnRotation(
		0.0f,
		GetActorRotation().Yaw,
		0.0f
	);

	int32 SpawnedCount = 0;

	for (int32 MonsterIndex = 0; MonsterIndex < SpawnCount; ++MonsterIndex)
	{
		for (int32 AttemptIndex = 0;
			AttemptIndex < MaxSpawnAttempts;
			++AttemptIndex)
		{
			FVector SpawnLocation = FVector::ZeroVector;

			if (!FindSpawnLocation(CapsuleHalfHeight, SpawnLocation))
			{
				continue;
			}

			AMonsterBase* SpawnedMonster =
				World->SpawnActor<AMonsterBase>(
					MonsterClass,
					SpawnLocation,
					SpawnRotation,
					SpawnParameters
				);

			if (IsValid(SpawnedMonster))
			{
				++SpawnedCount;
				break;
			}
		}
	}

	return SpawnedCount;
}

bool AMonsterSpawnVolume::FindSpawnLocation(
	float CapsuleHalfHeight,
	FVector& OutSpawnLocation
) const
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	const FVector BoxExtent = SpawnBounds->GetUnscaledBoxExtent();
	const FTransform BoundsTransform =
		SpawnBounds->GetComponentTransform();

	const FVector LocalPoint(
		FMath::FRandRange(-BoxExtent.X, BoxExtent.X),
		FMath::FRandRange(-BoxExtent.Y, BoxExtent.Y),
		0.0f
	);

	const FVector TraceStart = BoundsTransform.TransformPosition(
		LocalPoint + FVector(0.0f, 0.0f, BoxExtent.Z)
	);

	const FVector TraceEnd = BoundsTransform.TransformPosition(
		LocalPoint - FVector(0.0f, 0.0f, BoxExtent.Z)
	);

	FCollisionObjectQueryParams ObjectQueryParameters;
	ObjectQueryParameters.AddObjectTypesToQuery(ECC_WorldStatic);

	FCollisionQueryParams QueryParameters;
	QueryParameters.AddIgnoredActor(this);

	FHitResult FloorHit;

	const bool bHitFloor = World->LineTraceSingleByObjectType(
		FloorHit,
		TraceStart,
		TraceEnd,
		ObjectQueryParameters,
		QueryParameters
	);

	// 벽이나 가파른 면 위에 몬스터가 생성되는 것을 방지한다.
	if (!bHitFloor || FloorHit.ImpactNormal.Z < 0.7f)
	{
		return false;
	}

	// 캐릭터 위치는 캡슐 중심이므로 반높이만큼 올려 바닥에 묻히지 않게 한다.
	OutSpawnLocation = FloorHit.ImpactPoint
		+ FVector(0.0f, 0.0f, CapsuleHalfHeight + 2.0f);

	return true;
}