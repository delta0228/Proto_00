// Copyright Proto_00. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ProtoCoreTypes.h"
#include "ProtoWorldGenTypes.generated.h"

/**
 * 8-way (4 rotations x 2 mirrors) Tile Key definition for Phase 3 16x16 A* dungeon generator
 * and Phase 1 400x400 cm greybox tile metrics.
 */
USTRUCT(BlueprintType)
struct PROTOWORLDGEN_API FProtoTileMetrics
{
	GENERATED_BODY()

	static constexpr int32 GridWidth = 16;
	static constexpr int32 GridHeight = 16;
	static constexpr float TileSizeCm = ProtoADR::TileSizeCm;                     // 400 cm
	static constexpr float ExteriorWallThicknessCm = ProtoADR::ExteriorWallThicknessCm; // 50 cm outward
	static constexpr float FloorSkirtCm = ProtoADR::FloorSkirtCm;                 // 25 cm
	static constexpr float SouthWallRailHeightCm = ProtoADR::SouthWallRailHeightCm;     // 150 cm
	static constexpr float SuperTileMinSizeCm = 1600.0f;                          // 16 m boss arena min
	static constexpr float SuperTileMaxSizeCm = 2400.0f;                          // 24 m boss arena max
	static constexpr float ProjectileGravityMin = 0.3f;
	static constexpr float ProjectileGravityMax = 0.5f;
};
