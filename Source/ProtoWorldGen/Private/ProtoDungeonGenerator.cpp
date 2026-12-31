// Copyright Proto_00. All Rights Reserved.

#include "ProtoDungeonGenerator.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"
#include "NavigationSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 W = FProtoTileMetrics::GridWidth;
	constexpr int32 H = FProtoTileMetrics::GridHeight;
	constexpr int32 TotalCells = W * H;

	int32 Idx(int32 X, int32 Y) { return Y * W + X; }
	bool Valid(int32 X, int32 Y) { return X >= 0 && X < W && Y >= 0 && Y < H; }

	bool RunWeightedAStar(
		const TArray<int32>& Costs,
		const TArray<uint8>& BlockedObstacles,
		const FIntPoint& Start,
		const FIntPoint& Goal,
		TArray<FIntPoint>& OutPath)
	{
		OutPath.Reset();
		const int32 StartIdx = Idx(Start.X, Start.Y);
		const int32 GoalIdx = Idx(Goal.X, Goal.Y);
		if (BlockedObstacles[StartIdx] || BlockedObstacles[GoalIdx])
		{
			return false;
		}

		TArray<int32> GScore;
		GScore.Init(TNumericLimits<int32>::Max(), TotalCells);
		TArray<int32> FScore;
		FScore.Init(TNumericLimits<int32>::Max(), TotalCells);
		TArray<int32> CameFrom;
		CameFrom.Init(-1, TotalCells);
		TArray<uint8> Closed;
		Closed.Init(0, TotalCells);
		TArray<int32> OpenList;

		GScore[StartIdx] = 0;
		FScore[StartIdx] = FMath::Abs(Start.X - Goal.X) + FMath::Abs(Start.Y - Goal.Y);
		OpenList.Add(StartIdx);

		static const int32 DX[4] = { 0, 1, 0, -1 };
		static const int32 DY[4] = { 1, 0, -1, 0 };

		while (OpenList.Num() > 0)
		{
			int32 BestPos = 0;
			int32 BestIdx = OpenList[0];
			for (int32 i = 1; i < OpenList.Num(); ++i)
			{
				if (FScore[OpenList[i]] < FScore[BestIdx])
				{
					BestIdx = OpenList[i];
					BestPos = i;
				}
			}

			if (BestIdx == GoalIdx)
			{
				int32 Cur = GoalIdx;
				while (Cur != -1)
				{
					OutPath.Add(FIntPoint(Cur % W, Cur / W));
					Cur = CameFrom[Cur];
				}
				Algo::Reverse(OutPath);
				return true;
			}

			OpenList.RemoveAtSwap(BestPos);
			Closed[BestIdx] = 1;

			const int32 CX = BestIdx % W;
			const int32 CY = BestIdx / W;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = CX + DX[d];
				const int32 NY = CY + DY[d];
				if (!Valid(NX, NY))
				{
					continue;
				}
				const int32 NIdx = Idx(NX, NY);
				if (Closed[NIdx] || BlockedObstacles[NIdx])
				{
					continue;
				}

				const int32 TentativeG = GScore[BestIdx] + FMath::Max(1, Costs[NIdx]);
				if (TentativeG < GScore[NIdx])
				{
					CameFrom[NIdx] = BestIdx;
					GScore[NIdx] = TentativeG;
					FScore[NIdx] = TentativeG + FMath::Abs(NX - Goal.X) + FMath::Abs(NY - Goal.Y);
					OpenList.AddUnique(NIdx);
				}
			}
		}

		return false;
	}

	bool VerifyReachabilityBFS(const FProtoDungeonLayout& Layout, const FIntPoint& Start, const FIntPoint& Target)
	{
		if (!Layout.IsInBounds(Start.X, Start.Y) || !Layout.IsInBounds(Target.X, Target.Y))
		{
			return false;
		}
		if (!Layout.Cells[Idx(Start.X, Start.Y)].bWalkable || !Layout.Cells[Idx(Target.X, Target.Y)].bWalkable)
		{
			return false;
		}

		TArray<uint8> Visited;
		Visited.Init(0, TotalCells);
		TArray<int32> Queue;
		const int32 StartIdx = Idx(Start.X, Start.Y);
		const int32 TargetIdx = Idx(Target.X, Target.Y);
		Visited[StartIdx] = 1;
		Queue.Add(StartIdx);

		static const int32 DX[4] = { 0, 1, 0, -1 };
		static const int32 DY[4] = { 1, 0, -1, 0 };

		int32 Head = 0;
		while (Head < Queue.Num())
		{
			const int32 Cur = Queue[Head++];
			if (Cur == TargetIdx)
			{
				return true;
			}
			const int32 CX = Cur % W;
			const int32 CY = Cur / W;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = CX + DX[d];
				const int32 NY = CY + DY[d];
				if (!Valid(NX, NY))
				{
					continue;
				}
				const int32 NIdx = Idx(NX, NY);
				if (!Visited[NIdx] && Layout.Cells[NIdx].bWalkable && !Layout.Cells[NIdx].bBlockedObstacle)
				{
					Visited[NIdx] = 1;
					Queue.Add(NIdx);
				}
			}
		}
		return false;
	}
}

