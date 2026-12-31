// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/ProtoStoryTypes.h"
#include "ProtoStoryNPC.generated.h"

class UStaticMeshComponent;
class AProtoGameStateBase;

/**
 * 3D Interactive RPG Story NPC standing inside Belfort Dock Clamp-07.
 * Wave 1-2 Upgrade:
 * - Distinct silhouette-first body assemblies per character/species (slouched coated Vauban,
 *   208cm long-armed Belari Tar-Sem, crisp uniformed clipboard Marcel, pressure-suit Nul,
 *   robed halo-crowned Seraph-9, salvage-rig Kyle Ren) with grounded dark contact shadows.
 * - Live dialogue acting poses driven by current node Mood & speaking state (head tilt/bow,
 *   torso lean, arm gestures, upward glance when referencing overhead rigging/clamps).
 * Strictly obeys Proto_00 ADR: ZERO WidgetComponent.
 */
UCLASS()
class PROTOCOMBAT_API AProtoStoryNPC : public AActor
{
	GENERATED_BODY()

public:
	AProtoStoryNPC();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FName ResolveEntryNodeId(const AProtoGameStateBase* GameState) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	bool FindDialogueNode(FName NodeId, FProtoDialogueNode& OutNode) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FString GetContextualBark(const AProtoGameStateBase* GameState) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FString GetQuestMarkerSymbol(const AProtoGameStateBase* GameState) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	FLinearColor GetAccentColor() const;

	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void ConfigureForNpcProfile(FName InNpcId, EProtoNpcArchetype InArchetype);

	/** Drives live dialogue body language (head bow, aggressive lean, arm gesture, ceiling glance). */
	UFUNCTION(BlueprintCallable, Category = "Proto|Story")
	void SetDialogueActingState(bool bInDialogue, const FString& InMood, bool bInSpeaking);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName NpcId = FName(TEXT("VAUBAN"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	EProtoNpcArchetype Archetype = EProtoNpcArchetype::VaubanPartner;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString DisplayName = TEXT("에밀 보방");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FString RoleTag = TEXT("벨포르 기록국 수사 파트너");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	FName InterviewedFlag = FName(TEXT("Flag.Interviewed.Vauban"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float InteractionRadiusCm = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|Story")
	float BarkVisibleRadiusCm = 520.0f;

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

	// Articulated silhouette pivots & composite Real-Robot / Ligne Claire character meshes
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<USceneComponent> UpperBodyPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<USceneComponent> HeadPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ContactShadowMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> LegLeftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> LegRightMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> PelvisBeltMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> TorsoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> CoatOrPackMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ShoulderLeftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ShoulderRightMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ArmLeftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> ArmRightMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> PropAccessoryMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> VisorEmblemMesh;

	/** Optional Blender-sculpted hard-surface OVA mesh override (replaces primitive block parts when loaded). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|Visual")
	TObjectPtr<UStaticMeshComponent> CustomOVAMesh;

private:
	bool bUsingCustomOVAMesh = false;
	void ApplyArchetypeVisuals();
	void PopulateDefaultDialogueGraph();

	float AnimPhase = 0.0f;
	float BaseUpperBodyZ = 92.0f;
	float BaseUpperPitchDeg = 0.0f;
	float BaseUpperRollDeg = 0.0f;
	FRotator BaseArmRightRot = FRotator::ZeroRotator;
	FRotator BaseArmLeftRot = FRotator::ZeroRotator;

	bool bIsInDialogueActing = false;
	bool bIsCurrentlySpeaking = false;
	FString CurrentActingMood;
};
