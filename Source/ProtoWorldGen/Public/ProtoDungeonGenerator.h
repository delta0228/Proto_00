// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoWorldGenTypes.h"
#include "ProtoDungeonGenerator.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct PROTOWORLDGEN_API FProtoDungeonCell
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	int32 X = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	int32 Y = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	bool bWalkable = false;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	bool bIsBossSuperTile = false;

	/** 4-bit connectivity mask: N(Y+1)=1, E(X+1)=2, S(Y-1)=4, W(X-1)=8. */
	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	uint8 ConnectivityMask = 0;

	/** Safe 4-rotation index (0, 90, 180, 270 deg) — strictly positive scale, zero negative-scale ISM mirroring. */
	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	int32 SafeRotationSteps90 = 0;
};

USTRUCT(BlueprintType)
struct PROTOWORLDGEN_API FProtoDungeonLayout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	int32 Seed = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	FIntPoint EntranceCell = FIntPoint(1, 1);

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	FIntPoint MidpointCell = FIntPoint(7, 7);

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	FIntPoint BossOriginCell = FIntPoint(10, 10);

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	FIntPoint ExitCell = FIntPoint(14, 14);

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	bool bPathVerifiedConnected = false;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	int32 WalkableCellCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldGen")
	TArray<FProtoDungeonCell> Cells;

	int32 GetCellIndex(int32 X, int32 Y) const { return Y * FProtoTileMetrics::GridWidth + X; }
	bool IsInBounds(int32 X, int32 Y) const
	{
		return X >= 0 && X < FProtoTileMetrics::GridWidth && Y >= 0 && Y < FProtoTileMetrics::GridHeight;
	}
};

/**
 * Phase 3 Procedural 16x16 A* + 4-Rotation Safe ISM Hangar Sector Generator (EXECUTION_PLAN.md 3.1).
 * - Guarantees 0% disconnected exits across any seed (A* Entrance -> Midpoint -> 4x4 Boss Super Tile -> Exit)
 * - Uses UInstancedStaticMeshComponent with strictly positive scale (0/90/180/270 deg) for draw-call budget
 * - Exterior-extrudes 50 cm walls outward (preserving 400 cm corridor width) and 150 cm south low deck rails.
 */
UCLASS()
class PROTOWORLDGEN_API AProtoDungeonGenerator : public AActor
{
	GENERATED_BODY()

public:
	AProtoDungeonGenerator();

	/** Pure deterministic 16x16 A* layout generator (callable directly by 50-seed Automation Tests). */
	UFUNCTION(BlueprintCallable, Category = "Proto|WorldGen")
	static FProtoDungeonLayout BuildDeterministicLayout(int32 Seed);

	/** Generates layout and spawns all floor, exterior bulkhead, caution trim, and south rail ISM instances. */
	UFUNCTION(BlueprintCallable, Category = "Proto|WorldGen")
	FProtoDungeonLayout GenerateHangarSector(int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "Proto|WorldGen")
	FVector GridCellToWorldCenter(int32 CellX, int32 CellY) const;

	UFUNCTION(BlueprintCallable, Category = "Proto|WorldGen")
	const FProtoDungeonLayout& GetLastLayout() const { return LastLayout; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen")
	int32 GenerationSeed = 1991;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen|Assets")
	TObjectPtr<UStaticMesh> BaseCubeMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen|Assets")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen|Assets")
	TObjectPtr<UMaterialInterface> BulkheadMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen|Assets")
	TObjectPtr<UMaterialInterface> CautionMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Proto|WorldGen|Assets")
	TObjectPtr<UMaterialInterface> SouthRailMaterial;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|WorldGen|ISM")
	TObjectPtr<UInstancedStaticMeshComponent> FloorISM;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|WorldGen|ISM")
	TObjectPtr<UInstancedStaticMeshComponent> BulkheadWallISM;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|WorldGen|ISM")
	TObjectPtr<UInstancedStaticMeshComponent> CautionTrimISM;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Proto|WorldGen|ISM")
	TObjectPtr<UInstancedStaticMeshComponent> SouthRailISM;

private:
	FProtoDungeonLayout LastLayout;
};
