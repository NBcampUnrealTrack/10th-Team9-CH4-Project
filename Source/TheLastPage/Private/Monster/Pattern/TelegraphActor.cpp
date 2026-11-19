#include "Monster/Pattern/TelegraphActor.h"

#include "Monster/MonsterBase.h"
#include "Monster/Common/MonsterFXLibrary.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

// 판정용 세로 높이(절반). 바닥에 있는 텔레그래프와 공중의 플레이어 캡슐 중심 사이 높이 차를 덮는다.
static constexpr float HitHalfHeight = 300.f;

ATelegraphActor::ATelegraphActor()
{
	// Tick은 쓰지만, StartTelegraph가 불리기 전까지는 꺼버림.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
	Decal->SetupAttachment(Root);
	// 데칼은 X축 방향으로 투영된다. Pitch -90으로 돌려서 바닥(아래)을 향하게 한다.
	// 이렇게 돌리면 데칼 크기의 Y = 액터 옆방향(폭), Z = 액터 앞방향(길이)이 된다.
	Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
}

void ATelegraphActor::StartTelegraph(float InRadius, float InWarningTime, float InDamage)
{
	Shape = ETelegraphShape::Circle;
	Radius = InRadius;

	// 데칼 크기: X = 투영 깊이, Y/Z = 반지름
	Decal->DecalSize = FVector(200.f, Radius, Radius);
	BeginWarning(InWarningTime, InDamage);
}

void ATelegraphActor::StartRectangle(float InLength, float InWidth, float InWarningTime, float InDamage)
{
	Shape = ETelegraphShape::Rectangle;
	HalfLength = InLength * 0.5f;
	HalfWidth = InWidth * 0.5f;

	// 데칼 크기: X = 투영 깊이, Y = 옆방향 절반 폭, Z = 앞방향 절반 길이 (Pitch -90 회전 기준)
	Decal->DecalSize = FVector(200.f, HalfWidth, HalfLength);
	BeginWarning(InWarningTime, InDamage);
}

void ATelegraphActor::StartSector(float InRadius, float InAngleDeg, float InWarningTime, float InDamage)
{
	Shape = ETelegraphShape::Sector;
	Radius = InRadius;
	HalfAngleDeg = FMath::Clamp(InAngleDeg * 0.5f, 1.f, 180.f);

	// 데칼은 원형과 같은 크기(꼭짓점 중심의 정사각형). 부채꼴 모양은 머티리얼이 잘라냄.
	Decal->DecalSize = FVector(200.f, Radius, Radius);
	BeginWarning(InWarningTime, InDamage);

	// MID는 BeginWarning에서 만들어지므로 그 다음에 각도를 넘김.
	if (DecalMID)
	{
		DecalMID->SetScalarParameterValue(HalfAngleParamName, HalfAngleDeg);
	}
}

void ATelegraphActor::BeginWarning(float InWarningTime, float InDamage)
{
	WarningTime = FMath::Max(InWarningTime, 0.01f);  // 0으로 나누기 방지
	Damage = InDamage;
	Elapsed = 0.f;

	Decal->MarkRenderStateDirty();  // 런타임에 크기를 바꾸면 렌더 갱신을 알려줘야 반영된다

	// 동적 머티리얼이어야 Progress를 실시간으로 바꿀 수 있다.
	if (DecalMaterial)
	{
		DecalMID = UMaterialInstanceDynamic::Create(DecalMaterial, this);
		DecalMID->SetScalarParameterValue(ProgressParamName, 0.f);
		Decal->SetDecalMaterial(DecalMID);
	}

	bActive = true;
	SetActorTickEnabled(true);

	// 경고 시작 사운드
	UMonsterFXLibrary::PlayFXAtLocation(this, nullptr, WarningSound, GetActorLocation(), GetActorRotation());
}

void ATelegraphActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive) return;

	// 진행도 0 → 1
	Elapsed += DeltaSeconds;
	const float Progress = FMath::Clamp(Elapsed / WarningTime, 0.f, 1.f);
	if (DecalMID)
	{
		DecalMID->SetScalarParameterValue(ProgressParamName, Progress);
	}

	if (Elapsed >= WarningTime)
	{
		bActive = false;
		SetActorTickEnabled(false);

		// 공격 범위 정보를 블루프린트에 전달하고 가시 이펙트 생성 요청
		OnBurstTriggered(Shape, HalfLength * 2.f, HalfWidth * 2.f, Radius, HalfAngleDeg);

		// 폭발 연출 (표시 전용 텔레그래프는 BP에서 칸을 비워두면 재생 안 됨)
		UMonsterFXLibrary::PlayFXAtLocation(this, ExplodeEffect, ExplodeSound,
			GetActorLocation(), GetActorRotation(), ExplodeEffectScale);

		UMonsterFXLibrary::ShakeAtLocation(this, ExplodeCameraShake, GetActorLocation(), ShakeInnerRadius, ShakeOuterRadius);

		if (Damage > 0.f)
		{
			ApplyHit();
		}
		Destroy();
	}
}

