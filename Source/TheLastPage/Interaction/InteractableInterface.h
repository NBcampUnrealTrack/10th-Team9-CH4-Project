#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "InteractableInterface.generated.h"

// This class does not need to be modified.
UINTERFACE(MinimalAPI)
class UInteractableInterface : public UInterface
{
	GENERATED_BODY()
};

// 상호작용 대상이 지켜야 할 공통 규약
class THELASTPAGE_API IInteractableInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	void Interact(AActor* Interactor);

	// 상호작용을 실행하기 전에 대상의 상태를 확인한다.
	// 실제 상호작용과 조건 검사를 분리하여 불가능한 상태에서 실행되는 것을 방지한다.
	UFUNCTION(BlueprintNativeEvent)
	bool CanInteract(AActor* Interactor);

	// 상호작용 가능한 방향의 허용 각도 반환하는 함수
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	float GetInteractionAngle();

	// 실제 허용 거리 반환
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	float GetInteractionDistance();

	// 대상별 상호작용 안내 문구 반환
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	FText GetInteractionText();

	// 외곽선 사용 여부
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	bool ShouldShowInteractionOutline();
};
