// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Mass/MassWeaponSpawnProcessor.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "WeaponModule.h"
#include "Subsystems/WeaponSpawnSubsystem.h"
#include "GameModes/RTSGameModeBase.h"
#include "Characters/Unit/UnitBase.h"
#include "Actors/Waypoint.h"
#include "Mass/UnitMassTag.h"
#include "Engine/World.h"
#include "Settings/WeaponModuleSettings.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

/**
 * Diagnose fuer das Erwachen und Verschwinden der Camps.
 *
 * Anlass ist die Meldung, Camps im Prologue verschwaenden schon kurz hinter dem Wegpunkt.
 * Bei den eingestellten Radien (12000 Aktivierung, +8000 Hysterese) kann das eigentlich nicht
 * sein - deshalb muss die Messung ZWEI Erklaerungen trennen koennen:
 *
 *   (a) Das Camp despawnt wirklich. Dann steht hier eine [Camp]-Zeile mit dem verwendeten
 *       Radius und dem Abstand des naechsten Gegners.
 *   (b) Die Einheiten bleiben stehen und werden nur AUSGEBLENDET (Nebel des Krieges, Sicht-
 *       radius). Dann verschwinden sie im Bild, OHNE dass hier eine Zeile erscheint.
 *
 * Bleibt das Log also still, waehrend die Einheiten verschwinden, ist der Camp-Radius als
 * Ursache widerlegt und es ist die Sichtbarkeit.
 */
static TAutoConsoleVariable<int32> CVarRTS_CampsDiag(
	TEXT("rts.camps.diag"),
	0,
	TEXT("1 = meldet Erwachen und Verschwinden der Camps mit Radius und Gegnerabstand."),
	ECVF_Default);

UMassWeaponSpawnProcessor::UMassWeaponSpawnProcessor()
{
	bAutoRegisterWithProcessingPhases = true;
	bRequiresGameThreadExecution = true;
	ExecutionFlags = (int32)EProcessorExecutionFlags::Server | (int32)EProcessorExecutionFlags::Standalone;
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Tasks;
}

void UMassWeaponSpawnProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	UnitQuery.Initialize(EntityManager);
	UnitQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	UnitQuery.AddRequirement<FMassCombatStatsFragment>(EMassFragmentAccess::ReadOnly);
	UnitQuery.AddTagRequirement<FMassStateDeadTag>(EMassFragmentPresence::None);
	UnitQuery.RegisterWithProcessor(*this);
}

void UMassWeaponSpawnProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	TimeSinceLastRun += Context.GetDeltaTimeSeconds();

	// Pruefabstand ebenfalls aus den Projekteinstellungen.
	const UWeaponModuleSettings* IntervallEinstellungen = GetDefault<UWeaponModuleSettings>();
	const float PruefAbstand = (IntervallEinstellungen && IntervallEinstellungen->CampCheckInterval > 0.f)
		? IntervallEinstellungen->CampCheckInterval
		: ExecutionInterval;

	if (TimeSinceLastRun < PruefAbstand)
	{
		return;
	}
	TimeSinceLastRun = 0.0f;

	UWorld* World = GetWorld();
	if (!World) return;

	ARTSGameModeBase* GameMode = World->GetAuthGameMode<ARTSGameModeBase>();
	if (!GameMode) return;

	// 1. Periodic Waypoint Scan
	float CurrentTime = World->GetTimeSeconds();
	if (CurrentTime - LastWaypointScanTime >= WaypointScanInterval)
	{
		ScanWaypoints(World);
		LastWaypointScanTime = CurrentTime;
	}

	if (ManagedSpawnPoints.Num() == 0) return;

	// 2. Collect all unit info from Mass
	TArray<FMassUnitInfo> UnitsInfo;
	UnitQuery.ForEachEntityChunk(Context, ([&](FMassExecutionContext& ChunkContext)
	{
		const auto Transforms = ChunkContext.GetFragmentView<FTransformFragment>();
		const auto Stats = ChunkContext.GetFragmentView<FMassCombatStatsFragment>();
		
		for (int i = 0; i < ChunkContext.GetNumEntities(); ++i)
		{
			FMassUnitInfo Info;
			Info.Location = Transforms[i].GetTransform().GetLocation();
			Info.TeamId = Stats[i].TeamId;
			UnitsInfo.Add(Info);
		}
	}));

	// 3. Determine Enemy presence and Spawn/Despawn Logic
	for (int32 i = 0; i < ManagedSpawnPoints.Num(); ++i)
	{
		FWeaponSpawnPointData& SpawnData = ManagedSpawnPoints[i];
		if (!SpawnData.Waypoint.IsValid()) continue;

		AWaypoint* Waypoint = SpawnData.Waypoint.Get();
		FVector Loc = Waypoint->GetActorLocation();
		int32 MyTeamId = SpawnData.SpawnParams.TeamId;
		
		// Radien aus den Projekteinstellungen, damit sie ohne Neubau justierbar bleiben.
		// Faellt die Einstellung aus, gelten die Werte, die ScanWaypoints gesetzt hat.
		const UWeaponModuleSettings* Einstellungen = GetDefault<UWeaponModuleSettings>();
		const float AktivRadius = (Einstellungen && Einstellungen->CampActivationRadius > 0.f)
			? Einstellungen->CampActivationRadius
			: SpawnData.ActivationRadius;

		float MinDist = -1.0f;
		bool bEnemyInSpawnRadius = CheckForEnemiesInRadius(Loc, AktivRadius, MyTeamId, UnitsInfo, &MinDist);

		if (bEnemyInSpawnRadius)
		{
			if (!SpawnData.bIsActive)
			{
				// DIAGNOSE (bleibt stehen bis abbestellt), schaltbar ueber rts.camps.diag 1.
				// Das Gegenstueck zur Verschwinde-Zeile: erst beide zusammen zeigen, wie weit ein
				// Camp tatsaechlich traegt und ob es zwischen beiden hin und her springt.
				if (CVarRTS_CampsDiag.GetValueOnGameThread() != 0)
				{
					UE_LOG(LogTemp, Warning,
						TEXT("[Camp] ERWACHT: Wegpunkt %s, Aktivierungsradius %.0f, naechster Gegner %.0f uu, ")
						TEXT("%d Einheiten im Mass-Bestand, Team %d"),
						*Waypoint->GetName(), AktivRadius, MinDist, UnitsInfo.Num(), MyTeamId);
				}
				ExecuteSpawn(SpawnData, GameMode, Loc, World);
			}
			else
			{
				if (AreUnitsDead(SpawnData.SpawnedUnits))
				{
					if (CurrentTime - SpawnData.LastSpawnTime > SpawnData.SpawnParams.LoopTime)
					{
						ExecuteSpawn(SpawnData, GameMode, Loc, World);
					}
				}
			}
		}
		else if (SpawnData.bIsActive)
		{
			// Die Hysterese: das Camp verschwindet erst deutlich weiter draussen, als es erwacht.
			// Frueher waren das 200 Einheiten auf 5000 Aktivierungsradius - vier Prozent. Wer sich
			// zweihundert Einheiten vom Rand wegbewegte, liess das Camp verschwinden, ein Schritt
			// zurueck liess es neu entstehen. Das setzte die Einheiten jedes Mal neu auf.
			const float ZusatzRadius = (Einstellungen && Einstellungen->CampDespawnExtraRadius >= 0.f)
				? Einstellungen->CampDespawnExtraRadius
				: DespawnThreshold;
			float DespawnRadius = AktivRadius + ZusatzRadius;
			bool bEnemyInDespawnRadius = CheckForEnemiesInRadius(Loc, DespawnRadius, MyTeamId, UnitsInfo, &MinDist);
			
			if (!bEnemyInDespawnRadius)
			{
				// DIAGNOSE (bleibt stehen bis abbestellt), schaltbar ueber rts.camps.diag 1.
				if (CVarRTS_CampsDiag.GetValueOnGameThread() != 0)
				{
					UE_LOG(LogTemp, Warning,
						TEXT("[Camp] VERSCHWINDET: Wegpunkt %s, Despawnradius %.0f (Aktivierung %.0f + Hysterese %.0f), ")
						TEXT("naechster Gegner %.0f uu, %d Einheiten im Mass-Bestand, Team %d"),
						*Waypoint->GetName(), DespawnRadius, AktivRadius, ZusatzRadius,
						MinDist, UnitsInfo.Num(), MyTeamId);
				}
				ExecuteDespawn(SpawnData);
			}
		}
	}
}

