#include "Monster/Boss/BossArena.h"

#include "Components/SphereComponent.h"

ABossArena::ABossArena()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<USphereComponent>(TEXT("Bounds"));
	SetRootComponent(Bounds);
	Bounds->SetSphereRadius(1500.f);  // 기본 반지름 15m. 레벨에서 조절
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->ShapeColor = FColor::Orange;
	Bounds->SetLineThickness(10.f);
}

FVector ABossArena::GetFloorCenter() const
{
	return Bounds->GetComponentLocation();
}

float ABossArena::GetRadius() const
{
	return Bounds->GetScaledSphereRadius();
}

FRotator ABossArena::GetArenaRotation() const
{
	return FRotator(0.f, GetActorRotation().Yaw, 0.f);
}

FVector ABossArena::LocalToWorld(const FVector2D& Local) const
{
	return GetFloorCenter() + GetArenaRotation().RotateVector(FVector(Local.X, Local.Y, 0.f));
}

float ABossArena::GetHalfChordAt(float LocalY) const
{
	// 피타고라스: 반지름² = (옆 거리)² + (현의 절반)²
	const float R = GetRadius();
	const float A = FMath::Abs(LocalY);
	return A >= R ? 0.f : FMath::Sqrt(R * R - A * A);
}

