// Fill out your copyright notice in the Description page of Project Settings.


#include "DashComponent.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/RootMotionSource.h"

UDashComponent::UDashComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

float UDashComponent::GetCooldownRemaining() const
{
    const UWorld* World = GetWorld();
    return World
        ? static_cast<float>(FMath::Max(0.0, NextDashTime - World->GetTimeSeconds()))
        : 0.0f;
}

bool UDashComponent::TryDashFromCursor()
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character))
    {
        return false;
    }

    APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
    if (!IsValid(PlayerController))
    {
        return false;
    }

    FHitResult Hit;
    if (!PlayerController->GetHitResultUnderCursor(ECC_Visibility, false, Hit))
    {
        return false;
    }
    return TryDashToLocation(Hit.ImpactPoint);
}

bool UDashComponent::TryDashToLocation(FVector TargetLocation)
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character))
    {
        return false;
    }

    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    UWorld* World = GetWorld();
    if (!World || !IsValid(Movement) || bIsDashing || GetCooldownRemaining() > 0.0f)
    {
        return false;
    }

    // 지상에서만 시작하고 잘못된 설정으로 속도를 계산하지 않도록 검사
    if (!Movement->IsMovingOnGround() || TargetLocation.ContainsNaN()
        || !FMath::IsFinite(DashDuration) || DashDuration <= 0.0f
        || !FMath::IsFinite(DashDistance) || DashDistance <= 0.0f
        || !FMath::IsFinite(DashCooldown) || DashCooldown < 0.0f)
    {
        return false;
    }

    // 높이 차이를 제외하고 입력 시점의 방향을 고정
    FVector Direction = (TargetLocation - Character->GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero())
    {
        Direction = Character->GetActorForwardVector().GetSafeNormal2D();
    }
    if (Direction.IsNearlyZero())
    {
        return false;
    }

    // 기존 클릭 이동 명령과 누적 입력이 대시를 방해하지 않도록 정리
    AController* Controller = Character->GetController();
    if (IsValid(Controller))
    {
        Controller->StopMovement();
    }
    Movement->StopMovementImmediately();
    Character->ConsumeMovementInputVector();

    // 위치를 직접 옮기는 대신 캐릭터 이동 처리에 맡겨 지형과 캡슐 충돌을 반영
    TSharedPtr<FRootMotionSource_ConstantForce> Source = MakeShared<FRootMotionSource_ConstantForce>();
    Source->InstanceName = FName(TEXT("SpaceDash"));
    Source->Priority = 1000;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Duration = DashDuration;
    Source->Force = Direction * (DashDistance / DashDuration);
    Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
    Source->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

    RootMotionSourceID = Movement->ApplyRootMotionSource(Source);
    bIsDashing = true;
    NextDashTime = World->GetTimeSeconds() + DashCooldown;
    World->GetTimerManager().SetTimer(DashEndTimer, this, &UDashComponent::EndDash, DashDuration, false);
    return true;
}

void UDashComponent::EndDash()
{
    if (!bIsDashing)
    {
        return;
    }

    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (IsValid(Character))
    {
        UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
        if (IsValid(Movement))
        {
            Movement->RemoveRootMotionSourceByID(RootMotionSourceID);
            // 절벽 밖으로 이동한 경우 수평 이동만 멈추고 현재 낙하 속도는 유지
            const float VerticalSpeed = Movement->Velocity.Z;
            Movement->StopMovementImmediately();
            if (Movement->IsFalling())
            {
                Movement->Velocity.Z = VerticalSpeed;
            }
        }
    }
    bIsDashing = false;
}

void UDashComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 소유 캐릭터가 제거될 때 예약된 콜백과 대시 이동 소스를 함께 정리
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(DashEndTimer);
    }
    EndDash();
    Super::EndPlay(EndPlayReason);
}

bool UDashComponent::TryDashForward()
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character))
    {
        return false;
    }

    // 높이 차이를 제외한 캐릭터 정면 방향 사용
    const FVector ForwardDirection =
        Character->GetActorForwardVector().GetSafeNormal2D();

    if (ForwardDirection.IsNearlyZero())
    {
        return false;
    }

    // 기존 대시 처리에 정면의 목표 위치를 전달해 이동과 쿨타임 재사용
    const FVector TargetLocation =
        Character->GetActorLocation() + ForwardDirection;

    return TryDashToLocation(TargetLocation);
}
