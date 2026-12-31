// Copyright Proto_00. All Rights Reserved.

#include "Story/ProtoStoryTriggerZone.h"
#include "Character/ProtoPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Game/ProtoGameStateBase.h"

AProtoStoryTriggerZone::AProtoStoryTriggerZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	RootComponent = TriggerBox;
	TriggerBox->InitBoxExtent(FVector(220.0, 220.0, 140.0));
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
}

void AProtoStoryTriggerZone::BeginPlay()
{
	Super::BeginPlay();

	if (TriggerBox)
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AProtoStoryTriggerZone::HandleZoneOverlap);
	}
}

void AProtoStoryTriggerZone::HandleZoneOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority() || (bTriggerOnce && bHasTriggered))
	{
		return;
	}

	AProtoPlayerCharacter* Player = Cast<AProtoPlayerCharacter>(OtherActor);
	if (!Player || Player->IsDead())
	{
		return;
	}

	UWorld* World = GetWorld();
	AProtoGameStateBase* GS = World ? World->GetGameState<AProtoGameStateBase>() : nullptr;
	if (!GS || GS->IsBossIntroCutsceneActive())
	{
		return;
	}

	bHasTriggered = true;

	if (!GrantStoryFlag.IsNone())
	{
		GS->AddStoryFlag(GrantStoryFlag);
	}
	if (!CommsLine.IsEmpty())
	{
		GS->TriggerRadioComms(CommsSpeaker, CommsLine);
	}
	if (!OptionalBannerTitle.IsEmpty())
	{
		GS->TriggerStoryChapterBanner(OptionalBannerTitle, OptionalBannerSubtitle);
	}
}
