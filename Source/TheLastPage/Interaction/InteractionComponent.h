#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class THELASTPAGE_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	//탐색 반경 설정. 거리를 고정하면 캐릭터마다 범위 지정이 어려워서 변수로 설정
	UPROPERTY(EditDefaultsOnly)
	float InteractionRadius = 200.f;

private:
	// 현재 지속형 상호작용이 진행 중인지 나타내는 상태
	// 상호작용을 차단할지 판단하기 위한 상태 변수
	UPROPERTY(VisibleInstanceOnly, Category = "Interaction")
	bool bIsInteracting = false;

public:	
	UInteractionComponent();

protected:
	virtual void BeginPlay() override;

	//탐색한 대상 반환, NPC, 스킬북, 문은 서로 다른 클래스지만 AActor를 상속하기 때문에 공통 타입으로 반환할 수 있음.
	//누구와 상호작용할 것인가? AActor를 반환해준다. F키 입력을 감지하거나 상호작용을 실행하는 것은 아님.
	AActor* FindInteractionTarget();

	// 상호작용 입력을 받았을 때 실행할 함수
	void TryInteract();

	// NPC 대화 등 지속형 상호작용이 시작되면 상태를 true로 변경하는 함수
	// 이후 TryInteract()에서 새로운 상호작용 시도를 차단하도록 함
	void BeginInteraction();

	// 대화 종료 등 상호작용이 끝났을 때 호출하는 잠금 해제 함수
	void EndInteraction();

	// 현재 상호작용 중인지 확인하는 함수
	bool IsInteracting() const;

public:	
	//virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};
