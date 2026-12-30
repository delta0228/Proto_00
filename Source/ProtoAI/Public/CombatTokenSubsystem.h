// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatTokenSubsystem.generated.h"

UENUM(BlueprintType)
enum class EProtoCombatTokenType : uint8
{
	Melee  UMETA(DisplayName = "Melee (Max 4)"),
	Ranged UMETA(DisplayName = "Ranged (Max 3)")
};

USTRUCT()
struct FProtoTokenLease
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> Holder;
	EProtoCombatTokenType TokenType = EProtoCombatTokenType::Melee;
	int32 SlotCost = 1;
	double ExpireTimeSec = 0.0;
};

/**
 * Server-Only central combat slot director (ARCHITECTURE.md Section 2).
 * - Max 4 simultaneous Melee slots, Max 3 Ranged slots (Elites consume 2 slots; Bosses exempt)
 * - Auto-returns expired leases after 2.5s; non-holders orbit at 260..420 cm via RVO.
 */
UCLASS()
class PROTOAI_API UCombatTokenSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxMeleeSlots = 4;
	static constexpr int32 MaxRangedSlots = 3;
	static constexpr float TokenAutoReturnSec = 2.5f;
	static constexpr float OrbitMinRadiusCm = 260.0f;
	static constexpr float OrbitMaxRadiusCm = 420.0f;
	static constexpr float SignificanceSlowdownDistCm = 2500.0f;

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	bool RequestAttackToken(AActor* Requester, EProtoCombatTokenType TokenType, bool bIsElite = false, bool bIsBoss = false);

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	void ReleaseAttackToken(AActor* Holder);

	UFUNCTION(BlueprintCallable, Category = "Proto|AI")
	int32 GetUsedSlots(EProtoCombatTokenType TokenType) const;

private:
	void ReclaimExpiredTokens(double NowSec);

	TArray<FProtoTokenLease> ActiveLeases;
};