void UMassWeaponSpawnProcessor::ScanWaypoints(UWorld* World)
{
	UWeaponSpawnSubsystem* SpawnSubsystem = World->GetSubsystem<UWeaponSpawnSubsystem>();
	if (!SpawnSubsystem) return;

	// Collect all relevant parameters from DataTables
	TArray<FUnitSpawnParameter> AllParams;
	for (const TSoftObjectPtr<UDataTable>& TablePtr : SpawnSubsystem->LevelTables)
	{
		UDataTable* Table = TablePtr.LoadSynchronous();
		if (Table)
		{
			static const FString ContextString(TEXT("ScanWaypoints"));
			TArray<FUnitSpawnParameter*> Rows;
			Table->GetAllRows<FUnitSpawnParameter>(ContextString, Rows);
			for (FUnitSpawnParameter* Row : Rows)
			{
				if (Row) AllParams.Add(*Row);
			}
		}
	}

	if (AllParams.Num() == 0)
	{
		if (ManagedSpawnPoints.Num() > 0)
		{
			ManagedSpawnPoints.Empty();
		}
		return;
	}

	int32 FoundWaypoints = 0;
	// Find Waypoints matching tags
	for (TActorIterator<AWaypoint> It(World); It; ++It)
	{
		AWaypoint* Waypoint = *It;
		if (!Waypoint) continue;

		if (Waypoint->Tag.IsEmpty())
		{
			// UE_LOG(LogWeaponModule, Verbose, TEXT("UMassWeaponSpawnProcessor: Waypoint %s has no Tag."), *Waypoint->GetName());
			continue;
		}

		for (const FUnitSpawnParameter& Param : AllParams)
		{
			if (Waypoint->Tag == Param.WaypointTag)
			{
				FoundWaypoints++;
				// Check if already managed
				FWeaponSpawnPointData* ExistingData = ManagedSpawnPoints.FindByPredicate([Waypoint, &Param](const FWeaponSpawnPointData& Existing)
				{
					return Existing.Waypoint == Waypoint && Existing.SpawnParams.Id == Param.Id;
				});

				if (!ExistingData)
				{
					FWeaponSpawnPointData NewData;
					NewData.Waypoint = Waypoint;
					NewData.SpawnParams = Param;
					NewData.ActivationRadius = DefaultActivationRadius;
					ManagedSpawnPoints.Add(NewData);
				}
				else
				{
					// Update params and radius in case they changed in DataTable or Settings
					ExistingData->SpawnParams = Param;
					ExistingData->ActivationRadius = DefaultActivationRadius;
				}
			}
		}
	}

	// Cleanup invalid waypoints
	ManagedSpawnPoints.RemoveAll([](const FWeaponSpawnPointData& Data) { return !Data.Waypoint.IsValid(); });
}

bool UMassWeaponSpawnProcessor::CheckForEnemiesInRadius(const FVector& Location, float Radius, int32 TeamId, const TArray<FMassUnitInfo>& UnitsInfo, float* OutMinDist) const
{
	float RadiusSq = Radius * Radius;
	float MinDistSq = -1.0f;
	bool bFound = false;

	for (const FMassUnitInfo& Info : UnitsInfo)
	{
		if (Info.TeamId != TeamId)
		{
			float DistSq = FVector::DistSquared2D(Location, Info.Location);
			if (DistSq <= RadiusSq)
			{
				bFound = true;
			}
			
			if (MinDistSq < 0 || DistSq < MinDistSq)
			{
				MinDistSq = DistSq;
			}
		}
	}

	if (OutMinDist && MinDistSq >= 0)
	{
		*OutMinDist = FMath::Sqrt(MinDistSq);
	}

	return bFound;
}

void UMassWeaponSpawnProcessor::ExecuteSpawn(FWeaponSpawnPointData& SpawnData, ARTSGameModeBase* GameMode, const FVector& Location, UWorld* World)
{
	SpawnData.SpawnedUnits.Empty();
	for (int32 i = 0; i < SpawnData.SpawnParams.UnitCount; ++i)
	{
		AUnitBase* NewUnit = GameMode->SpawnSingleUnit(SpawnData.SpawnParams, Location, nullptr, SpawnData.SpawnParams.TeamId, SpawnData.Waypoint.Get());
		if (NewUnit)
		{
			SpawnData.SpawnedUnits.Add(NewUnit);
		}
	}
	SpawnData.bIsActive = true;
	SpawnData.LastSpawnTime = World->GetTimeSeconds();
}

void UMassWeaponSpawnProcessor::ExecuteDespawn(FWeaponSpawnPointData& SpawnData)
{
	for (auto& UnitPtr : SpawnData.SpawnedUnits)
	{
		if (UnitPtr.IsValid())
		{
			UnitPtr->Destroy();
		}
	}
	SpawnData.SpawnedUnits.Empty();
	SpawnData.bIsActive = false;
}

bool UMassWeaponSpawnProcessor::AreUnitsDead(const TArray<TWeakObjectPtr<AUnitBase>>& Units) const
{
	if (Units.Num() == 0) return true;
	for (const auto& UnitPtr : Units)
	{
		if (UnitPtr.IsValid() && UnitPtr->GetUnitState() != UnitData::Dead)
		{
			return false;
		}
	}
	return true;
}
