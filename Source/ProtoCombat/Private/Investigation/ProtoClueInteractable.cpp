// Copyright Proto_00. All Rights Reserved.

#include "Investigation/ProtoClueInteractable.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AProtoClueInteractable::AProtoClueInteractable()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Heavy weighted industrial base plate grounded on dock floor
	PedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PedestalMesh"));
	PedestalMesh->SetupAttachment(Root);
	PedestalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PedestalMesh->SetRelativeLocation(FVector(0.0, 0.0, 8.0));
	PedestalMesh->SetRelativeScale3D(FVector(0.62, 0.62, 0.16));

	// Slender Imperial Bureau forensic evidence terminal stand
	StemPylonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StemPylonMesh"));
	StemPylonMesh->SetupAttachment(Root);
	StemPylonMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StemPylonMesh->SetRelativeLocation(FVector(0.0, 0.0, 56.0));
	StemPylonMesh->SetRelativeScale3D(FVector(0.18, 0.24, 0.92));

	// Angled glowing forensic terminal screen / optic head
	BeaconCrystalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconCrystalMesh"));
	BeaconCrystalMesh->SetupAttachment(Root);
	BeaconCrystalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeaconCrystalMesh->SetCastShadow(false);
	BeaconCrystalMesh->SetRelativeLocation(FVector(8.0, 0.0, 108.0));
	BeaconCrystalMesh->SetRelativeRotation(FRotator(28.0, 0.0, 0.0));
	BeaconCrystalMesh->SetRelativeScale3D(FVector(0.12, 0.36, 0.24));

	// Expanding 3D holographic scan ring triggered when inspected
	ScanPulseRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScanPulseRingMesh"));
	ScanPulseRingMesh->SetupAttachment(Root);
	ScanPulseRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ScanPulseRingMesh->SetCastShadow(false);
	ScanPulseRingMesh->SetRelativeLocation(FVector(0.0, 0.0, 6.0));
	ScanPulseRingMesh->SetRelativeScale3D(FVector(0.75, 0.75, 0.02));
	ScanPulseRingMesh->SetVisibility(false);

	// Local Shadow-OFF Forensic Worklight (ADR compliant: Shadow OFF, Unitless intensity calibrated for AEM_MANUAL!)
	ForensicWorkLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ForensicWorkLight"));
	ForensicWorkLight->SetupAttachment(Root);
	ForensicWorkLight->SetRelativeLocation(FVector(0.0, 0.0, 148.0));
	ForensicWorkLight->SetCastShadows(false);
	ForensicWorkLight->SetIntensityUnits(ELightUnits::Unitless);
	ForensicWorkLight->SetIntensity(14.0f);
	ForensicWorkLight->SetAttenuationRadius(380.0f);
	ForensicWorkLight->SetLightColor(FLinearColor(0.76f, 0.92f, 1.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DarkMat(TEXT("/Game/Materials/OVA/MI_OVA_BulkheadDark.MI_OVA_BulkheadDark"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CautionMat(TEXT("/Game/Materials/OVA/M_OVA_CautionStripe.M_OVA_CautionStripe"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> YellowMat(TEXT("/Game/Materials/OVA/MI_OVA_ArmorYellow.MI_OVA_ArmorYellow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CyanMat(TEXT("/Game/Materials/OVA/MI_OVA_BeamCyan.MI_OVA_BeamCyan"));

	if (CylFinder.Succeeded())
	{
		PedestalMesh->SetStaticMesh(CylFinder.Object);
		ScanPulseRingMesh->SetStaticMesh(CylFinder.Object);
	}
	if (CubeFinder.Succeeded())
	{
		StemPylonMesh->SetStaticMesh(CubeFinder.Object);
		BeaconCrystalMesh->SetStaticMesh(CubeFinder.Object);
	}
	if (CautionMat.Succeeded())
	{
		PedestalMesh->SetMaterial(0, CautionMat.Object);
	}
	else if (DarkMat.Succeeded())
	{
		PedestalMesh->SetMaterial(0, DarkMat.Object);
	}
	if (DarkMat.Succeeded())
	{
		StemPylonMesh->SetMaterial(0, DarkMat.Object);
	}
	if (YellowMat.Succeeded())
	{
		BeaconCrystalMesh->SetMaterial(0, YellowMat.Object);
	}
	if (CyanMat.Succeeded())
	{
		ScanPulseRingMesh->SetMaterial(0, CyanMat.Object);
	}
}

void AProtoClueInteractable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProtoClueInteractable, bCollected);
}

void AProtoClueInteractable::BeginPlay()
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

	RefreshVisualState();
}

void AProtoClueInteractable::TriggerScanPulseVisual()
{
	ScanPulseElapsedSec = 0.0f;
	if (ScanPulseRingMesh)
	{
		ScanPulseRingMesh->SetVisibility(true);
		ScanPulseRingMesh->SetRelativeScale3D(FVector(0.75, 0.75, 0.025));
	}
}

void AProtoClueInteractable::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Subtle forensic worklight pulse on uncollected clues (draws player gaze organically!)
	HoverPhase += DeltaTime * (bCollected ? 1.0f : 3.2f);
	if (ForensicWorkLight && !bCollected)
	{
		const float Pulse = 0.85f + 0.15f * FMath::Sin(HoverPhase);
		ForensicWorkLight->SetIntensity(14.0f * Pulse);
	}

	// Expanding 3D scan wave ring on inspection
	if (ScanPulseElapsedSec >= 0.0f && ScanPulseRingMesh)
	{
		ScanPulseElapsedSec += DeltaTime;
		const float T = FMath::Clamp(ScanPulseElapsedSec / 0.85f, 0.0f, 1.0f);
		const float ScaleXY = FMath::Lerp(0.75f, 4.2f, T);
		const float HeightZ = FMath::Lerp(12.0f, 115.0f, T);
		ScanPulseRingMesh->SetRelativeLocation(FVector(0.0, 0.0, HeightZ));
		ScanPulseRingMesh->SetRelativeScale3D(FVector(ScaleXY, ScaleXY, 0.015f));
		if (T >= 1.0f)
		{
			ScanPulseElapsedSec = -1.0f;
			ScanPulseRingMesh->SetVisibility(false);
		}
	}
}

bool AProtoClueInteractable::Interact(AActor* Interactor)
{
	if (!HasAuthority())
	{
		return false;
	}

	bCollected = true;
	TriggerScanPulseVisual();
	RefreshVisualState();

	if (UWorld* World = GetWorld())
	{
		if (AProtoGameStateBase* GS = World->GetGameState<AProtoGameStateBase>())
		{
			GS->RecordClueCollected(ClueIndex, ClueCode, ClueTitle, ClueSummary, VaubanNote);
		}
	}
	return true;
}

void AProtoClueInteractable::OnRep_Collected()
{
	TriggerScanPulseVisual();
	RefreshVisualState();
}

void AProtoClueInteractable::RefreshVisualState()
{
	if (BeaconCrystalMesh)
	{
		const TCHAR* MatPath = bCollected
			? TEXT("/Game/Materials/OVA/MI_OVA_BeamCyan.MI_OVA_BeamCyan")
			: TEXT("/Game/Materials/OVA/MI_OVA_ArmorYellow.MI_OVA_ArmorYellow");
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, MatPath))
		{
			BeaconCrystalMesh->SetMaterial(0, Mat);
		}
	}
	if (ForensicWorkLight)
	{
		if (bCollected)
		{
			ForensicWorkLight->SetIntensity(3.5f);
			ForensicWorkLight->SetLightColor(FLinearColor(0.28f, 0.78f, 0.74f));
		}
		else
		{
			ForensicWorkLight->SetIntensity(14.0f);
			ForensicWorkLight->SetLightColor(FLinearColor(0.78f, 0.92f, 1.0f));
		}
	}
}