bool ATelegraphActor::IsInside(const AActor* Target) const
{
	if (!Target) return false;

	if (Shape == ETelegraphShape::Circle)
	{
		// 원형: 중심에서의 2D 거리
		return FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= Radius;
	}

	if (Shape == ETelegraphShape::Sector)
	{
		// 부채꼴: 거리 안 + 앞방향과의 각도가 반각 이내
		const FVector To = Target->GetActorLocation() - GetActorLocation();
		const FVector2D To2D(To.X, To.Y);
		if (To2D.Size() > Radius) return false;
		if (To2D.IsNearlyZero()) return true;  // 꼭짓점 바로 위

		const FVector Fwd = GetActorForwardVector();
		const float Cos = FVector2D::DotProduct(To2D.GetSafeNormal(), FVector2D(Fwd.X, Fwd.Y).GetSafeNormal());
		return Cos >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
	}

	// 직사각형: 대상 위치를 "텔레그래프 기준 좌표"로 바꿔서 비교
	// → 직사각형이 회전돼 있어도 X(길이), Y(폭) 범위만 보면 됨.
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Target->GetActorLocation());
	return FMath::Abs(Local.X) <= HalfLength && FMath::Abs(Local.Y) <= HalfWidth;
}

void ATelegraphActor::ApplyHit()
{
	UWorld* World = GetWorld();
	if (!World) return;

	const FVector Center = GetActorLocation();

	// 1. 모양에 맞는 넓은 범위로 후보를 찾는다.
	FCollisionShape QueryShape = (Shape == ETelegraphShape::Rectangle)
		? FCollisionShape::MakeBox(FVector(HalfLength, HalfWidth, HitHalfHeight))
		: FCollisionShape::MakeCapsule(Radius, FMath::Max(Radius, HitHalfHeight));

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TelegraphHit), false, GetInstigator());
	World->OverlapMultiByObjectType(Overlaps, Center, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn),
		QueryShape, Params);

	// 2. 후보 중 실제로 범위 안에 있는 대상에게만 데미지
	TSet<AActor*> HitActors;
	AActor* Causer = GetInstigator() ? Cast<AActor>(GetInstigator()) : this;

	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* HitActor = Result.GetActor();
		if (!HitActor || HitActor->IsA<AMonsterBase>() || HitActors.Contains(HitActor)) continue;
		if (!IsInside(HitActor)) continue;

		HitActors.Add(HitActor);
		UGameplayStatics::ApplyDamage(HitActor, Damage, GetInstigatorController(), Causer, UDamageType::StaticClass());
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Green;
		if (Shape == ETelegraphShape::Circle)
		{
			DrawDebugCircle(World, Center + FVector(0, 0, 5), Radius, 48, Color, false, 0.5f, 0, 3.f,
				FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
		else if (Shape == ETelegraphShape::Sector)
		{
			// 양쪽 변 + 호를 선분으로
			const FVector C = Center + FVector(0, 0, 5);
			const float Yaw = GetActorRotation().Yaw;
			const int32 Segments = 16;
			FVector Prev = C + FRotator(0, Yaw - HalfAngleDeg, 0).Vector() * Radius;
			DrawDebugLine(World, C, Prev, Color, false, 0.5f, 0, 3.f);
			for (int32 i = 1; i <= Segments; ++i)
			{
				const float A = Yaw - HalfAngleDeg + (2.f * HalfAngleDeg) * i / Segments;
				const FVector P = C + FRotator(0, A, 0).Vector() * Radius;
				DrawDebugLine(World, Prev, P, Color, false, 0.5f, 0, 3.f);
				Prev = P;
			}
			DrawDebugLine(World, C, Prev, Color, false, 0.5f, 0, 3.f);
		}
		else
		{
			DrawDebugBox(World, Center + FVector(0, 0, 5), FVector(HalfLength, HalfWidth, 5.f), GetActorQuat(),
				Color, false, 0.5f, 0, 3.f);
		}
	}
#endif

	// TODO: 판정 순간 이펙트(Niagara) / 사운드
}