AProtoDungeonGenerator::AProtoDungeonGenerator()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	FloorISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorISM"));
	FloorISM->SetupAttachment(Root);
	FloorISM->SetCollisionResponseToChannel(PROTO_ECC_AimGround, ECR_Block);

	BulkheadWallISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BulkheadWallISM"));
	BulkheadWallISM->SetupAttachment(Root);
	BulkheadWallISM->SetCollisionResponseToChannel(PROTO_ECC_CameraOcclusion, ECR_Block);

	CautionTrimISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CautionTrimISM"));
	CautionTrimISM->SetupAttachment(Root);
	CautionTrimISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SouthRailISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SouthRailISM"));
	SouthRailISM->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		BaseCubeMesh = CubeFinder.Object;
	}
}

bool AProtoDungeonGenerator::VerifyLayoutConnected(const FProtoDungeonLayout& Layout)
{
	if (Layout.Cells.Num() != TotalCells)
	{
		return false;
	}
	return VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.MidpointCell)
		&& VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.BossOriginCell)
		&& VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.ExitCell);
}

FProtoDungeonLayout AProtoDungeonGenerator::BuildDeterministicLayout(int32 Seed)
{
	FProtoDungeonLayout Layout;
	Layout.Seed = Seed;
	Layout.Cells.SetNum(TotalCells);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			FProtoDungeonCell& Cell = Layout.Cells[Idx(X, Y)];
			Cell.X = X;
			Cell.Y = Y;
		}
	}

	FRandomStream Rng(Seed);

	Layout.EntranceCell = FIntPoint(1, 1);
	Layout.MidpointCell = FIntPoint(Rng.RandRange(4, 8), Rng.RandRange(4, 8));
	Layout.BossOriginCell = FIntPoint(10, 10); // 4x4 Super Tile (10..13, 10..13) = 16x16 m Boss Arena
	Layout.ExitCell = FIntPoint(14, 14);

	auto IsReservedCell = [&Layout](int32 X, int32 Y) -> bool
	{
		// Entrance & Midpoint 2x2 staging hubs
		if (X >= Layout.EntranceCell.X && X <= Layout.EntranceCell.X + 1 && Y >= Layout.EntranceCell.Y && Y <= Layout.EntranceCell.Y + 1)
		{
			return true;
		}
		if (X >= Layout.MidpointCell.X && X <= Layout.MidpointCell.X + 1 && Y >= Layout.MidpointCell.Y && Y <= Layout.MidpointCell.Y + 1)
		{
			return true;
		}
		// 4x4 Boss Super Tile
		if (X >= Layout.BossOriginCell.X && X < Layout.BossOriginCell.X + 4 && Y >= Layout.BossOriginCell.Y && Y < Layout.BossOriginCell.Y + 4)
		{
			return true;
		}
		// Exit cell
		if (X == Layout.ExitCell.X && Y == Layout.ExitCell.Y)
		{
			return true;
		}
		return false;
	};

	TArray<int32> Costs;
	Costs.SetNum(TotalCells);
	TArray<uint8> BlockedObstacles;
	BlockedObstacles.Init(0, TotalCells);

	TArray<FIntPoint> PathA, PathB, PathC;
	bool bRoutedAroundObstacles = false;

	// Attempt up to 8 seeded obstacle layouts (~28% impassable interior bulkheads) so A* genuinely navigates non-trivial obstacles
	for (int32 Attempt = 0; Attempt < 8 && !bRoutedAroundObstacles; ++Attempt)
	{
		BlockedObstacles.Init(0, TotalCells);
		const float ObstacleDensity = FMath::Max(0.14f, 0.30f - Attempt * 0.025f);

		for (int32 Y = 0; Y < H; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const int32 CellIdx = Idx(X, Y);
				Costs[CellIdx] = Rng.RandRange(1, 12);
				if (!IsReservedCell(X, Y) && Rng.GetFraction() < ObstacleDensity)
				{
					BlockedObstacles[CellIdx] = 1;
				}
			}
		}

		const bool bA = RunWeightedAStar(Costs, BlockedObstacles, Layout.EntranceCell, Layout.MidpointCell, PathA);
		const bool bB = bA && RunWeightedAStar(Costs, BlockedObstacles, Layout.MidpointCell, Layout.BossOriginCell, PathB);
		const bool bC = bB && RunWeightedAStar(Costs, BlockedObstacles, FIntPoint(Layout.BossOriginCell.X + 3, Layout.BossOriginCell.Y + 3), Layout.ExitCell, PathC);
		bRoutedAroundObstacles = bC;
	}

	// Deterministic fallback only if all 8 dense obstacle rolls severed the grid
	if (!bRoutedAroundObstacles)
	{
		BlockedObstacles.Init(0, TotalCells);
		RunWeightedAStar(Costs, BlockedObstacles, Layout.EntranceCell, Layout.MidpointCell, PathA);
		RunWeightedAStar(Costs, BlockedObstacles, Layout.MidpointCell, Layout.BossOriginCell, PathB);
		RunWeightedAStar(Costs, BlockedObstacles, FIntPoint(Layout.BossOriginCell.X + 3, Layout.BossOriginCell.Y + 3), Layout.ExitCell, PathC);
	}

	int32 BlockedCount = 0;
	for (int32 i = 0; i < TotalCells; ++i)
	{
		Layout.Cells[i].bBlockedObstacle = (BlockedObstacles[i] != 0);
		if (Layout.Cells[i].bBlockedObstacle)
		{
			++BlockedCount;
		}
	}
	Layout.BlockedObstacleCount = BlockedCount;

	auto CarveCell = [&Layout](int32 X, int32 Y, bool bBoss = false)
	{
		if (Valid(X, Y))
		{
			FProtoDungeonCell& C = Layout.Cells[Idx(X, Y)];
			C.bWalkable = true;
			C.bBlockedObstacle = false;
			C.bIsBossSuperTile = C.bIsBossSuperTile || bBoss;
		}
	};

	// 1. Reserve 4x4 Boss Super Tile (16x16 m dedicated Boss Arena)
	for (int32 BY = 0; BY < 4; ++BY)
	{
		for (int32 BX = 0; BX < 4; ++BX)
		{
			CarveCell(Layout.BossOriginCell.X + BX, Layout.BossOriginCell.Y + BY, true);
		}
	}

	// 2. Carve obstacle-avoiding weighted A* corridors
	for (const TArray<FIntPoint>* Path : { &PathA, &PathB, &PathC })
	{
		for (const FIntPoint& P : *Path)
		{
			CarveCell(P.X, P.Y, false);
		}
	}

	// 3. Carve 2x2 staging bay around Entrance and Midpoint
	for (const FIntPoint& Hub : { Layout.EntranceCell, Layout.MidpointCell })
	{
		CarveCell(Hub.X + 1, Hub.Y);
		CarveCell(Hub.X, Hub.Y + 1);
		CarveCell(Hub.X + 1, Hub.Y + 1);
	}

	// 4. Compute 4-bit connectivity mask (N=1, E=2, S=4, W=8) & safe 4-rotation steps (strictly positive scale)
	int32 WalkableCount = 0;
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			FProtoDungeonCell& C = Layout.Cells[Idx(X, Y)];
			if (!C.bWalkable)
			{
				continue;
			}
			++WalkableCount;

			uint8 Mask = 0;
			if (Valid(X, Y + 1) && Layout.Cells[Idx(X, Y + 1)].bWalkable) { Mask |= 1; }
			if (Valid(X + 1, Y) && Layout.Cells[Idx(X + 1, Y)].bWalkable) { Mask |= 2; }
			if (Valid(X, Y - 1) && Layout.Cells[Idx(X, Y - 1)].bWalkable) { Mask |= 4; }
			if (Valid(X - 1, Y) && Layout.Cells[Idx(X - 1, Y)].bWalkable) { Mask |= 8; }
			C.ConnectivityMask = Mask;
			C.SafeRotationSteps90 = (X + Y) & 3;
		}
	}

	Layout.WalkableCellCount = WalkableCount;
	Layout.bPathVerifiedConnected = VerifyLayoutConnected(Layout);
	return Layout;
}

