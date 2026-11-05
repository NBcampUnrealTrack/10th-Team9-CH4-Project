#include "Monster/Pattern/TelegraphActor.h"

#include "Monster/MonsterBase.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

ATelegraphActor::ATelegraphActor()
{
	// Tick은 쓰지만, StartTelegraph가 불리기 전까지는 꺼버림.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
	Decal->SetupAttachment(Root);
	// 데칼은 기본적으로 X축 방향으로 투영된다. Pitch -90으로 돌려서 바닥(아래)을 향하게 함.
	Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
}

void ATelegraphActor::StartTelegraph(float InRadius, float InWarningTime, float InDamage)
{
	Radius = InRadius;
	WarningTime = FMath::Max(InWarningTime, 0.01f);  // 0으로 나누기 방지
	Damage = InDamage;
	Elapsed = 0.f;

	// 데칼 크기: X = 투영 깊이(위아래로 얼마나 닿을지), Y/Z = 가로/세로 반지름
	Decal->DecalSize = FVector(200.f, Radius, Radius);
	Decal->MarkRenderStateDirty();  // 런타임에 크기를 바꾸면 렌더 갱신을 알려줘야 반영됨.

	// 머티리얼을 동적 인스턴스로 만들어야 Progress 값을 실시간으로 바꿀 수 있음.
	if (DecalMaterial)
	{
		DecalMID = UMaterialInstanceDynamic::Create(DecalMaterial, this);
		DecalMID->SetScalarParameterValue(ProgressParamName, 0.f);
		Decal->SetDecalMaterial(DecalMID);
	}

	bActive = true;
	SetActorTickEnabled(true);
}

void ATelegraphActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive)
	{
		return;
	}

	// 진행도 0 → 1
	Elapsed += DeltaSeconds;
	const float Progress = FMath::Clamp(Elapsed / WarningTime, 0.f, 1.f);
	if (DecalMID)
	{
		DecalMID->SetScalarParameterValue(ProgressParamName, Progress);
	}

	// 예고 끝 → 판정 → 제거
	if (Elapsed >= WarningTime)
	{
		bActive = false;
		SetActorTickEnabled(false);
		ApplyHit();
		Destroy();
	}
}

void ATelegraphActor::ApplyHit()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Center = GetActorLocation();

	// 세로로 긴 캡슐로 검사한다. 액터는 바닥에 있고 플레이어 캡슐 중심은 공중에 있어서,
	// 구체로 검사하면 원 가장자리에 선 플레이어가 높이 차이 때문에 빠질 수 있음.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TelegraphHit), false, GetInstigator());  // 쏜 몬스터 자신은 제외
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeCapsule(Radius, FMath::Max(Radius, 300.f)), Params);

	TSet<AActor*> HitActors;
	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* HitActor = Result.GetActor();

		// 비어 있거나, 몬스터(아군)거나, 이미 맞은 대상이면 건너뜀
		if (!HitActor || HitActor->IsA<AMonsterBase>() || HitActors.Contains(HitActor))
		{
			continue;
		}

		// 최종 판정은 2D 거리로. 바닥에 그려진 원과 정확히 일치시키기 위함.
		if (FVector::Dist2D(Center, HitActor->GetActorLocation()) > Radius)
		{
			continue;
		}

		HitActors.Add(HitActor);

		// DamageCauser: 쏜 몬스터가 있으면 몬스터, 없으면 텔레그래프 자신
		AActor* Causer = GetInstigator() ? Cast<AActor>(GetInstigator()) : this;
		UGameplayStatics::ApplyDamage(HitActor, Damage, GetInstigatorController(), Causer, UDamageType::StaticClass());
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		// 바닥(XY 평면)에 원 그리기. 맞으면 빨강, 빗나가면 초록. 0.5초 표시.
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Green;
		DrawDebugCircle(World, Center + FVector(0, 0, 5), Radius, 48, Color, false, 0.5f, 0, 3.f,
			FVector(1, 0, 0), FVector(0, 1, 0), false);
	}
#endif

	// TODO: 판정 순간 이펙트(Niagara) / 사운드
}

