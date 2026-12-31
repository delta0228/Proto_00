// Copyright Proto_00. All Rights Reserved.

#include "Story/ProtoStoryNPC.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ProtoGameStateBase.h"
#include "Materials/MaterialInterface.h"
#include "Story/ProtoStoryDataLoader.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FProtoDialogueChoice MakeChoice(
		const TCHAR* Tag,
		const TCHAR* Text,
		FName NextId,
		int32 ReqClue = -1,
		FName GrantFlag = NAME_None,
		bool bCritical = false,
		bool bTriggersBoss = false,
		FName ReqFlag = NAME_None)
	{
		FProtoDialogueChoice C;
		C.ChoiceTag = Tag;
		C.ChoiceText = Text;
		C.NextNodeId = NextId;
		C.RequiredClueIndex = ReqClue;
		C.RequiredStoryFlag = ReqFlag;
		C.GrantStoryFlag = GrantFlag;
		C.bIsCriticalBeat = bCritical;
		C.bTriggersBossConfrontation = bTriggersBoss;
		return C;
	}
}

AProtoStoryNPC::AProtoStoryNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	UpperBodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("UpperBodyPivot"));
	UpperBodyPivot->SetupAttachment(Root);
	UpperBodyPivot->SetRelativeLocation(FVector(0.0, 0.0, 92.0));

	HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
	HeadPivot->SetupAttachment(UpperBodyPivot);
	HeadPivot->SetRelativeLocation(FVector(2.0, 0.0, 68.0));

	auto MakePart = [this](const TCHAR* Name, USceneComponent* Parent) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Comp;
	};

	// Subtle dark contact grounding shadow disc beneath boots (NO glowing neon UFO discs!)
	ContactShadowMesh = MakePart(TEXT("ContactShadowMesh"), Root);
	ContactShadowMesh->SetCastShadow(false);
	ContactShadowMesh->SetRelativeLocation(FVector(0.0, 0.0, 1.5));
	ContactShadowMesh->SetRelativeScale3D(FVector(0.76, 0.76, 0.012));

	LegLeftMesh = MakePart(TEXT("LegLeftMesh"), Root);
	LegRightMesh = MakePart(TEXT("LegRightMesh"), Root);
	PelvisBeltMesh = MakePart(TEXT("PelvisBeltMesh"), Root);

	TorsoMesh = MakePart(TEXT("TorsoMesh"), UpperBodyPivot);
	CoatOrPackMesh = MakePart(TEXT("CoatOrPackMesh"), UpperBodyPivot);
	ShoulderLeftMesh = MakePart(TEXT("ShoulderLeftMesh"), UpperBodyPivot);
	ShoulderRightMesh = MakePart(TEXT("ShoulderRightMesh"), UpperBodyPivot);
	ArmLeftMesh = MakePart(TEXT("ArmLeftMesh"), UpperBodyPivot);
	ArmRightMesh = MakePart(TEXT("ArmRightMesh"), UpperBodyPivot);
	PropAccessoryMesh = MakePart(TEXT("PropAccessoryMesh"), UpperBodyPivot);

	HeadMesh = MakePart(TEXT("HeadMesh"), HeadPivot);
	VisorEmblemMesh = MakePart(TEXT("VisorEmblemMesh"), HeadPivot);
	VisorEmblemMesh->SetCastShadow(false);

	CustomOVAMesh = MakePart(TEXT("CustomOVAMesh"), Root);
	CustomOVAMesh->SetVisibility(false);
	CustomOVAMesh->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	if (CylFinder.Succeeded())
	{
		ContactShadowMesh->SetStaticMesh(CylFinder.Object);
	}
	if (CubeFinder.Succeeded())
	{
		LegLeftMesh->SetStaticMesh(CubeFinder.Object);
		LegRightMesh->SetStaticMesh(CubeFinder.Object);
		PelvisBeltMesh->SetStaticMesh(CubeFinder.Object);
		TorsoMesh->SetStaticMesh(CubeFinder.Object);
		CoatOrPackMesh->SetStaticMesh(CubeFinder.Object);
		ShoulderLeftMesh->SetStaticMesh(CubeFinder.Object);
		ShoulderRightMesh->SetStaticMesh(CubeFinder.Object);
		ArmLeftMesh->SetStaticMesh(CubeFinder.Object);
		ArmRightMesh->SetStaticMesh(CubeFinder.Object);
		PropAccessoryMesh->SetStaticMesh(CubeFinder.Object);
		VisorEmblemMesh->SetStaticMesh(CubeFinder.Object);
	}
	if (SphereFinder.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereFinder.Object);
	}
}