FVector AProtoDungeonGenerator::GridCellToWorldCenter(int32 CellX, int32 CellY) const
{
	const float Tile = FProtoTileMetrics::TileSizeCm; // 400 cm
	return GetActorLocation() + FVector((CellX + 0.5f) * Tile, (CellY + 0.5f) * Tile, 0.0f);
}

FProtoDungeonLayout AProtoDungeonGenerator::GenerateHangarSector(int32 Seed)
{
	GenerationSeed = Seed;
	LastLayout = BuildDeterministicLayout(Seed);

	if (BaseCubeMesh)
	{
		FloorISM->SetStaticMesh(BaseCubeMesh);
		BulkheadWallISM->SetStaticMesh(BaseCubeMesh);
		CautionTrimISM->SetStaticMesh(BaseCubeMesh);
		SouthRailISM->SetStaticMesh(BaseCubeMesh);
	}
	if (FloorMaterial) { FloorISM->SetMaterial(0, FloorMaterial); }
	if (BulkheadMaterial) { BulkheadWallISM->SetMaterial(0, BulkheadMaterial); }
	if (CautionMaterial) { CautionTrimISM->SetMaterial(0, CautionMaterial); }
	if (SouthRailMaterial) { SouthRailISM->SetMaterial(0, SouthRailMaterial); }

	FloorISM->ClearInstances();
	BulkheadWallISM->ClearInstances();
	CautionTrimISM->ClearInstances();
	SouthRailISM->ClearInstances();

	const float Tile = FProtoTileMetrics::TileSizeCm;
	const float WallThick = FProtoTileMetrics::ExteriorWallThicknessCm;
	const float HalfTile = Tile * 0.5f;
	const float WallOffset = HalfTile + WallThick * 0.5f;

	for (const FProtoDungeonCell& Cell : LastLayout.Cells)
	{
		if (!Cell.bWalkable)
		{
			continue;
		}

		const FVector Center((Cell.X + 0.5f) * Tile, (Cell.Y + 0.5f) * Tile, 0.0f);
		const FQuat SafeFloorRot = FRotator(0.0f, Cell.SafeRotationSteps90 * 90.0f, 0.0f).Quaternion();

		FloorISM->AddInstance(FTransform(SafeFloorRot, Center + FVector(0.0f, 0.0f, -12.5f), FVector(4.0f, 4.0f, 0.25f)));

		if ((Cell.ConnectivityMask & 1) == 0)
		{
			BulkheadWallISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, WallOffset, 200.0f), FVector(4.5f, 0.5f, 4.0f)));
			CautionTrimISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, HalfTile - 4.0f, 24.0f), FVector(4.0f, 0.08f, 0.48f)));
		}
		if ((Cell.ConnectivityMask & 2) == 0)
		{
			BulkheadWallISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(WallOffset, 0.0f, 200.0f), FVector(0.5f, 4.5f, 4.0f)));
			CautionTrimISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(HalfTile - 4.0f, 0.0f, 24.0f), FVector(0.08f, 4.0f, 0.48f)));
		}
		// 3. Camera sits SW (-X, -Y) looking NE (+X, +Y): both South(4) and West(8) camera-facing edges use 150 cm low deck rails
		if ((Cell.ConnectivityMask & 8) == 0)
		{
			SouthRailISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(-WallOffset, 0.0f, 75.0f), FVector(0.35f, 4.5f, 1.5f)));
		}
		if ((Cell.ConnectivityMask & 4) == 0)
		{
			SouthRailISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, -WallOffset, 75.0f), FVector(4.5f, 0.35f, 1.5f)));
		}
	}

	// Update runtime RecastNavMesh octree after procedural ISM spawning (NavigationSystem module integration)
	if (UWorld* World = GetWorld())
	{
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			NavSys->UpdateActorInNavOctree(*this);
		}
	}

	return LastLayout;
}
