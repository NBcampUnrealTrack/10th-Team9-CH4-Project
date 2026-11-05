#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/NPCDialogueTypes.h"
#include "InteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnInteractionTargetChanged,
	AActor*,
	NewTarget
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDialogueLineChanged,
	FDialogueLine,
	DialogueLine
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueEnded);

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class THELASTPAGE_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	//탐색 반경 설정. 거리를 고정하면 캐릭터마다 범위 지정이 어려워서 변수로 설정
	UPROPERTY(EditDefaultsOnly)
	float InteractionRadius = 150.f;

private:
	// 현재 지속형 상호작용이 진행 중인지 나타내는 상태
	// 상호작용을 차단할지 판단하기 위한 상태 변수
	UPROPERTY(VisibleInstanceOnly, Category = "Interaction")
	bool bIsInteracting = false;

public:	
	UInteractionComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// NPC에게 받은 대사를 UI에 전달
	void NotifyDialogueLine(const FDialogueLine& DialogueLine);
	// 대화 종료를 UI에 알림
	void NotifyDialogueEnded();

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable)
	//탐색한 대상 반환, NPC, 스킬북, 문은 서로 다른 클래스지만 AActor를 상속하기 때문에 공통 타입으로 반환할 수 있음.
	//누구와 상호작용할 것인가? AActor를 반환해준다. F키 입력을 감지하거나 상호작용을 실행하는 것은 아님.
	AActor* FindInteractionTarget();

	UFUNCTION(BlueprintCallable)
	// 상호작용 입력을 받았을 때 실행할 함수
	void TryInteract();

	// NPC 대화 등 지속형 상호작용이 시작되면 상태를 true로 변경하는 함수
	// 이후 TryInteract()에서 새로운 상호작용 시도를 차단하도록 함
	void BeginInteraction();

	// 대화 종료 등 상호작용이 끝났을 때 호출하는 잠금 해제 함수
	void EndInteraction();

	// 현재 상호작용 중인지 확인하는 함수
	bool IsInteracting() const;

	// 주기적으로 대상을 탐색하고 변경 시 이벤트 발생
	void UpdateInteractionTarget();

public:
	// 대상 변경 사실을 UI에 전달
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionTargetChanged OnInteractionTargetChanged;

	// 화자 이름과 대사 내용을 UI에 전달
	UPROPERTY(BlueprintAssignable, Category = "Interaction|Dialogue")
	FOnDialogueLineChanged OnDialogueLineChanged;

	// 대화 종료 사실을 UI에 전달
	UPROPERTY(BlueprintAssignable, Category = "Interaction|Dialogue")
	FOnDialogueEnded OnDialogueEnded;

protected:
	// 플레이어 상호작용 디버깅 거리(BP에서 On/Off 가능)
	UPROPERTY(EditAnywhere, Category = "Interaction|Debug")
	bool bShowDebugRange = false;

	// 타겟 변경 타이머핸들
	FTimerHandle UpdateTargetHandle;

private:
	// 현재 상호작용 가능한 대상 저장
	UPROPERTY(Transient)
	TObjectPtr<AActor> CurrentTarget = nullptr;
};