void AProtoStoryNPC::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
			{
				GS->InitializeMorgueMission(5);
			}
		}
	}

	ApplyArchetypeVisuals();
	DialogueNodes.Reset();
	PopulateDefaultDialogueGraph();
}

void AProtoStoryNPC::ConfigureForNpcProfile(FName InNpcId, EProtoNpcArchetype InArchetype)
{
	NpcId = InNpcId;
	Archetype = InArchetype;
	ApplyArchetypeVisuals();
	DialogueNodes.Reset();
	PopulateDefaultDialogueGraph();
}

void AProtoStoryNPC::SetDialogueActingState(bool bInDialogue, const FString& InMood, bool bInSpeaking)
{
	bIsInDialogueActing = bInDialogue;
	CurrentActingMood = InMood;
	bIsCurrentlySpeaking = bInSpeaking;
}

void AProtoStoryNPC::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AnimPhase += DeltaTime * (bIsCurrentlySpeaking ? 4.8f : 1.9f);
	const float BreathZ = FMath::Sin(AnimPhase) * (bIsCurrentlySpeaking ? 2.4f : 1.5f);

	if (bUsingCustomOVAMesh && CustomOVAMesh)
	{
		const float TalkPitch = (bIsInDialogueActing && bIsCurrentlySpeaking) ? (FMath::Sin(AnimPhase * 1.25f) * 2.2f) : 0.0f;
		const float IdleSway = FMath::Sin(AnimPhase * 0.45f) * 1.4f;
		CustomOVAMesh->SetRelativeLocation(FVector(0.0, 0.0, BreathZ * 0.35f));
		CustomOVAMesh->SetRelativeRotation(FRotator(TalkPitch, IdleSway, 0.0f));
		return;
	}

	// Compute live dialogue acting posture from Mood & Speaking state
	float TargetUpperPitch = BaseUpperPitchDeg;
	float TargetUpperRoll = BaseUpperRollDeg;
	float TargetHeadPitch = 0.0f;
	float TargetHeadYaw = FMath::Sin(AnimPhase * 0.45f) * 4.0f;
	FRotator TargetArmR = BaseArmRightRot;
	FRotator TargetArmL = BaseArmLeftRot;

	if (bIsInDialogueActing)
	{
		const float TalkNod = bIsCurrentlySpeaking ? (FMath::Sin(AnimPhase * 1.35f) * 5.5f) : 0.0f;
		const float GestureWave = bIsCurrentlySpeaking ? (FMath::Sin(AnimPhase * 1.15f) * 14.0f) : 0.0f;

		if (CurrentActingMood.Contains(TEXT("불안")) || CurrentActingMood.Contains(TEXT("동요")) || CurrentActingMood.Contains(TEXT("ANXIOUS")) || CurrentActingMood.Contains(TEXT("SHAKEN")))
		{
			// Bowed head, hunched defensive shoulders, nervous slight sway
			TargetUpperPitch = BaseUpperPitchDeg - 7.0f;
			TargetHeadPitch = -15.0f + TalkNod * 0.5f;
			TargetHeadYaw = FMath::Sin(AnimPhase * 0.9f) * 8.0f;
			TargetArmR = BaseArmRightRot + FRotator(18.0f, -12.0f, 0.0f);
			TargetArmL = BaseArmLeftRot + FRotator(18.0f, 12.0f, 0.0f);
		}
		else if (CurrentActingMood.Contains(TEXT("격앙")) || CurrentActingMood.Contains(TEXT("적대")) || CurrentActingMood.Contains(TEXT("긴장")) || CurrentActingMood.Contains(TEXT("HOSTILE")))
		{
			// Forward aggressive lean + pointing/emphatic right arm gesture
			TargetUpperPitch = BaseUpperPitchDeg + 6.5f;
			TargetHeadPitch = 4.0f + TalkNod;
			TargetArmR = BaseArmRightRot + FRotator(38.0f + GestureWave, 0.0f, 0.0f);
		}
		else if (CurrentActingMood.Contains(TEXT("감사")) || CurrentActingMood.Contains(TEXT("안도")) || CurrentActingMood.Contains(TEXT("경의")) || CurrentActingMood.Contains(TEXT("GRATEFUL")))
		{
			// Relaxed shoulders + respectful slow nod
			TargetUpperPitch = BaseUpperPitchDeg - 2.0f;
			TargetHeadPitch = -8.0f + FMath::Sin(AnimPhase * 0.8f) * 5.0f;
		}
		else if (CurrentActingMood.Contains(TEXT("통찰")) || CurrentActingMood.Contains(TEXT("연산")) || CurrentActingMood.Contains(TEXT("사색")))
		{
			// Glance upward toward ceiling rigging / overhead ducts when deducing!
			TargetHeadPitch = 16.0f + TalkNod * 0.4f;
			TargetHeadYaw = 10.0f;
		}
		else
		{
			// Calm conversational nod & subtle hand gesture
			TargetHeadPitch = TalkNod;
			TargetArmR = BaseArmRightRot + FRotator(GestureWave * 0.65f, 0.0f, 0.0f);
		}
	}

	if (UpperBodyPivot)
	{
		FVector Loc = UpperBodyPivot->GetRelativeLocation();
		Loc.Z = BaseUpperBodyZ + BreathZ;
		UpperBodyPivot->SetRelativeLocation(Loc);
		const FRotator DesiredUpper(TargetUpperPitch, 0.0f, TargetUpperRoll);
		UpperBodyPivot->SetRelativeRotation(FMath::RInterpTo(UpperBodyPivot->GetRelativeRotation(), DesiredUpper, DeltaTime, 5.5f));
	}
	if (HeadPivot)
	{
		const FRotator DesiredHead(TargetHeadPitch, TargetHeadYaw, 0.0f);
		HeadPivot->SetRelativeRotation(FMath::RInterpTo(HeadPivot->GetRelativeRotation(), DesiredHead, DeltaTime, 6.5f));
	}
	if (ArmRightMesh)
	{
		ArmRightMesh->SetRelativeRotation(FMath::RInterpTo(ArmRightMesh->GetRelativeRotation(), TargetArmR, DeltaTime, 6.0f));
	}
	if (ArmLeftMesh)
	{
		ArmLeftMesh->SetRelativeRotation(FMath::RInterpTo(ArmLeftMesh->GetRelativeRotation(), TargetArmL, DeltaTime, 6.0f));
	}

	// RPG NPC attention-turn toward nearby player within 560 cm
	if (UWorld* World = GetWorld())
	{
		const FVector MyLoc = GetActorLocation();
		for (TActorIterator<AProtoPlayerCharacter> It(World); It; ++It)
		{
			AProtoPlayerCharacter* Player = *It;
			if (!IsValid(Player) || Player->IsDead())
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(MyLoc, Player->GetActorLocation());
			if (DistSq <= FMath::Square(560.0f))
			{
				const FVector ToPlayer = (Player->GetActorLocation() - MyLoc).GetSafeNormal2D();
				if (!ToPlayer.IsNearlyZero())
				{
					const FRotator DesiredRot(0.0, ToPlayer.Rotation().Yaw, 0.0);
					SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaTime, 4.5f));
				}
				break;
			}
		}
	}
}

