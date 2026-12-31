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

	auto MakePart = [this, Root](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Root);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Comp;
	};

	BaseRingMesh = MakePart(TEXT("BaseRingMesh"));
	BaseRingMesh->SetCastShadow(false);
	BaseRingMesh->SetRelativeLocation(FVector(0.0, 0.0, 3.0));
	BaseRingMesh->SetRelativeScale3D(FVector(0.88, 0.88, 0.04));

	LegsMesh = MakePart(TEXT("LegsMesh"));
	LegsMesh->SetRelativeLocation(FVector(0.0, 0.0, 44.0));
	LegsMesh->SetRelativeScale3D(FVector(0.32, 0.42, 0.86));

	TorsoMesh = MakePart(TEXT("TorsoMesh"));
	TorsoMesh->SetRelativeLocation(FVector(0.0, 0.0, 110.0));
	TorsoMesh->SetRelativeScale3D(FVector(0.38, 0.56, 0.64));

	ShoulderAccentMesh = MakePart(TEXT("ShoulderAccentMesh"));
	ShoulderAccentMesh->SetRelativeLocation(FVector(0.0, 0.0, 134.0));
	ShoulderAccentMesh->SetRelativeScale3D(FVector(0.34, 0.78, 0.16));

	HeadMesh = MakePart(TEXT("HeadMesh"));
	HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 162.0));
	HeadMesh->SetRelativeScale3D(FVector(0.28, 0.28, 0.28));

	VisorEmblemMesh = MakePart(TEXT("VisorEmblemMesh"));
	VisorEmblemMesh->SetCastShadow(false);
	VisorEmblemMesh->SetRelativeLocation(FVector(14.0, 0.0, 164.0));
	VisorEmblemMesh->SetRelativeScale3D(FVector(0.08, 0.24, 0.09));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	if (CylFinder.Succeeded())
	{
		BaseRingMesh->SetStaticMesh(CylFinder.Object);
	}
	if (CubeFinder.Succeeded())
	{
		LegsMesh->SetStaticMesh(CubeFinder.Object);
		TorsoMesh->SetStaticMesh(CubeFinder.Object);
		ShoulderAccentMesh->SetStaticMesh(CubeFinder.Object);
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
	// Always refresh from external JSON SSoT (data/story/morgue_dock07_dialogue.json) on BeginPlay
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

void AProtoStoryNPC::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AnimPhase += DeltaTime * 2.1f;
	const float BreathOffset = FMath::Sin(AnimPhase) * 2.0f;
	if (TorsoMesh)
	{
		FVector Loc = TorsoMesh->GetRelativeLocation();
		Loc.Z = BaseTorsoZ + BreathOffset;
		TorsoMesh->SetRelativeLocation(Loc);
	}
	if (HeadMesh)
	{
		FVector Loc = HeadMesh->GetRelativeLocation();
		Loc.Z = BaseHeadZ + BreathOffset * 1.15f;
		HeadMesh->SetRelativeLocation(Loc);
	}
	if (VisorEmblemMesh)
	{
		FVector Loc = VisorEmblemMesh->GetRelativeLocation();
		Loc.Z = BaseHeadZ + 2.0f + BreathOffset * 1.15f;
		VisorEmblemMesh->SetRelativeLocation(Loc);
	}

	// RPG NPC attention-turn: smoothly orient toward nearby player within 560 cm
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
		return FLinearColor(0.32f, 0.84f, 0.98f, 1.0f);
	case EProtoNpcArchetype::HumanOfficer:
		return FLinearColor(0.62f, 0.76f, 0.94f, 1.0f);
	case EProtoNpcArchetype::BelariWorker:
		return FLinearColor(0.96f, 0.72f, 0.28f, 1.0f);
	case EProtoNpcArchetype::OrpinEngineer:
		return FLinearColor(0.28f, 0.92f, 0.74f, 1.0f);
	case EProtoNpcArchetype::MachineMonk:
		return FLinearColor(0.98f, 0.84f, 0.36f, 1.0f);
	case EProtoNpcArchetype::KyleSuspect:
		return FLinearColor(0.96f, 0.28f, 0.26f, 1.0f);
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

	// Default 180 cm 8.5-head OVA human proportions
	BaseTorsoZ = 110.0f;
	BaseHeadZ = 162.0f;
	if (LegsMesh) LegsMesh->SetRelativeScale3D(FVector(0.30, 0.40, 0.86));
	if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.36, 0.54, 0.62));
	if (ShoulderAccentMesh) ShoulderAccentMesh->SetRelativeScale3D(FVector(0.34, 0.74, 0.14));
	if (HeadMesh) HeadMesh->SetRelativeScale3D(FVector(0.27, 0.27, 0.27));

	UMaterialInterface* TorsoMat = MatBulk;
	UMaterialInterface* AccentMat = MatCyan;
	UMaterialInterface* VisorMat = MatCyan;

	switch (Archetype)
	{
	case EProtoNpcArchetype::VaubanPartner:
		TorsoMat = MatDark;
		AccentMat = MatCyan;
		VisorMat = MatCyan;
		break;
	case EProtoNpcArchetype::HumanOfficer:
		TorsoMat = MatBulk;
		AccentMat = MatDark;
		VisorMat = MatCyan;
		break;
	case EProtoNpcArchetype::BelariWorker:
		// Taller slender Belari silhouette (205 cm with broad multi-joint shoulder rig)
		BaseTorsoZ = 124.0f;
		BaseHeadZ = 184.0f;
		if (LegsMesh) LegsMesh->SetRelativeScale3D(FVector(0.24, 0.34, 1.04));
		if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.28, 0.44, 0.70));
		if (ShoulderAccentMesh) ShoulderAccentMesh->SetRelativeScale3D(FVector(0.26, 0.86, 0.12));
		if (HeadMesh) HeadMesh->SetRelativeScale3D(FVector(0.24, 0.22, 0.32));
		TorsoMat = MatYellow;
		AccentMat = MatJoint;
		VisorMat = MatYellow;
		break;
	case EProtoNpcArchetype::OrpinEngineer:
		// Compact heavy bio-suit acoustic technician
		BaseTorsoZ = 100.0f;
		BaseHeadZ = 148.0f;
		if (LegsMesh) LegsMesh->SetRelativeScale3D(FVector(0.34, 0.46, 0.74));
		if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.46, 0.62, 0.58));
		TorsoMat = MatDark;
		AccentMat = MatCyan;
		VisorMat = MatCyan;
		break;
	case EProtoNpcArchetype::MachineMonk:
		// Tall robed cybernetic auditor with golden sensor crest
		BaseTorsoZ = 114.0f;
		BaseHeadZ = 170.0f;
		if (LegsMesh) LegsMesh->SetRelativeScale3D(FVector(0.36, 0.48, 0.90));
		if (ShoulderAccentMesh) ShoulderAccentMesh->SetRelativeScale3D(FVector(0.36, 0.82, 0.18));
		TorsoMat = MatJoint;
		AccentMat = MatYellow;
		VisorMat = MatYellow;
		break;
	case EProtoNpcArchetype::KyleSuspect:
		// Broad-shouldered crimson salvage pilot standing near his parked exoskeleton
		BaseTorsoZ = 112.0f;
		BaseHeadZ = 166.0f;
		if (TorsoMesh) TorsoMesh->SetRelativeScale3D(FVector(0.42, 0.62, 0.66));
		if (ShoulderAccentMesh) ShoulderAccentMesh->SetRelativeScale3D(FVector(0.40, 0.86, 0.20));
		TorsoMat = MatRed;
		AccentMat = MatJoint;
		VisorMat = MatSensor;
		break;
	}

	if (LegsMesh && MatJoint) LegsMesh->SetMaterial(0, MatJoint);
	if (TorsoMesh && TorsoMat) TorsoMesh->SetMaterial(0, TorsoMat);
	if (ShoulderAccentMesh && AccentMat) ShoulderAccentMesh->SetMaterial(0, AccentMat);
	if (HeadMesh && MatBulk) HeadMesh->SetMaterial(0, MatBulk);
	if (VisorEmblemMesh && VisorMat) VisorEmblemMesh->SetMaterial(0, VisorMat);
	if (BaseRingMesh && VisorMat) BaseRingMesh->SetMaterial(0, VisorMat);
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
	return TEXT("?");
}

