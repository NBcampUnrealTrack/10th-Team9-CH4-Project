#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "StageTransitionActor.generated.h"

class UBoxComponent;

UCLASS()
class THELASTPAGE_API AStageTransitionActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()
	
public:	
	AStageTransitionActor();

	// BoxCollision와 상호작용했을 때 실행
	virtual void Interact_Implementation(AActor* Interactor) override;

	// BoxCollision와 상호작용 가능한지 검사
	virtual bool CanInteract_Implementation(AActor* Interactor) override;

	// 상호작용 허용 각도 반환
	virtual float GetInteractionAngle_Implementation() override;

	// 상호작용 허용 거리
	virtual float GetInteractionDistance_Implementation() override;

	// 상호작용 UI 문구
	virtual FText GetInteractionText_Implementation() override;

	UFUNCTION()
	void OnBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,	// 이벤트가 발생한 내 컴포넌트(BoxComp)
		AActor* OtherActor,							// 박스에 들어온 액터
		UPrimitiveComponent* OtherComp,				// 상대 액터에서 겹친 컴포넌트
		int32 OtherBodyIndex,						// 상대 컴포넌트의 물리 바디 인덱스
		bool bFromSweep,							// 이동 중 Sweep 검사로 겹침이 발생했는지
		const FHitResult& SweepResult				// Sweep으로 감지한 충돌 정보
	);

	UFUNCTION()
	void OnBoxEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);

protected:
	virtual void BeginPlay() override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BoxComp;
	
	// 이동할 스테이지 번호
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Stage")
	int32 StageIndex = 1;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Stage")
	bool bIsBossPortal = false;

	// 임시 테스트용 로비 귀환 포탈
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Stage|Test")
	bool bReturnToLobby = false;
};