FLinearColor AProtoStoryNPC::GetAccentColor() const
{
	switch (Archetype)
	{
	case EProtoNpcArchetype::VaubanPartner:
		return FLinearColor(0.32f, 0.84f, 0.88f, 1.0f);
	case EProtoNpcArchetype::HumanOfficer:
		return FLinearColor(0.64f, 0.78f, 0.94f, 1.0f);
	case EProtoNpcArchetype::BelariWorker:
		return FLinearColor(0.94f, 0.72f, 0.24f, 1.0f);
	case EProtoNpcArchetype::OrpinEngineer:
		return FLinearColor(0.28f, 0.90f, 0.74f, 1.0f);
	case EProtoNpcArchetype::MachineMonk:
		return FLinearColor(0.96f, 0.82f, 0.34f, 1.0f);
	case EProtoNpcArchetype::KyleSuspect:
		return FLinearColor(0.94f, 0.28f, 0.24f, 1.0f);
	default:
		return FLinearColor(0.80f, 0.86f, 0.92f, 1.0f);
	}
}

void AProtoStoryNPC::ApplyArchetypeVisuals()
{
	UMaterialInterface* MatDark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_BulkheadDark.MI_OVA_BulkheadDark"));
	UMaterialInterface* MatBulk = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_Bulkhead.MI_OVA_Bulkhead"));
	UMaterialInterface* MatJoint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_JointDark.MI_OVA_JointDark"));
	UMaterialInterface* MatYellow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_ArmorYellow.MI_OVA_ArmorYellow"));
	UMaterialInterface* MatRed = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_ArmorRed.MI_OVA_ArmorRed"));
	UMaterialInterface* MatCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_BeamCyan.MI_OVA_BeamCyan"));
	UMaterialInterface* MatSensor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_SensorRed.MI_OVA_SensorRed"));
	UMaterialInterface* MatWhite = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_ArmorWhite.MI_OVA_ArmorWhite"));
	UMaterialInterface* MatOlive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/OVA/MI_OVA_DroneOlive.MI_OVA_DroneOlive"));

	// Grounded dark contact shadow (never glowing white!)
	if (ContactShadowMesh && MatJoint)
	{
		ContactShadowMesh->SetMaterial(0, MatJoint);
	}

	// Default 180cm articulated Real-Robot Investigator silhouette baseline
	BaseUpperBodyZ = 90.0f;
	BaseUpperPitchDeg = 0.0f;
	BaseUpperRollDeg = 0.0f;
	BaseArmLeftRot = FRotator(6.0f, 0.0f, 4.0f);
	BaseArmRightRot = FRotator(6.0f, 0.0f, -4.0f);

	if (LegLeftMesh)
	{
		LegLeftMesh->SetRelativeLocation(FVector(0.0, -13.0, 44.0));
		LegLeftMesh->SetRelativeScale3D(FVector(0.18, 0.17, 0.88));
	}
	if (LegRightMesh)
	{
		LegRightMesh->SetRelativeLocation(FVector(4.0, 13.0, 44.0));
		LegRightMesh->SetRelativeScale3D(FVector(0.18, 0.17, 0.88));
	}
	if (PelvisBeltMesh)
	{
		PelvisBeltMesh->SetRelativeLocation(FVector(0.0, 0.0, 88.0));
		PelvisBeltMesh->SetRelativeScale3D(FVector(0.28, 0.40, 0.16));
	}
	if (TorsoMesh)
	{
		TorsoMesh->SetRelativeLocation(FVector(0.0, 0.0, 32.0));
		TorsoMesh->SetRelativeScale3D(FVector(0.30, 0.44, 0.54));
	}
	if (CoatOrPackMesh)
	{
		CoatOrPackMesh->SetRelativeLocation(FVector(-16.0, 0.0, 26.0));
		CoatOrPackMesh->SetRelativeScale3D(FVector(0.16, 0.34, 0.44));
	}
	if (ShoulderLeftMesh)
	{
		ShoulderLeftMesh->SetRelativeLocation(FVector(0.0, -28.0, 52.0));
		ShoulderLeftMesh->SetRelativeScale3D(FVector(0.22, 0.18, 0.16));
	}
	if (ShoulderRightMesh)
	{
		ShoulderRightMesh->SetRelativeLocation(FVector(0.0, 28.0, 52.0));
		ShoulderRightMesh->SetRelativeScale3D(FVector(0.22, 0.18, 0.16));
	}
	if (ArmLeftMesh)
	{
		ArmLeftMesh->SetRelativeLocation(FVector(4.0, -30.0, 24.0));
		ArmLeftMesh->SetRelativeScale3D(FVector(0.13, 0.13, 0.56));
	}
	if (ArmRightMesh)
	{
		ArmRightMesh->SetRelativeLocation(FVector(4.0, 30.0, 24.0));
		ArmRightMesh->SetRelativeScale3D(FVector(0.13, 0.13, 0.56));
	}
	if (PropAccessoryMesh)
	{
		PropAccessoryMesh->SetRelativeLocation(FVector(22.0, 20.0, 14.0));
		PropAccessoryMesh->SetRelativeScale3D(FVector(0.18, 0.14, 0.04));
		PropAccessoryMesh->SetVisibility(true);
	}
	if (HeadPivot)
	{
		HeadPivot->SetRelativeLocation(FVector(2.0, 0.0, 68.0));
	}
	if (HeadMesh)
	{
		HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 6.0));
		HeadMesh->SetRelativeScale3D(FVector(0.24, 0.22, 0.27));
	}
	if (VisorEmblemMesh)
	{
		VisorEmblemMesh->SetRelativeLocation(FVector(12.0, 0.0, 8.0));
		VisorEmblemMesh->SetRelativeScale3D(FVector(0.06, 0.18, 0.06));
	}

	UMaterialInterface* LegMat = MatJoint;
	UMaterialInterface* TorsoMat = MatBulk;
	UMaterialInterface* CoatMat = MatDark;
	UMaterialInterface* ShoulderMat = MatDark;
	UMaterialInterface* PropMat = MatCyan;
	UMaterialInterface* HeadMat = MatWhite;
	UMaterialInterface* VisorMat = MatCyan;

	switch (Archetype)
	{
	case EProtoNpcArchetype::VaubanPartner:
		// Heavy slouched veteran investigator: asymmetrical drooped right shoulder, long armored trench coat, single sensor eye, datapad
		BaseUpperBodyZ = 87.0f;
		BaseUpperPitchDeg = -5.5f; // tired slight forward hunch
		BaseUpperRollDeg = 3.5f;   // asymmetrical heavy-coat tilt
		BaseArmRightRot = FRotator(34.0f, -15.0f, 0.0f); // holding forensic datapad forward
		if (CoatOrPackMesh)
		{
			// Long armored coat tail draping behind legs
			CoatOrPackMesh->SetRelativeLocation(FVector(-14.0, 0.0, -4.0));
			CoatOrPackMesh->SetRelativeScale3D(FVector(0.18, 0.48, 0.96));
		}
		if (ShoulderRightMesh)
		{
			// Visibly drooping right shoulder plate
			ShoulderRightMesh->SetRelativeLocation(FVector(2.0, 29.0, 46.0));
			ShoulderRightMesh->SetRelativeScale3D(FVector(0.26, 0.22, 0.20));
		}
		if (VisorEmblemMesh)
		{
			// Single glowing cybernetic sensor eye on right side of face!
			VisorEmblemMesh->SetRelativeLocation(FVector(12.5, 4.5, 8.5));
			VisorEmblemMesh->SetRelativeScale3D(FVector(0.05, 0.07, 0.06));
		}
		if (PropAccessoryMesh)
		{
			PropAccessoryMesh->SetRelativeLocation(FVector(22.0, 16.0, 20.0));
			PropAccessoryMesh->SetRelativeRotation(FRotator(24.0f, -18.0f, 0.0f));
			PropAccessoryMesh->SetRelativeScale3D(FVector(0.18, 0.22, 0.03));
		}
		TorsoMat = MatDark;
		CoatMat = MatOlive;
		ShoulderMat = MatBulk;
		HeadMat = MatBulk;
		VisorMat = MatCyan;
		PropMat = MatCyan;
		break;

	case EProtoNpcArchetype::BelariWorker:
		// Unmistakably tall (208 cm) slender Belari dockworker: elongated thin legs/arms, narrow crested head, utility tool belt
		BaseUpperBodyZ = 108.0f;
		BaseUpperPitchDeg = -4.0f;
		BaseArmLeftRot = FRotator(14.0f, 10.0f, 8.0f);
		BaseArmRightRot = FRotator(14.0f, -10.0f, -8.0f);
		if (LegLeftMesh)
		{
			LegLeftMesh->SetRelativeLocation(FVector(0.0, -11.0, 54.0));
			LegLeftMesh->SetRelativeScale3D(FVector(0.13, 0.13, 1.08));
		}
		if (LegRightMesh)
		{
			LegRightMesh->SetRelativeLocation(FVector(3.0, 11.0, 54.0));
			LegRightMesh->SetRelativeScale3D(FVector(0.13, 0.13, 1.08));
		}
		if (PelvisBeltMesh)
		{
			// Bright yellow Belari dockworker utility tool belt
			PelvisBeltMesh->SetRelativeLocation(FVector(0.0, 0.0, 106.0));
			PelvisBeltMesh->SetRelativeScale3D(FVector(0.24, 0.36, 0.16));
		}
		if (TorsoMesh)
		{
			TorsoMesh->SetRelativeLocation(FVector(0.0, 0.0, 36.0));
			TorsoMesh->SetRelativeScale3D(FVector(0.22, 0.34, 0.64));
		}
		if (ArmLeftMesh)
		{
			// Long double-jointed Belari arms hanging lower than human arms!
			ArmLeftMesh->SetRelativeLocation(FVector(6.0, -25.0, 16.0));
			ArmLeftMesh->SetRelativeScale3D(FVector(0.10, 0.10, 0.84));
		}
		if (ArmRightMesh)
		{
			ArmRightMesh->SetRelativeLocation(FVector(6.0, 25.0, 16.0));
			ArmRightMesh->SetRelativeScale3D(FVector(0.10, 0.10, 0.84));
		}
		if (HeadPivot)
		{
			HeadPivot->SetRelativeLocation(FVector(3.0, 0.0, 78.0));
		}
		if (HeadMesh)
		{
			HeadMesh->SetRelativeScale3D(FVector(0.20, 0.17, 0.34));
		}
		if (PropAccessoryMesh)
		{
			// Heavy cargo strap/wrench slung at hip
			PropAccessoryMesh->SetRelativeLocation(FVector(10.0, -22.0, -2.0));
			PropAccessoryMesh->SetRelativeScale3D(FVector(0.24, 0.08, 0.14));
		}
		TorsoMat = MatYellow;
		CoatMat = MatJoint;
		ShoulderMat = MatDark;
		HeadMat = MatYellow;
		VisorMat = MatYellow;
		PropMat = MatBulk;
		break;

	case EProtoNpcArchetype::HumanOfficer:
		// Ramrod-straight Imperial Dock Supervisor Marcel: crisp squared uniform shoulders, peaked cap, manifest clipboard
		BaseUpperBodyZ = 92.0f;
		BaseUpperPitchDeg = 2.0f; // chest-out authoritative stance
		BaseArmRightRot = FRotator(42.0f, -18.0f, 0.0f);
		if (ShoulderLeftMesh) ShoulderLeftMesh->SetRelativeScale3D(FVector(0.24, 0.22, 0.14));
		if (ShoulderRightMesh) ShoulderRightMesh->SetRelativeScale3D(FVector(0.24, 0.22, 0.14));
		if (PropAccessoryMesh)
		{
			// Glowing dock manifest clipboard held at chest height
			PropAccessoryMesh->SetRelativeLocation(FVector(24.0, 16.0, 26.0));
			PropAccessoryMesh->SetRelativeRotation(FRotator(32.0f, -20.0f, 0.0f));
			PropAccessoryMesh->SetRelativeScale3D(FVector(0.20, 0.24, 0.03));
		}
		TorsoMat = MatBulk;
		CoatMat = MatDark;
		ShoulderMat = MatWhite;
		HeadMat = MatWhite;
		VisorMat = MatCyan;
		PropMat = MatWhite;
		break;

	case EProtoNpcArchetype::OrpinEngineer:
		// Compact wide-shouldered acoustic hull-suit engineer Nul: heavy dorsal pressure tanks & wide cyan helm
		BaseUpperBodyZ = 82.0f;
		if (LegLeftMesh) LegLeftMesh->SetRelativeScale3D(FVector(0.22, 0.21, 0.78));
		if (LegRightMesh) LegRightMesh->SetRelativeScale3D(FVector(0.22, 0.21, 0.78));
		if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.40, 0.56, 0.52));
		if (CoatOrPackMesh)
		{
			// Bulky dorsal acoustic pressure canister pack
			CoatOrPackMesh->SetRelativeLocation(FVector(-24.0, 0.0, 32.0));
			CoatOrPackMesh->SetRelativeScale3D(FVector(0.26, 0.44, 0.54));
		}
		if (HeadPivot) HeadPivot->SetRelativeLocation(FVector(2.0, 0.0, 62.0));
		if (HeadMesh) HeadMesh->SetRelativeScale3D(FVector(0.32, 0.32, 0.28));
		if (VisorEmblemMesh) VisorEmblemMesh->SetRelativeScale3D(FVector(0.08, 0.26, 0.09));
		if (PropAccessoryMesh) PropAccessoryMesh->SetVisibility(false);
		TorsoMat = MatDark;
		CoatMat = MatBulk;
		ShoulderMat = MatCyan;
		HeadMat = MatDark;
		VisorMat = MatCyan;
		break;

	case EProtoNpcArchetype::MachineMonk:
		// Tall robed cybernetic auditor Seraph-9: stepped dark metallic mantle, golden shoulder yoke, halo crest
		BaseUpperBodyZ = 96.0f;
		if (CoatOrPackMesh)
		{
			// Tall vertical dorsal sensor halo/crest behind cowl
			CoatOrPackMesh->SetRelativeLocation(FVector(-14.0, 0.0, 64.0));
			CoatOrPackMesh->SetRelativeScale3D(FVector(0.06, 0.52, 0.48));
		}
		if (PropAccessoryMesh)
		{
			// Robed lower tabard skirt
			PropAccessoryMesh->SetRelativeLocation(FVector(6.0, 0.0, -24.0));
			PropAccessoryMesh->SetRelativeScale3D(FVector(0.22, 0.38, 0.72));
		}
		if (HeadPivot) HeadPivot->SetRelativeLocation(FVector(2.0, 0.0, 72.0));
		TorsoMat = MatJoint;
		CoatMat = MatYellow;
		ShoulderMat = MatYellow;
		HeadMat = MatDark;
		VisorMat = MatYellow;
		PropMat = MatDark;
		break;

	case EProtoNpcArchetype::KyleSuspect:
		// Broad-shouldered crimson salvage exosuit pilot Kyle Ren: heavy collar, salvage rig harness, red visor, wrench
		BaseUpperBodyZ = 93.0f;
		BaseUpperPitchDeg = 3.0f;
		BaseArmRightRot = FRotator(22.0f, 0.0f, -8.0f);
		if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.36, 0.52, 0.58));
		if (ShoulderLeftMesh) ShoulderLeftMesh->SetRelativeScale3D(FVector(0.28, 0.24, 0.22));
		if (ShoulderRightMesh) ShoulderRightMesh->SetRelativeScale3D(FVector(0.28, 0.24, 0.22));
		if (PropAccessoryMesh)
		{
			// Heavy salvage wrench held in right hand
			PropAccessoryMesh->SetRelativeLocation(FVector(22.0, 32.0, 6.0));
			PropAccessoryMesh->SetRelativeScale3D(FVector(0.36, 0.06, 0.08));
		}
		TorsoMat = MatRed;
		CoatMat = MatJoint;
		ShoulderMat = MatRed;
		HeadMat = MatDark;
		VisorMat = MatSensor;
		PropMat = MatBulk;
		break;
	}

	if (LegLeftMesh && LegMat) LegLeftMesh->SetMaterial(0, LegMat);
	if (LegRightMesh && LegMat) LegRightMesh->SetMaterial(0, LegMat);
	if (PelvisBeltMesh) PelvisBeltMesh->SetMaterial(0, (Archetype == EProtoNpcArchetype::BelariWorker && MatYellow) ? MatYellow : MatDark);
	if (TorsoMesh && TorsoMat) TorsoMesh->SetMaterial(0, TorsoMat);
	if (CoatOrPackMesh && CoatMat) CoatOrPackMesh->SetMaterial(0, CoatMat);
	if (ShoulderLeftMesh && ShoulderMat) ShoulderLeftMesh->SetMaterial(0, ShoulderMat);
	if (ShoulderRightMesh && ShoulderMat) ShoulderRightMesh->SetMaterial(0, ShoulderMat);
	if (ArmLeftMesh && TorsoMat) ArmLeftMesh->SetMaterial(0, TorsoMat);
	if (ArmRightMesh && TorsoMat) ArmRightMesh->SetMaterial(0, TorsoMat);
	if (PropAccessoryMesh && PropMat) PropAccessoryMesh->SetMaterial(0, PropMat);
	if (HeadMesh && HeadMat) HeadMesh->SetMaterial(0, HeadMat);
	if (VisorEmblemMesh && VisorMat) VisorEmblemMesh->SetMaterial(0, VisorMat);

	if (UpperBodyPivot)
	{
		UpperBodyPivot->SetRelativeLocation(FVector(0.0, 0.0, BaseUpperBodyZ));
		UpperBodyPivot->SetRelativeRotation(FRotator(BaseUpperPitchDeg, 0.0f, BaseUpperRollDeg));
	}
	if (ArmLeftMesh) ArmLeftMesh->SetRelativeRotation(BaseArmLeftRot);
	if (ArmRightMesh) ArmRightMesh->SetRelativeRotation(BaseArmRightRot);

	// Swap primitive blocks for Blender-sculpted hard-surface OVA mesh when available!
	bUsingCustomOVAMesh = false;
	if (CustomOVAMesh)
	{
		FString MeshAssetPath;
		if (NpcId == FName(TEXT("VAUBAN")))
		{
			MeshAssetPath = TEXT("/Game/Meshes/Characters/SM_OVA_Vauban_Veteran.SM_OVA_Vauban_Veteran");
		}
		if (!MeshAssetPath.IsEmpty())
		{
			if (UStaticMesh* OVAMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *MeshAssetPath)))
			{
				CustomOVAMesh->SetStaticMesh(OVAMesh);
				CustomOVAMesh->SetRelativeLocation(FVector::ZeroVector);
				CustomOVAMesh->SetRelativeRotation(FRotator::ZeroRotator);
				CustomOVAMesh->SetRelativeScale3D(FVector::OneVector);
				CustomOVAMesh->SetVisibility(true);
				CustomOVAMesh->SetHiddenInGame(false);
				bUsingCustomOVAMesh = true;

				UStaticMeshComponent* OldParts[] = {
					LegLeftMesh, LegRightMesh, PelvisBeltMesh, TorsoMesh, CoatOrPackMesh,
					ShoulderLeftMesh, ShoulderRightMesh, ArmLeftMesh, ArmRightMesh,
					PropAccessoryMesh, HeadMesh, VisorEmblemMesh
				};
				for (UStaticMeshComponent* Part : OldParts)
				{
					if (Part)
					{
						Part->SetVisibility(false);
						Part->SetHiddenInGame(true);
					}
				}
			}
		}
		if (!bUsingCustomOVAMesh)
		{
			CustomOVAMesh->SetVisibility(false);
			CustomOVAMesh->SetHiddenInGame(true);
		}
	}
}

