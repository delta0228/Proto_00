// Copyright Proto_00. All Rights Reserved.

#include "Investigation/ProtoClueInteractable.h"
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

	PedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PedestalMesh"));
	PedestalMesh->SetupAttachment(Root);
	PedestalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PedestalMesh->SetRelativeLocation(FVector(0.0, 0.0, 35.0));
	PedestalMesh->SetRelativeScale3D(FVector(0.70, 0.70, 0.70));

	BeaconCrystalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconCrystalMesh"));
	BeaconCrystalMesh->SetupAttachment(Root);
	BeaconCrystalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeaconCrystalMesh->SetCastShadow(false);
	BeaconCrystalMesh->SetRelativeLocation(FVector(0.0, 0.0, 120.0));
	BeaconCrystalMesh->SetRelativeRotation(FRotator(35.0, 45.0, 35.0));
	BeaconCrystalMesh->SetRelativeScale3D(FVector(0.42, 0.42, 0.42));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DarkMat(TEXT("/Game/Materials/OVA/MI_OVA_BulkheadDark.MI_OVA_BulkheadDark"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> YellowMat(TEXT("/Game/Materials/OVA/MI_OVA_ArmorYellow.MI_OVA_ArmorYellow"));

	if (CylFinder.Succeeded())
	{
		PedestalMesh->SetStaticMesh(CylFinder.Object);
	}
	if (CubeFinder.Succeeded())
	{
		BeaconCrystalMesh->SetStaticMesh(CubeFinder.Object);
	}
	if (DarkMat.Succeeded())
	{
		PedestalMesh->SetMaterial(0, DarkMat.Object);
	}
	if (YellowMat.Succeeded())
	{
		BeaconCrystalMesh->SetMaterial(0, YellowMat.Object);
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

void AProtoClueInteractable::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (BeaconCrystalMesh)
	{
		HoverPhase += DeltaTime * (bCollected ? 1.2f : 3.2f);
		const float BaseZ = bCollected ? 92.0f : 124.0f;
		const float BobZ = FMath::Sin(HoverPhase) * (bCollected ? 4.0f : 11.0f);
		BeaconCrystalMesh->SetRelativeLocation(FVector(0.0, 0.0, BaseZ + BobZ));
		BeaconCrystalMesh->AddLocalRotation(FRotator(0.0, DeltaTime * (bCollected ? 22.0 : 85.0), 0.0));
	}
}

bool AProtoClueInteractable::Interact(AActor* Interactor)
{
	if (!HasAuthority())
	{
		return false;
	}

	bCollected = true;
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
	RefreshVisualState();
}

void AProtoClueInteractable::RefreshVisualState()
{
	if (!BeaconCrystalMesh)
	{
		return;
	}

	const TCHAR* MatPath = bCollected
		? TEXT("/Game/Materials/OVA/MI_OVA_BeamCyan.MI_OVA_BeamCyan")
		: TEXT("/Game/Materials/OVA/MI_OVA_ArmorYellow.MI_OVA_ArmorYellow");
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, MatPath))
	{
		BeaconCrystalMesh->SetMaterial(0, Mat);
	}
	BeaconCrystalMesh->SetRelativeScale3D(bCollected ? FVector(0.26, 0.26, 0.26) : FVector(0.42, 0.42, 0.42));
}