void AProtoStoryNPC::PopulateDefaultDialogueGraph()
{
	const FLinearColor Accent = GetAccentColor();

	// 1. Primary SSoT: Load Korean RPG dialogue graph from data/story/morgue_dock07_dialogue.json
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

	// 2. Fallback defaults (used only if JSON is unavailable in isolated unit tests)

	if (NpcId == FName(TEXT("VAUBAN")))
	{
		DisplayName = TEXT("EMILE VAUBAN");
		RoleTag = TEXT("INVESTIGATOR PARTNER");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.Vauban"));
		AmbientBarkText = TEXT("\"Clamp-07 is sealed tight. Let's review the Night Swallow file before you sweep.\"");
		PostInterviewBarkText = TEXT("\"Check every yellow evidence beacon and press all four species witnesses.\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_INTRO_1"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("FOCUSED");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Vauban adjusts his datapad under the sodium hangar lamps, watching the sealed Night Swallow hull.*");
			N.LineText = TEXT("02:17, Belfort Dock Clamp-07. Celeste and Ines Morgue were found dead inside a double-locked shuttle. Every witness swears they heard a different language from inside. How do you want to run this floor?");
			N.CameraZoomArmCm = 880.0f;
			N.CameraPitchDeg = -24.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[LOGIC]"), TEXT("Trust mass logs and forensics first. Witnesses distort under fear."), FName(TEXT("VAUBAN_STANCE_LOGIC")), -1, FName(TEXT("Flag.Stance.Logic"))));
			N.Choices.Add(MakeChoice(TEXT("[EMPATHY]"), TEXT("Talk to the Belari and alien workers first—someone is being framed."), FName(TEXT("VAUBAN_STANCE_EMPATHY")), -1, FName(TEXT("Flag.Stance.Empathy"))));
			N.Choices.Add(MakeChoice(TEXT("[BRIEFING]"), TEXT("Give me the rundown on the four witnesses and the salvage pilot Kyle Ren."), FName(TEXT("VAUBAN_BRIEFING"))));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_STANCE_LOGIC"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("APPROVING");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Vauban taps the steel clamp bolt with a gloved knuckle.*");
			N.LineText = TEXT("Sharp call. People lie to protect their berths, but mass sensors and hydraulic seals stay honest. Sweep the five yellow evidence beacons [E], then confront the witnesses with hard proof.");
			N.CameraZoomArmCm = 840.0f;
			N.CameraPitchDeg = -22.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_STANCE_EMPATHY"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("THOUGHTFUL");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Vauban glances toward the trembling Belari dockhand near the north bulkhead.*");
			N.LineText = TEXT("Good. The tabloids already want Tar-Sem's head because of his Belari vocal cords. Hear all four witnesses out—and bring them physical clues from the hangar to break their silence.");
			N.CameraZoomArmCm = 840.0f;
			N.CameraPitchDeg = -22.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_BRIEFING"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("ANALYTICAL");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*A tactical roster flashes across Vauban's wrist display.*");
			N.LineText = TEXT("Four witnesses on deck: Supervisor Marcel (Human), Tar-Sem (Belari), Nul (Orpin), and Auditor Seraph-9 (Machine-Monk). Plus salvage pilot Kyle Ren near the red Mecha Warden frame. Watch him closely.");
			N.CameraZoomArmCm = 900.0f;
			N.CameraPitchDeg = -25.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_READY_CONFRONT"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("TENSE");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Vauban lowers his voice as the red Mecha Warden reactor hums across the bay.*");
			N.LineText = TEXT("All five clues are locked into our dossier—including the -84 kg drop and the 45cm waste hatch. Walk straight up to Kyle Ren and press [E] to corner him. Be ready if he jumps into that exoskeleton.");
			N.CameraZoomArmCm = 820.0f;
			N.CameraPitchDeg = -22.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_EPILOGUE_1"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("QUIET");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = FLinearColor(0.38f, 0.94f, 0.68f, 1.0f);
			N.StageDirection = TEXT("*Smoke drifts from the neutralized Mecha Warden. On the terminal, Celeste's final lullaby waveform fades to a steady line.*");
			N.LineText = TEXT("Kyle Ren is in custody. Tar-Sem's arrest warrant is voided, and the half-coordinate crystal is safe from salvage syndicates. One last entry for the Belfort Archive—how do you want to sign off the Morgue Route case?");
			N.CameraZoomArmCm = 800.0f;
			N.CameraPitchDeg = -20.0f;
			N.GrantStoryFlagOnEnter = FName(TEXT("Flag.Epilogue.Played"));
			N.Choices.Add(MakeChoice(TEXT("[RECORD]"), TEXT("\"Do not open the door. Let silence pass first.\" — Preserve Celeste's warning verbatim."), FName(TEXT("VAUBAN_EPILOGUE_2")), -1, FName(TEXT("Flag.Ending.PreserveWarning"))));
			N.Choices.Add(MakeChoice(TEXT("[JUSTICE]"), TEXT("File a full condemnation of Belfort's anti-Belari scapegoating alongside the forensics."), FName(TEXT("VAUBAN_EPILOGUE_2")), -1, FName(TEXT("Flag.Ending.ClearBelari"))));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("VAUBAN_EPILOGUE_2"));
			N.SpeakerName = TEXT("EMILE VAUBAN");
			N.SpeakerRole = TEXT("PARTNER // BELFORT ARCHIVE INVESTIGATOR");
			N.SpeakerMood = TEXT("RESPECTFUL");
			N.PortraitCode = TEXT("VAUBAN");
			N.AccentColor = FLinearColor(0.38f, 0.94f, 0.68f, 1.0f);
			N.StageDirection = TEXT("*Vauban seals the amber data cartridge and slips it into his coat. Clamp-07 finally falls quiet.*");
			N.LineText = TEXT("Logged and encrypted. Even in the coldest dock on the rim, the truth held its weight to the exact kilogram. Good work tonight, partner.");
			N.CameraZoomArmCm = 940.0f;
			N.CameraPitchDeg = -26.0f;
			DialogueNodes.Add(N);
		}
	}
	else if (NpcId == FName(TEXT("MARCEL")))
	{
		DisplayName = TEXT("MARCEL");
		RoleTag = TEXT("HUMAN DOCK SUPERVISOR");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.Marcel"));
		AmbientBarkText = TEXT("\"I heard Imperial Common shouting at 02:17—check that Belari worker over there!\"");
		PostInterviewBarkText = TEXT("\"Look, I just want Clamp-07 reopened before the harbor board docks my pay.\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("MARCEL_1"));
			N.SpeakerName = TEXT("MARCEL");
			N.SpeakerRole = TEXT("WITNESS 1/4 // HUMAN DOCK SUPERVISOR");
			N.SpeakerMood = TEXT("AGITATED");
			N.PortraitCode = TEXT("MARCEL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Marcel wipes grease from his clipboard, jerking his thumb toward the locked shuttle airlock.*");
			N.LineText = TEXT("02:17 sharp! Clear Imperial Common right through the intercom: 'Stay back! Do not open the hatch!' Everybody knows Belari mimics can fake human pitch—lock up Tar-Sem and let my shift resume!");
			N.CameraZoomArmCm = 860.0f;
			N.CameraPitchDeg = -23.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[PRESS]"), TEXT("Did anyone pass the main airlock after 02:17?"), FName(TEXT("MARCEL_PRESS"))));
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-04]"), TEXT("Present Emergency Translator Log — Celeste broadcast to all 4 species at once!"), FName(TEXT("MARCEL_REBUTTAL")), 3, FName(TEXT("Flag.Rebutted.Marcel")), true));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Stay at your post. I'll return when I have the logs."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("MARCEL_PRESS"));
			N.SpeakerName = TEXT("MARCEL");
			N.SpeakerRole = TEXT("WITNESS 1/4 // HUMAN DOCK SUPERVISOR");
			N.SpeakerMood = TEXT("DEFENSIVE");
			N.PortraitCode = TEXT("MARCEL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Marcel frowns and flips two pages back on his docking manifest.*");
			N.LineText = TEXT("Nobody touched the main door—the magnetic seal never cycled once! Though... Kyle Ren was hauling salvage crates near the waste duct around 02:30. Said he was prepping his Black Gull for a 03:05 launch.");
			N.CameraZoomArmCm = 860.0f;
			N.CameraPitchDeg = -23.0f;
			N.GrantStoryFlagOnEnter = FName(TEXT("Flag.Tip.KyleAtDuct"));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("MARCEL_REBUTTAL"));
			N.SpeakerName = TEXT("MARCEL");
			N.SpeakerRole = TEXT("WITNESS 1/4 // HUMAN DOCK SUPERVISOR");
			N.SpeakerMood = TEXT("SHAKEN");
			N.PortraitCode = TEXT("MARCEL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Marcel stares at the 02:17 Emergency Translator printout, his face draining of color.*");
			N.LineText = TEXT("Wait... Celeste Morgue triggered a simultaneous four-species distress relay? Then Tar-Sem wasn't mimicking anyone—she was warning the whole dock! Damn it... I almost helped the real killer walk right off Clamp-07.");
			N.CameraZoomArmCm = 790.0f;
			N.CameraPitchDeg = -20.0f;
			DialogueNodes.Add(N);
		}
	}
	else if (NpcId == FName(TEXT("TARSEM")))
	{
		DisplayName = TEXT("TAR-SEM");
		RoleTag = TEXT("BELARI DOCK WORKER");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.TarSem"));
		AmbientBarkText = TEXT("\"I swear by the twin tides—I only heard a Belari warning voice! I never entered!\"");
		PostInterviewBarkText = TEXT("\"Thank you for actually looking at the evidence instead of the tabloids...\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("TARSEM_1"));
			N.SpeakerName = TEXT("TAR-SEM");
			N.SpeakerRole = TEXT("WITNESS 2/4 // BELARI CARGO HANDLER");
			N.SpeakerMood = TEXT("ANXIOUS");
			N.PortraitCode = TEXT("TARSEM");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*The tall Belari worker holds his double-jointed forearms where you can see them, shoulders hunched under the dock lights.*");
			N.LineText = TEXT("Inspector, please—Marcel already called port security on me. At 02:17 I heard crisp dual-tone Belari from the shuttle speaker: 'Danger, seal the corridor.' Why would I warn myself from inside a locked hull?");
			N.CameraZoomArmCm = 860.0f;
			N.CameraPitchDeg = -23.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[EMPATHY]"), TEXT("Breathe easy, Tar-Sem. Tell me what you noticed about the ceiling rigging."), FName(TEXT("TARSEM_EMPATHY")), -1, FName(TEXT("Flag.Empathy.TarSem"))));
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-02]"), TEXT("Show Ceiling Mag-Boot & Exoskeleton Coolant — Belari anatomy can't wear this rig."), FName(TEXT("TARSEM_CLEARED")), 1, FName(TEXT("Flag.Cleared.TarSem")), true));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Stay inside the safety perimeter for now."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("TARSEM_EMPATHY"));
			N.SpeakerName = TEXT("TAR-SEM");
			N.SpeakerRole = TEXT("WITNESS 2/4 // BELARI CARGO HANDLER");
			N.SpeakerMood = TEXT("RELIEVED");
			N.PortraitCode = TEXT("TARSEM");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Tar-Sem exhales slowly, pointing a long finger toward the overhead zero-G catwalk.*");
			N.LineText = TEXT("At 02:26 the docking clamp shuddered—just once, like a heavy load stepped off the hull. And there was a sweet metallic smell drifting from the 45cm recycling duct. Like old human salvage coolant.");
			N.CameraZoomArmCm = 840.0f;
			N.CameraPitchDeg = -22.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("TARSEM_CLEARED"));
			N.SpeakerName = TEXT("TAR-SEM");
			N.SpeakerRole = TEXT("WITNESS 2/4 // BELARI CARGO HANDLER");
			N.SpeakerMood = TEXT("GRATEFUL");
			N.PortraitCode = TEXT("TARSEM");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Tar-Sem lowers his trembling hands as you show the forensic scan of the human exoskeleton boots.*");
			N.LineText = TEXT("Human single-pivot servo joints... My arms would snap inside that frame! You proved it wasn't me. Listen—check the torn paper memo near the berth. I saw Kyle Ren arguing with Celeste Morgue two hours before docking.");
			N.CameraZoomArmCm = 790.0f;
			N.CameraPitchDeg = -20.0f;
			DialogueNodes.Add(N);
		}
	}
	else if (NpcId == FName(TEXT("NUL")))
	{
		DisplayName = TEXT("NUL");
		RoleTag = TEXT("ORPIN HULL ENGINEER");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.Nul"));
		AmbientBarkText = TEXT("\"The hull itself sang 'DANGER' at 02:17... then a crawl through the 45cm duct.\"");
		PostInterviewBarkText = TEXT("\"Steel remembers every bootstep, even when the airlock stays shut.\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("NUL_1"));
			N.SpeakerName = TEXT("NUL");
			N.SpeakerRole = TEXT("WITNESS 3/4 // ORPIN ACOUSTIC ENGINEER");
			N.SpeakerMood = TEXT("CALM");
			N.PortraitCode = TEXT("NUL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Nul presses a resonant palm plate against the deck bulkhead, listening to the station's sub-bass hum.*");
			N.LineText = TEXT("You surface-breathers obsess over airwaves. At 02:17, Night Swallow's hull vibrated in pure Orpin tactile code: 'DANGER — DO NOT BREACH.' Nine minutes later, something heavy scraped across the upper ribs in zero-G.");
			N.CameraZoomArmCm = 880.0f;
			N.CameraPitchDeg = -24.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[LOGIC]"), TEXT("Could an unsealed service hatch carry an exoskeleton out of a locked cabin?"), FName(TEXT("NUL_HATCH"))));
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-03]"), TEXT("Present 45cm Recycling Hatch scratches & artificial muscle fibers."), FName(TEXT("NUL_CONFIRMS")), 2, FName(TEXT("Flag.Confirmed.HatchEscape")), true));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Keep monitoring the hull resonance."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("NUL_HATCH"));
			N.SpeakerName = TEXT("NUL");
			N.SpeakerRole = TEXT("WITNESS 3/4 // ORPIN ACOUSTIC ENGINEER");
			N.SpeakerMood = TEXT("KNOWING");
			N.PortraitCode = TEXT("NUL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Nul's visor pulses pale cyan as the ventilation louvers clatter overhead.*");
			N.LineText = TEXT("A passenger cannot squeeze through a 45cm waste chute under gravity. A salvage engineer in zero-G, folding an articulated work rig? Easily. Inspect the recycling hatch seal—you will find shed fibers.");
			N.CameraZoomArmCm = 850.0f;
			N.CameraPitchDeg = -23.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("NUL_CONFIRMS"));
			N.SpeakerName = TEXT("NUL");
			N.SpeakerRole = TEXT("WITNESS 3/4 // ORPIN ACOUSTIC ENGINEER");
			N.SpeakerMood = TEXT("SOLEMN");
			N.PortraitCode = TEXT("NUL");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Nul inspects the frayed polymer strand between two acoustic calipers.*");
			N.LineText = TEXT("Old Type-IV salvage muscle fiber—identical to the rig mounted on Kyle Ren's berth. The locked room was never a miracle. It was an engineer using the ship's intestines as a back door.");
			N.CameraZoomArmCm = 800.0f;
			N.CameraPitchDeg = -21.0f;
			DialogueNodes.Add(N);
		}
	}
	else if (NpcId == FName(TEXT("SERAPH9")))
	{
		DisplayName = TEXT("SERAPH-9");
		RoleTag = TEXT("MACHINE-MONK AUDITOR");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.Seraph9"));
		AmbientBarkText = TEXT("\"02:17 wave-packet was synthetic. Querying mass telemetry delta: -84.0 kg.\"");
		PostInterviewBarkText = TEXT("\"Probability of four independent perpetrators: 0.000%. Cross-examine the pilot.\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("SERAPH_1"));
			N.SpeakerName = TEXT("SERAPH-9");
			N.SpeakerRole = TEXT("WITNESS 4/4 // MACHINE-MONK AUDITOR");
			N.SpeakerMood = TEXT("CLINICAL");
			N.PortraitCode = TEXT("SERAPH");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Golden optical lenses click in sequence beneath Seraph-9's armored cowl.*");
			N.LineText = TEXT("At 02:17:04, my receiver logged non-natural Machine-Monk wave code warning of lethal intrusion. Biological vocal cords cannot emit that carrier band. Conclusion: an automated translation relay fired.");
			N.CameraZoomArmCm = 880.0f;
			N.CameraPitchDeg = -24.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-01]"), TEXT("Cross-check Clamp-07 Mass Log (-84 kg at 02:26 with zero fuel vent)."), FName(TEXT("SERAPH_MASS")), 0, FName(TEXT("Flag.Verified.Mass84")), true));
			N.Choices.Add(MakeChoice(TEXT("[LOGIC]"), TEXT("Why did the killer linger nine minutes between 02:17 and 02:26?"), FName(TEXT("SERAPH_TIMELINE"))));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Archive that wave-code signature."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("SERAPH_MASS"));
			N.SpeakerName = TEXT("SERAPH-9");
			N.SpeakerRole = TEXT("WITNESS 4/4 // MACHINE-MONK AUDITOR");
			N.SpeakerMood = TEXT("CONFIRMED");
			N.PortraitCode = TEXT("SERAPH");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Seraph-9 projects a crisp amber delta bar: 18,420 kg -> 18,336 kg.*");
			N.LineText = TEXT("Delta confirmed: exactly -84.0 kilograms at 02:26 with zero propellant or coolant bleed. Subtract 12 kg for a stripped salvage exosuit: residual occupant mass equals 72 kg—matching pilot Kyle Ren's medical file to 0.3%.");
			N.CameraZoomArmCm = 800.0f;
			N.CameraPitchDeg = -21.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("SERAPH_TIMELINE"));
			N.SpeakerName = TEXT("SERAPH-9");
			N.SpeakerRole = TEXT("WITNESS 4/4 // MACHINE-MONK AUDITOR");
			N.SpeakerMood = TEXT("ANALYTICAL");
			N.PortraitCode = TEXT("SERAPH");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Seraph-9 rotates its gilded wrist dial.*");
			N.LineText = TEXT("Nine minutes is the exact duration required to search a shuttle cabin for a concealed navigation crystal and cycle a 45cm manual waste hatch without tripping main airlock alarms.");
			N.CameraZoomArmCm = 850.0f;
			N.CameraPitchDeg = -23.0f;
			DialogueNodes.Add(N);
		}
	}
	else // KYLE (Primary Suspect -> Climax Confrontation -> Boss Cutscene & Combat!)
	{
		DisplayName = TEXT("KYLE REN");
		RoleTag = TEXT("SALVAGE PILOT // SUSPECT");
		InterviewedFlag = FName(TEXT("Flag.Interviewed.Kyle"));
		AmbientBarkText = TEXT("\"My Black Gull cleared berth at 03:05. Don't waste my fuel window, Inspector.\"");
		PostInterviewBarkText = TEXT("\"You've got nothing on me. Go chase ghosts inside that locked shuttle.\"");

		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_ALIBI_1"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("SALVAGE ENGINEER // BLACK GULL PILOT");
			N.SpeakerMood = TEXT("COOL");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Kyle leans casually beside the towering 450cm Mecha Warden frame, tossing a wrench between gloved palms.*");
			N.LineText = TEXT("Tragic thing about Celeste and Ines, really. Good navigators are hard to find on the Morgue Route. If you're checking alibis, I was prepping my rig for a 03:05 burn. Nobody gets inside a sealed shuttle.");
			N.CameraZoomArmCm = 840.0f;
			N.CameraPitchDeg = -22.0f;
			N.GrantStoryFlagOnEnter = InterviewedFlag;
			N.Choices.Add(MakeChoice(TEXT("[PRESS]"), TEXT("Marcel saw you near the waste duct at 02:30. What were you hauling?"), FName(TEXT("KYLE_ALIBI_PRESS"))));
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-05]"), TEXT("Confront him with Celeste's Star Chart Memo: 'Silent Route — Do Not Tell Kyle.'"), FName(TEXT("KYLE_MEMO_DEFLECT")), 4, FName(TEXT("Flag.Pressed.KyleMemo")), true));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Don't leave Clamp-07. I'm not finished sweeping this bay."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_ALIBI_PRESS"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("SALVAGE ENGINEER // BLACK GULL PILOT");
			N.SpeakerMood = TEXT("SMIRKING");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Kyle laughs softly, tapping the red armor plating of the parked Mecha Warden.*");
			N.LineText = TEXT("Scrap actuators and coolant canisters. Bring me real proof—not dockside gossip—or step back from my launch rail.");
			N.CameraZoomArmCm = 820.0f;
			N.CameraPitchDeg = -22.0f;
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_MEMO_DEFLECT"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("SALVAGE ENGINEER // BLACK GULL PILOT");
			N.SpeakerMood = TEXT("GUARDED");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*For half a second, Kyle's fingers tighten around the wrench before he forces a cold grin.*");
			N.LineText = TEXT("So Celeste was paranoid about her precious Silent Route coordinates. Big deal—motive isn't a crime scene. Unless you can prove how anyone left a locked shuttle, walk away.");
			N.CameraZoomArmCm = 770.0f;
			N.CameraPitchDeg = -20.0f;
			DialogueNodes.Add(N);
		}

		// --- CLIMAX RPG CONFRONTATION (Unlocked once 5/5 Clues are secured -> DeductionConfrontation phase) ---
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_CONFRONT_1"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("PRIME SUSPECT // CLIMAX CONFRONTATION");
			N.SpeakerMood = TEXT("TENSE");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Emergency red hangar strobes wash across the deck as you block Kyle's path to the Mecha Warden cockpit ladder.*");
			N.LineText = TEXT("Look at that expression, Inspector. You think you cracked the locked shuttle? Fine—start with the four witnesses. Four species heard four different voices at 02:17. Explain THAT before you point a finger at me!");
			N.CameraZoomArmCm = 760.0f;
			N.CameraPitchDeg = -19.0f;
			N.Choices.Add(MakeChoice(TEXT("[EVIDENCE: EV-04]"), TEXT("Celeste's Emergency Translator broadcast her warning to all 4 species simultaneously!"), FName(TEXT("KYLE_CONFRONT_2")), 3, FName(TEXT("Flag.Exposed.Translator")), true));
			N.Choices.Add(MakeChoice(TEXT("[BLUFF]"), TEXT("Tar-Sem mimicked four alien voices to distract the dock."), FName(TEXT("KYLE_WRONG_1"))));
			N.Choices.Add(MakeChoice(TEXT("[LEAVE]"), TEXT("Hold on—let me double-check my Case Notebook [TAB]."), NAME_None));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_WRONG_1"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("PRIME SUSPECT // CLIMAX CONFRONTATION");
			N.SpeakerMood = TEXT("MOCKING");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Kyle snorts, shaking his head.*");
			N.LineText = TEXT("Ha! Even I know Belari vocal cords can't transmit Machine-Monk wave codes. Come back when you actually read EV-04, Inspector.");
			N.CameraZoomArmCm = 800.0f;
			N.CameraPitchDeg = -21.0f;
			N.AutoNextNodeId = FName(TEXT("KYLE_CONFRONT_1"));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_CONFRONT_2"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("PRIME SUSPECT // CORNERED");
			N.SpeakerMood = TEXT("SHAKEN");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Kyle's grin vanishes. He takes a slow half-step back toward the open Mecha Warden cockpit hatch.*");
			N.LineText = TEXT("...Tch. Clever girl triggered the emergency translator before I cut the power. Doesn't matter! The main airlock stayed bolted from the inside! How do you put ME inside a sealed cabin?!");
			N.CameraZoomArmCm = 720.0f;
			N.CameraPitchDeg = -18.0f;
			N.Choices.Add(MakeChoice(TEXT("[FINAL ACCUSATION]"), TEXT("EV-01 (-84kg mass drop) + EV-02 (human rig) + EV-03 (45cm waste hatch) + EV-05 (memo): YOU crawled out in zero-G, Kyle!"), FName(TEXT("KYLE_CONFESSION")), 0, FName(TEXT("Flag.Confronted.Kyle")), true, false));
			N.Choices.Add(MakeChoice(TEXT("[BLUFF]"), TEXT("You killed them over the Silent Route—I don't need physical proof!"), FName(TEXT("KYLE_WRONG_2"))));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_WRONG_2"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("PRIME SUSPECT // CORNERED");
			N.SpeakerMood = TEXT("COLD");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = Accent;
			N.StageDirection = TEXT("*Kyle sneers and gestures at the harbor security cameras.*");
			N.LineText = TEXT("Motive without exit proof won't hold me five minutes at the tribunal. Hit me with the mass log and hatch evidence—if you've got the nerve!");
			N.CameraZoomArmCm = 760.0f;
			N.CameraPitchDeg = -19.0f;
			N.AutoNextNodeId = FName(TEXT("KYLE_CONFRONT_2"));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_CONFESSION"));
			N.SpeakerName = TEXT("KYLE REN");
			N.SpeakerRole = TEXT("EXPOSED CULPRIT // LAUNCHING MECHA WARDEN");
			N.SpeakerMood = TEXT("HOSTILE");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = FLinearColor(1.0f, 0.18f, 0.18f, 1.0f);
			N.StageDirection = TEXT("*Hydraulic vents hiss! Kyle vaults into the 450cm Mecha Warden chest cockpit—its crimson mono-eye ignites across Clamp-07!*");
			N.LineText = TEXT("Minus eighty-four kilograms... and the 45cm recycling hatch. You actually traced every millimeter of my exit! Then let's see if your dossier stops a 450-centimeter Heavy Exoskeleton—CLEAR THE LAUNCH RAIL!");
			N.CameraZoomArmCm = 680.0f;
			N.CameraPitchDeg = -16.0f;
			N.bTriggersBossOnExit = true;
			N.Choices.Add(MakeChoice(TEXT("[ENGAGE BOSS]"), TEXT("Draw Beam Saber! Stop Kyle Ren from escaping Clamp-07!"), NAME_None, -1, FName(TEXT("Flag.BossFight.Started")), true, true));
			DialogueNodes.Add(N);
		}
		{
			FProtoDialogueNode N;
			N.NodeId = FName(TEXT("KYLE_COMBAT_TAUNT"));
			N.SpeakerName = TEXT("KYLE REN [COMMS]");
			N.SpeakerRole = TEXT("MECHA WARDEN COCKPIT");
			N.SpeakerMood = TEXT("HOSTILE");
			N.PortraitCode = TEXT("KYLE");
			N.AccentColor = FLinearColor(1.0f, 0.18f, 0.18f, 1.0f);
			N.StageDirection = TEXT("*Static crackles from the towering red frame's external speaker.*");
			N.LineText = TEXT("Too late for talking, Inspector! Nobody leaves Clamp-07 alive with the Silent Route coordinates!");
			N.CameraZoomArmCm = 920.0f;
			N.CameraPitchDeg = -25.0f;
			DialogueNodes.Add(N);
		}
	}
}
