#include "Monster/Pattern/DamageAuraComponent.h"


#include "Monster/MonsterBase.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

UDamageAuraComponent::UDamageAuraComponent()
{
	// 데미지는 타이머로 주니까 Tick은 필요 없음.
	PrimaryComponentTick.bCanEverTick = false;
}

void UDamageAuraComponent::BeginPlay()
{
	Super::BeginPlay();

	// 범위 표시 데칼을 런타임에 만들어서 이 컴포넌트에 붙임.
	if (DecalMaterial)
	{
		AuraDecal = NewObject<UDecalComponent>(GetOwner(), TEXT("AuraDecal"));
		AuraDecal->SetupAttachment(this);
		AuraDecal->RegisterComponent();

		// 아래(바닥)를 향해 투영. X = 투영 깊이, Y/Z = 반지름
		AuraDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		AuraDecal->DecalSize = FVector(300.f, Radius, Radius);

		// 텔레그래프 머티리얼 재사용: Progress 0 = 테두리 + 연한 안쪽, Color = 보라색
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(DecalMaterial, this);
		MID->SetScalarParameterValue(TEXT("Progress"), 0.f);
		MID->SetVectorParameterValue(TEXT("Color"), AuraColor);
		AuraDecal->SetDecalMaterial(MID);
	}

	SetAuraActive(bStartActive);
}

void UDamageAuraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 액터가 사라질 때 타이머 정리
	SetAuraActive(false);
	Super::EndPlay(EndPlayReason);
}

void UDamageAuraComponent::SetAuraActive(bool bActive)
{
	bAuraActive = bActive;

	if (AuraDecal)
	{
		AuraDecal->SetVisibility(bActive);
	}

	UWorld* World = GetWorld();
	if (!World) return;

	if (bActive)
	{
		// TickInterval마다 반복 실행
		World->GetTimerManager().SetTimer(DamageTimer, this, &UDamageAuraComponent::ApplyAuraDamage, TickInterval, true);
	}
	else
	{
		World->GetTimerManager().ClearTimer(DamageTimer);
	}
}

void UDamageAuraComponent::ApplyAuraDamage()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner) return;

	const FVector Center = GetComponentLocation();
	// 보스 크기(Scale)를 키우면 데칼은 같이 커지므로, 판정 반지름도 같이 키운다
	const float ScaledRadius = Radius * GetComponentScale().X;

	// 세로로 긴 캡슐로 넓게 찾고, 최종은 2D 거리로 판정 (텔레그래프와 같은 방식)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DamageAura), false, Owner);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeCapsule(ScaledRadius, FMath::Max(Radius, 300.f)), Params);

	TSet<AActor*> HitActors;
	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Target = Result.GetActor();

		// 비어 있거나, 몬스터(아군)거나, 이미 처리한 대상이면 건너뜀
		if (!Target || Target->IsA<AMonsterBase>() || HitActors.Contains(Target))
		{
			continue;
		}

		// 바닥에 그려진 원과 정확히 맞추기 위해 2D 거리로 최종 판정
		if (FVector::Dist2D(Center, Target->GetActorLocation()) > ScaledRadius)
		{
			continue;
		}

		HitActors.Add(Target);
		UGameplayStatics::ApplyDamage(Target, DamagePerTick, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		DrawDebugCircle(World, Center, ScaledRadius, 48, HitActors.Num() > 0 ? FColor::Red : FColor::Purple,
			false, TickInterval, 0, 2.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
	}
#endif
}

