// Copyright Proto_00. All Rights Reserved.

#include "ProtoDungeonGenerator.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"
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
		const FIntPoint& Start,
		const FIntPoint& Goal,
		TArray<FIntPoint>& OutPath)
	{
		OutPath.Reset();
		TArray<int32> GScore;
		GScore.Init(TNumericLimits<int32>::Max(), TotalCells);
		TArray<int32> FScore;
		FScore.Init(TNumericLimits<int32>::Max(), TotalCells);
		TArray<int32> CameFrom;
		CameFrom.Init(-1, TotalCells);
		TArray<uint8> Closed;
		Closed.Init(0, TotalCells);
		TArray<int32> OpenList;

		const int32 StartIdx = Idx(Start.X, Start.Y);
		const int32 GoalIdx = Idx(Goal.X, Goal.Y);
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
				if (Closed[NIdx])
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
				if (!Visited[NIdx] && Layout.Cells[NIdx].bWalkable)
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

	// Seeded traversal costs + varied Midpoint inside interior
	TArray<int32> Costs;
	Costs.SetNum(TotalCells);
	for (int32 i = 0; i < TotalCells; ++i)
	{
		Costs[i] = Rng.RandRange(1, 12);
	}

	Layout.EntranceCell = FIntPoint(1, 1);
	Layout.MidpointCell = FIntPoint(Rng.RandRange(4, 8), Rng.RandRange(4, 8));
	Layout.BossOriginCell = FIntPoint(10, 10); // 4x4 Super Tile (10..13, 10..13) = 16x16 m Boss Arena
	Layout.ExitCell = FIntPoint(14, 14);

	auto CarveCell = [&Layout](int32 X, int32 Y, bool bBoss = false)
	{
		if (Valid(X, Y))
		{
			FProtoDungeonCell& C = Layout.Cells[Idx(X, Y)];
			C.bWalkable = true;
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

	// 2. Weighted A* backbone: Entrance -> Midpoint -> Boss Entry (10,10) -> Boss Exit (13,13) -> Exit (14,14)
	TArray<FIntPoint> PathA, PathB, PathC;
	RunWeightedAStar(Costs, Layout.EntranceCell, Layout.MidpointCell, PathA);
	RunWeightedAStar(Costs, Layout.MidpointCell, Layout.BossOriginCell, PathB);
	RunWeightedAStar(Costs, FIntPoint(Layout.BossOriginCell.X + 3, Layout.BossOriginCell.Y + 3), Layout.ExitCell, PathC);

	for (const TArray<FIntPoint>* Path : { &PathA, &PathB, &PathC })
	{
		for (const FIntPoint& P : *Path)
		{
			CarveCell(P.X, P.Y, false);
		}
	}

	// 3. Carve 2x2 staging bay around Entrance and Midpoint for comfortable ARPG combat spacing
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
			if (Valid(X, Y + 1) && Layout.Cells[Idx(X, Y + 1)].bWalkable) { Mask |= 1; } // North
			if (Valid(X + 1, Y) && Layout.Cells[Idx(X + 1, Y)].bWalkable) { Mask |= 2; } // East
			if (Valid(X, Y - 1) && Layout.Cells[Idx(X, Y - 1)].bWalkable) { Mask |= 4; } // South
			if (Valid(X - 1, Y) && Layout.Cells[Idx(X - 1, Y)].bWalkable) { Mask |= 8; } // West
			C.ConnectivityMask = Mask;
			C.SafeRotationSteps90 = (X + Y) & 3; // 0, 90, 180, 270 deg only (never negative scale)
		}
	}

	Layout.WalkableCellCount = WalkableCount;
	Layout.bPathVerifiedConnected =
		VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.MidpointCell)
		&& VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.BossOriginCell)
		&& VerifyReachabilityBFS(Layout, Layout.EntranceCell, Layout.ExitCell);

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

	const float Tile = FProtoTileMetrics::TileSizeCm;           // 400 cm
	const float WallThick = FProtoTileMetrics::ExteriorWallThicknessCm; // 50 cm outward
	const float HalfTile = Tile * 0.5f;                         // 200 cm
	const float WallOffset = HalfTile + WallThick * 0.5f;       // 225 cm exterior extrusion

	for (const FProtoDungeonCell& Cell : LastLayout.Cells)
	{
		if (!Cell.bWalkable)
		{
			continue;
		}

		const FVector Center((Cell.X + 0.5f) * Tile, (Cell.Y + 0.5f) * Tile, 0.0f);
		const FQuat SafeFloorRot = FRotator(0.0f, Cell.SafeRotationSteps90 * 90.0f, 0.0f).Quaternion();

		// 1. 400x400 cm Floor tile + 25 cm skirt (strictly positive scale!)
		FloorISM->AddInstance(FTransform(SafeFloorRot, Center + FVector(0.0f, 0.0f, -12.5f), FVector(4.0f, 4.0f, 0.25f)));

		// 2. Exterior-extruded 50 cm bulkheads on non-connected North(1), East(2), West(8) edges
		if ((Cell.ConnectivityMask & 1) == 0) // North
		{
			BulkheadWallISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, WallOffset, 200.0f), FVector(4.5f, 0.5f, 4.0f)));
			CautionTrimISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, HalfTile - 4.0f, 24.0f), FVector(4.0f, 0.08f, 0.48f)));
		}
		if ((Cell.ConnectivityMask & 2) == 0) // East
		{
			BulkheadWallISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(WallOffset, 0.0f, 200.0f), FVector(0.5f, 4.5f, 4.0f)));
			CautionTrimISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(HalfTile - 4.0f, 0.0f, 24.0f), FVector(0.08f, 4.0f, 0.48f)));
		}
		if ((Cell.ConnectivityMask & 8) == 0) // West
		{
			BulkheadWallISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(-WallOffset, 0.0f, 200.0f), FVector(0.5f, 4.5f, 4.0f)));
		}
		// 3. South(4) camera-facing edge uses 150 cm low deck rail for clear -52 deg visibility
		if ((Cell.ConnectivityMask & 4) == 0)
		{
			SouthRailISM->AddInstance(FTransform(FQuat::Identity, Center + FVector(0.0f, -WallOffset, 75.0f), FVector(4.5f, 0.35f, 1.5f)));
		}
	}

	return LastLayout;
}
