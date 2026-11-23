#pragma once

#include "CoreMinimal.h"
#include "NPCDialogueTypes.generated.h"

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	NotStarted,
	InProgress,
	Completed,
	ReadyToTurnIn
};

// 대사 한 줄에 필요한 정보를 저장하는 구조체
USTRUCT(BlueprintType)
struct FDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText DialogueText;
};

// 스테이지 클리어 상태에 따라 출력할 대사들을 저장하는 구조체
USTRUCT(BlueprintType)
struct FStageDialogue
{
	GENERATED_BODY()

	// 해당 대화가 출력될 스테이지 진행 단계
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|stage")
	int32 RequiredStage = 0;

	// 해당 단계에서 처음 출력할 메인 대화
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|stage")
	TArray<FDialogueLine> DialogueLines;

	// 메인 대화를 완료한 후 다시 말을 걸었을 때 출력할 대화
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|stage")
	TArray<FDialogueLine> RepeatDialogueLines;
};