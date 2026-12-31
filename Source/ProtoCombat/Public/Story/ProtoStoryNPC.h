// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/ProtoStoryTypes.h"
#include "ProtoStoryNPC.generated.h"

class UStaticMeshComponent;
class AProtoGameStateBase;

/**
 * 3D Interactive RPG Story NPC standing inside the UE 5.9 world (Belfort Dock Clamp-07).
 * Features 80s-90s Military Mecha OVA stylized silhouette (species-differentiated),
 * proximity attention-turn + breathing animation, overhead RPG speech barks,
 * and full branching dialogue graphs with clue-gated Evidence Presentation.
 * Strictly obeys Proto_00 ADR: ZERO WidgetComponent (AProtoHUD projects markers & barks).
 */
UCLASS()
class PROTOCOMBAT_API AProtoStoryNPC : public AActor
{
	GENERATED_BODY()

public:
	AProtoStoryNPC();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Resolves the appropriate entry node for the current mission phase & story flags. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FName ResolveEntryNodeId(const AProtoGameStateBase* GameState) const;

	/** Looks up a dialogue node by ID from this NPC's dialogue graph. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	bool FindDialogueNode(FName NodeId, FProtoDialogueNode& OutNode) const;

	/** Returns the contextual overhead RPG bark text (changes after interview / clue breakthroughs). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FString GetContextualBark(const AProtoGameStateBase* GameState) const;

	/** Returns quest marker symbol ("!", "?", "*", or "") based on mission phase and flags. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FString GetQuestMarkerSymbol(const AProtoGameStateBase* GameState) const;

	/** Returns the OVA accent color for this NPC's nameplate and portrait emblem. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FLinearColor GetAccentColor() const;

	/** Rebuilds 3D OVA silhouette styling and default branching dialogue graph for NpcId/Archetype. */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void ConfigureForNpcProfile(FName InNpcId, EProtoNpcArchetype InArchetype);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName NpcId = FName(TEXT("VAUBAN"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	EProtoNpcArchetype Archetype = EProtoNpcArchetype::VaubanPartner;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString DisplayName = TEXT("EMILE VAUBAN");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString RoleTag = TEXT("INVESTIGATOR PARTNER");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName InterviewedFlag = FName(TEXT("Flag.Interviewed.Vauban"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float InteractionRadiusCm = 330.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float BarkVisibleRadiusCm = 920.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString AmbientBarkText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString PostInterviewBarkText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString ConfrontBarkText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString EpilogueBarkText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	TArray<FProtoDialogueNode> DialogueNodes;

	/** Stylized 80s-90s SF OVA 3D composite parts (no skeletal asset required for greybox/OVA MVP). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> LegsMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> TorsoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ShoulderAccentMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> VisorEmblemMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> BaseRingMesh;

private:
	void ApplyArchetypeVisuals();
	void PopulateDefaultDialogueGraph();

	float AnimPhase = 0.0f;
	float BaseTorsoZ = 108.0f;
	float BaseHeadZ = 160.0f;
};