FName AProtoStoryNPC::ResolveEntryNodeId(const AProtoGameStateBase* GameState) const
{
	if (NpcId == FName(TEXT("VAUBAN")))
	{
		if (GameState && GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::MissionCleared)
		{
			return FName(TEXT("VAUBAN_EPILOGUE_1"));
		}
		if (GameState && GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
		{
			return FName(TEXT("VAUBAN_READY_CONFRONT"));
		}
		return FName(TEXT("VAUBAN_INTRO_1"));
	}

	if (NpcId == FName(TEXT("KYLE")))
	{
		if (GameState && GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
		{
			return FName(TEXT("KYLE_CONFRONT_1"));
		}
		if (GameState && GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::BossConfrontation)
		{
			return FName(TEXT("KYLE_COMBAT_TAUNT"));
		}
		return FName(TEXT("KYLE_ALIBI_1"));
	}

	if (DialogueNodes.Num() > 0)
	{
		return DialogueNodes[0].NodeId;
	}
	return NAME_None;
}

bool AProtoStoryNPC::FindDialogueNode(FName NodeId, FProtoDialogueNode& OutNode) const
{
	for (const FProtoDialogueNode& Node : DialogueNodes)
	{
		if (Node.NodeId == NodeId)
		{
			OutNode = Node;
			return true;
		}
	}
	return false;
}

FString AProtoStoryNPC::GetContextualBark(const AProtoGameStateBase* GameState) const
{
	if (NpcId == FName(TEXT("KYLE")) && GameState)
	{
		if (GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
		{
			return !ConfrontBarkText.IsEmpty()
				? ConfrontBarkText
				: TEXT("「벌써 돌아왔나, 조사관? 이 덱 위에서 함부로 손가락질하면 감당 못 할 텐데.」");
		}
		if (GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::BossConfrontation)
		{
			return TEXT("「도킹 레일에서 물러나!」");
		}
	}
	if (NpcId == FName(TEXT("VAUBAN")) && GameState)
	{
		if (GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::MissionCleared)
		{
			return !EpilogueBarkText.IsEmpty()
				? EpilogueBarkText
				: TEXT("「모든 게 끝났어. 내게 말을 걸어 클램프-07 사건 기록을 봉인하자.」");
		}
		if (GameState->GetMorgueMissionPhase() == EProtoMorgueMissionPhase::DeductionConfrontation)
		{
			return !ConfrontBarkText.IsEmpty()
				? ConfrontBarkText
				: TEXT("「다섯 조각이 다 모였어. 카일 렌 앞에 서서 [E]로 알리바이를 무너뜨려.」");
		}
	}
	if (GameState && !InterviewedFlag.IsNone() && GameState->HasStoryFlag(InterviewedFlag) && !PostInterviewBarkText.IsEmpty())
	{
		return PostInterviewBarkText;
	}
	return AmbientBarkText;
}

FString AProtoStoryNPC::GetQuestMarkerSymbol(const AProtoGameStateBase* GameState) const
{
	if (!GameState)
	{
		return TEXT("!");
	}

	const EProtoMorgueMissionPhase Phase = GameState->GetMorgueMissionPhase();
	if (NpcId == FName(TEXT("KYLE")) && Phase == EProtoMorgueMissionPhase::DeductionConfrontation)
	{
		return TEXT("!!");
	}
	if (NpcId == FName(TEXT("VAUBAN")) && Phase == EProtoMorgueMissionPhase::MissionCleared)
	{
		return TEXT("★");
	}
	if (Phase == EProtoMorgueMissionPhase::BossConfrontation)
	{
		return TEXT("");
	}
	if (!InterviewedFlag.IsNone() && !GameState->HasStoryFlag(InterviewedFlag))
	{
		return TEXT("!");
	}
	return TEXT("");
}

void AProtoStoryNPC::PopulateDefaultDialogueGraph()
{
	const FLinearColor Accent = GetAccentColor();

	FProtoNpcStoryProfile JsonProfile;
	if (FProtoStoryDataLoader::LoadNpcProfileFromJson(NpcId, Accent, JsonProfile))
	{
		DisplayName = JsonProfile.DisplayName;
		RoleTag = JsonProfile.RoleTag;
		InterviewedFlag = JsonProfile.InterviewedFlag;
		AmbientBarkText = JsonProfile.AmbientBark;
		PostInterviewBarkText = JsonProfile.PostInterviewBark;
		ConfrontBarkText = JsonProfile.ConfrontBark;
		EpilogueBarkText = JsonProfile.EpilogueBark;
		DialogueNodes = MoveTemp(JsonProfile.Nodes);
		return;
	}

	// Minimal fallback for headless tests when JSON is unavailable
	FProtoDialogueNode Fallback;
	Fallback.NodeId = (NpcId == FName(TEXT("MARCEL"))) ? FName(TEXT("MARCEL_1")) : FName(TEXT("DEFAULT_1"));
	Fallback.SpeakerName = DisplayName;
	Fallback.SpeakerRole = RoleTag;
	Fallback.AccentColor = Accent;
	Fallback.LineText = TEXT("현장 진술을 확인하십시오.");
	DialogueNodes.Add(Fallback);
}
