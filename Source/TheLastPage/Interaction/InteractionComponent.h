#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/NPCDialogueTypes.h"
#include "TheLastPageGameInstance.h"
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

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnEndingDialogueCompleted,
	EEndingType,
	EndingType
);

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class THELASTPAGE_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UInteractionComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// NPC에게 받은 대사를 UI에 전달
	void NotifyDialogueLine(const FDialogueLine& DialogueLine);
	// 대화 종료를 UI에 알림
	void NotifyDialogueEnded();
	// NPC로부터 엔딩 대화 종료 알림을 받아 UI 이벤트를 발생
	// EndingType: 출력해야 할 엔딩 종류
	void NotifyEndingDialogueCompleted(EEndingType EndingType);

	// 박스에 진입한 상호작용 액터 등록
	void RegisterOverlapTarget(AActor* TargetActor);

	// 박스에서 나간 액터 제거
	void UnregisterOverlapTarget(AActor* TargetActor);

	// 현재 대화 중인 NPC의 다음 대사를 진행한다.
	// F / Space / 마우스 좌클릭 입력에서 공통으로 사용할 함수
	UFUNCTION(BlueprintCallable, Category = "Interaction|Dialogue")
	void AdvanceDialogue();
	
	// 현재 NPC와 대화 중인지 확인
	// BlueprintPure: BP에서 실행 핀 없이 값을 조회할 수 있음
	UFUNCTION(BlueprintPure, Category = "Interaction|Dialogue")
	bool IsDialogueActive() const;

protected:
	virtual void BeginPlay() override;

	//탐색한 대상 반환, NPC, 스킬북, 문은 서로 다른 클래스지만 AActor를 상속하기 때문에 공통 타입으로 반환할 수 있음.
	//누구와 상호작용할 것인가? AActor를 반환해준다. F키 입력을 감지하거나 상호작용을 실행하는 것은 아님.
	UFUNCTION(BlueprintCallable)
	AActor* FindInteractionTarget();

	// 상호작용 입력을 받았을 때 실행할 함수
	UFUNCTION(BlueprintCallable)
	void TryInteract();

	// NPC 대화 등 지속형 상호작용이 시작되면 상태를 true로 변경하는 함수
	// 이후 TryInteract()에서 새로운 상호작용 시도를 차단하도록 함
	void BeginInteraction();

	// 대화 종료 등 상호작용이 끝났을 때 호출하는 잠금 해제 함수
	void EndInteraction();

	// 현재 상호작용 중인지 확인하는 함수
	bool IsInteracting() const;

	// 현재 상호작용 대상 갱신 및 변경 시 UI 이벤트 전달
	void UpdateInteractionTarget();

	// 외곽선 표시 조건에 따라 강조할 대상 탐색 및 갱신
	void UpdateOutlineTargets();

	// 외곽선을 적용할 타겟
	void SetTargetOutline(AActor* Target, bool bEnable);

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

	// 엔딩 대화 종료 시 UI에 엔딩 종류를 전달하는 이벤트
	// UI는 이 이벤트를 구독하여 엔딩 종류에 맞는 화면을 출력
	UPROPERTY(BlueprintAssignable, Category = "Interaction|Ending")
	FOnEndingDialogueCompleted OnEndingDialogueCompleted;

protected:
	// 실제 상호작용 대상 탐색에 사용하는 기본 반경
	UPROPERTY(EditDefaultsOnly)
	float InteractionRadius = 150.f;

	// 실제 상호작용 거리와 독립적인 외곽선 탐색 반경
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Outline")
	float OutlineDetectionRadius = 250.f;

	// 외곽선 탐색 시 캐릭터가 바라보는 방향을 검사할지 결정
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Outline")
	bool bOutlineRequiresFacing = false;

	// 플레이어 상호작용 디버깅 거리(BP에서 On/Off 가능)
	UPROPERTY(EditAnywhere, Category = "Interaction|Debug")
	bool bShowDebugRange = false;

	// 상호작용 후보로 보관하는 용도, 박스 안에 있는 동안 유지되는 목록
	TArray<TWeakObjectPtr<AActor>> CandidateList;

	// 타겟 변경 타이머핸들
	FTimerHandle UpdateTargetHandle;

	// 외곽선 타겟 변경 타이머핸들
	FTimerHandle UpdateOutlineTargetHandle;

private:
	// 현재 실제 상호작용 조건을 만족하는 대상
	UPROPERTY(Transient)
	TObjectPtr<AActor> CurrentTarget = nullptr;

	// 현재 외곽선이 활성화된 액터들을 저장
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> CurrentOutlineTargets;

	// 현재 대화 중인 NPC를 저장한다.
	// 약한 참조를 사용하여 NPC가 제거되더라도 유효성을 검사할 수 있도록 한다.
	TWeakObjectPtr<AActor> ActiveDialogueNPC;

	// 현재 지속형 상호작용이 진행 중인지 나타내는 상태
	// 상호작용을 차단할지 판단하기 위한 상태 변수
	UPROPERTY(VisibleInstanceOnly, Category = "Interaction")
	bool bIsInteracting = false;
};
