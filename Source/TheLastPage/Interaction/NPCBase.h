#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
// NPC가 공통 상호작용 인터페이스를 사용할 수 있도록 포함
#include "Interaction/InteractableInterface.h"
#include "Interaction/NPCDialogueTypes.h"
#include "NPCBase.generated.h"

struct FDialogueLine;

// 기본 액터 기능을 상속하고, 상호작용 인터페이스를 구현
UCLASS()
class THELASTPAGE_API ANPCBase : public AActor, public IInteractableInterface
{
	GENERATED_BODY()
	
public:	
	ANPCBase();

	// 플레이어가 NPC와 상호작용했을 때 실행
	virtual void Interact_Implementation(AActor* Interactor) override;

	// 현재 NPC와 상호작용할 수 있는지 검사
	virtual bool CanInteract_Implementation(AActor* Interactor) override;

	// NPC가 허용하는 상호작용 방향의 각도 반환
	virtual float GetInteractionAngle_Implementation() override;

	// 실제 상호작용 허용 거리
	virtual float GetInteractionDistance_Implementation() override;

	// NPC 상호작용 UI 문구
	virtual FText GetInteractionText_Implementation() override;

	// NPC 외곽선
	virtual bool ShouldShowInteractionOutline_Implementation() override;

	// 조건(스테이지 클리어)에 맞는 대사 묶음을 찾아서 가져오는 함수
	const FStageDialogue* FindStageDialogue(int32 ClearedStage);

protected:
	virtual void BeginPlay() override;
	
protected:
	// NPC별로 블루프린트에서 설정할 수 있는 상호작용 허용 각도
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionAngle = 45.f;

	// NPC 상호작용 거리
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionDistance = 250.f;

	// 현재 대화에서 몇 번째 대사를 출력할 차례인지 저장
	// 대화가 종료되면 0으로 초기화
	int32 CurrentDialogueIndex = 0;

	// 메인 NPC인지 아닌지 구분하기 위한 변수
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	bool bIsMainNPC = false;

	// NPC의 루트 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	// NPC가 보유한 대사 목록
	// FDialogueLine 구조체를 여러 개 저장하는 배열
	TArray<FDialogueLine> DialogueLines;

	// 스테이지 클리어 개수에 따라 출력할 대사 묶음
	// 블루프린트에서 RequiredStage와 DialogueLines를 설정
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FStageDialogue> StageDialogues;

	// 일반 엔딩에 사용할 대사 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Ending")
	TArray<FDialogueLine> NormalEndingDialogues;

	// 진엔딩에서 사용할 대사 목록
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Ending")
	TArray<FDialogueLine> TrueEndingDialogues;
};
