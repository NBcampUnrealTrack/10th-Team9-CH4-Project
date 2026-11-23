// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "DashComponent.generated.h"

// 캐릭터의 지상 대시와 쿨타임을 관리하는 로컬 싱글플레이용 컴포넌트
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class UDashComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UDashComponent();

    // 지정한 위치를 향해 대시를 시도하고 실제 시작 여부를 반환
    UFUNCTION(BlueprintCallable, Category = "Dash")
    bool TryDashToLocation(FVector TargetLocation);

    // 입력 시점의 캐릭터 정면 방향으로 대시 요청
    UFUNCTION(BlueprintCallable, Category = "Dash")
    bool TryDashForward();

    // 조종 중인 플레이어의 커서 위치를 확인한 뒤 대시를 요청
    UFUNCTION(BlueprintCallable, Category = "Dash")
    bool TryDashFromCursor();

    UFUNCTION(BlueprintPure, Category = "Dash")
    bool IsDashing() const
    {
        return bIsDashing;
    }

    // 대시 시작 시점을 기준으로 남은 재사용 대기시간을 초 단위로 반환
    UFUNCTION(BlueprintPure, Category = "Dash")
    float GetCooldownRemaining() const;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    // 대시 이동 소스를 해제하고 수평 이동을 정리
    void EndDash();

    // 단위는 cm이며 캐릭터 BP의 기본값에서 조정
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dash", meta = (AllowPrivateAccess = "true", ClampMin = "1.0"))
    float DashDistance = 600.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dash", meta = (AllowPrivateAccess = "true", ClampMin = "0.01"))
    float DashDuration = 0.2f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dash", meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
    float DashCooldown = 5.0f;

    bool bIsDashing = false;
    double NextDashTime = 0.0;
    uint16 RootMotionSourceID = 0;
    FTimerHandle DashEndTimer;
};

