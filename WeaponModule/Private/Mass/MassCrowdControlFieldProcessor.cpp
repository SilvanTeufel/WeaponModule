// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Mass/MassCrowdControlFieldProcessor.h"

#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "MassActorSubsystem.h"
#include "Mass/UnitMassTag.h"
#include "Characters/Unit/UnitBase.h"
#include "Actors/CrowdControlMarker.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

/**
 * Diagnose des Feldprozessors.
 *
 * Noetig, weil "detected=0" drei verschiedene Ursachen haben kann und man sie von aussen nicht
 * unterscheiden kann: der Prozessor laeuft gar nicht, seine Abfrage trifft keine Entitaet
 * (fehlendes Fragment), oder die Geometrie schliesst alle aus.
 */
static TAutoConsoleVariable<int32> CVarRTS_CCFieldDiag(
	TEXT("rts.cc.field.diag"),
	0,
	TEXT("1 = meldet je Durchlauf Felder, geprueft Entitaeten und Treffer je Feld."),
	ECVF_Default);

UMassCrowdControlFieldProcessor::UMassCrowdControlFieldProcessor()
{
	bAutoRegisterWithProcessingPhases = true;
	// Der Marker und die UCrowdControlStateComponent sind Aktor-Seite, die Uebergabe laeuft also
	// ueber den GameThread.
	bRequiresGameThreadExecution = true;
	ExecutionFlags = (int32)EProcessorExecutionFlags::Server | (int32)EProcessorExecutionFlags::Standalone;
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Tasks;
}

void UMassCrowdControlFieldProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	UnitQuery.Initialize(EntityManager);
	UnitQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	UnitQuery.AddRequirement<FMassCombatStatsFragment>(EMassFragmentAccess::ReadOnly);
	// ReadWrite, weil nur GetMutable() einen nicht-konstanten Aktor liefert.
	UnitQuery.AddRequirement<FMassActorFragment>(EMassFragmentAccess::ReadWrite);
	UnitQuery.RegisterWithProcessor(*this);
}

void UMassCrowdControlFieldProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const bool bDiagnose = CVarRTS_CCFieldDiag.GetValueOnGameThread() != 0;
	static int32 DiagZaehler = 0;

	const TArray<TWeakObjectPtr<ACrowdControlMarker>>& Fields = ACrowdControlMarker::GetActiveFields();
	if (Fields.Num() == 0)
	{
		if (bDiagnose && (++DiagZaehler % 200 == 1))
		{
			UE_LOG(LogTemp, Warning, TEXT("[CCFeld] Nr.%d keine aktiven Felder registriert"), DiagZaehler);
		}
		return;
	}

	// Nur Felder mit gueltiger Geometrie; die veroeffentlicht der Marker je Feldtakt.
	struct FFieldWork
	{
		ACrowdControlMarker* Marker = nullptr;
		ACrowdControlMarker::FCrowdControlFieldGeometry Geo;
		float CosHalfAngle = -1.f;
		float InnerRadius = 0.f;
		TArray<TPair<float, AUnitBase*>> Found;   // Abstand im Quadrat, Einheit
	};

	TArray<FFieldWork> Work;
	Work.Reserve(Fields.Num());
	for (const TWeakObjectPtr<ACrowdControlMarker>& W : Fields)
	{
		ACrowdControlMarker* Marker = W.Get();
		if (!Marker)
		{
			continue;
		}
		const ACrowdControlMarker::FCrowdControlFieldGeometry& Geo = Marker->GetFieldGeometry();
		if (!Geo.bValid || Geo.Radius <= 0.f)
		{
			continue;
		}

		FFieldWork Eintrag;
		Eintrag.Marker = Marker;
		Eintrag.Geo = Geo;
		Eintrag.CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(Geo.HalfAngleDeg));
		Eintrag.InnerRadius = Geo.Radius * FMath::Clamp(Geo.RingInnerFraction, 0.f, 0.99f);
		Work.Add(MoveTemp(Eintrag));
	}

	if (Work.Num() == 0)
	{
		if (bDiagnose && (++DiagZaehler % 200 == 1))
		{
			UE_LOG(LogTemp, Warning, TEXT("[CCFeld] Nr.%d %d Felder registriert, aber keines mit gueltiger Geometrie"),
				DiagZaehler, Fields.Num());
		}
		return;
	}

	int32 GeprueftEntitaeten = 0;

	UnitQuery.ForEachEntityChunk(Context, [&Work, &GeprueftEntitaeten](FMassExecutionContext& ChunkContext)
	{
		const int32 Anzahl = ChunkContext.GetNumEntities();
		GeprueftEntitaeten += Anzahl;
		const TConstArrayView<FTransformFragment> Transforms = ChunkContext.GetFragmentView<FTransformFragment>();
		const TConstArrayView<FMassCombatStatsFragment> Stats = ChunkContext.GetFragmentView<FMassCombatStatsFragment>();
		const TArrayView<FMassActorFragment> Actors = ChunkContext.GetMutableFragmentView<FMassActorFragment>();

		for (int32 i = 0; i < Anzahl; ++i)
		{
			const FVector Position = Transforms[i].GetTransform().GetLocation();
			const int32 TeamId = Stats[i].TeamId;

			for (FFieldWork& Feld : Work)
			{
				if (TeamId == Feld.Geo.CasterTeamId)
				{
					continue; // nur Gegner
				}

				const FVector ZumZiel = Position - Feld.Geo.Origin;
				if (FMath::Abs(ZumZiel.Z) > Feld.Geo.HalfHeight)
				{
					continue;
				}

				const FVector Flach(ZumZiel.X, ZumZiel.Y, 0.f);
				const float Abstand2D = Flach.Size();
				if (Abstand2D > Feld.Geo.Radius)
				{
					continue;
				}

				if (Feld.Geo.Shape == ECrowdControlShape::Ring && Abstand2D < Feld.InnerRadius)
				{
					continue;
				}
				if (Feld.Geo.Shape == ECrowdControlShape::Cone && Abstand2D > KINDA_SMALL_NUMBER)
				{
					const FVector Richtung = Feld.Geo.Direction.GetSafeNormal2D();
					if (FVector::DotProduct(Flach / Abstand2D, Richtung) < Feld.CosHalfAngle)
					{
						continue;
					}
				}

				// Erst jetzt den Aktor holen - das ist der teuerste Schritt der Schleife.
				AUnitBase* Einheit = Cast<AUnitBase>(Actors[i].GetMutable());
				if (!Einheit)
				{
					continue;
				}
				if (Feld.Geo.bIgnoreCaster && Einheit == Feld.Geo.Caster.Get())
				{
					continue;
				}
				if (!Feld.Geo.bIncludeDeadUnits && Einheit->GetUnitState() == UnitData::Dead)
				{
					continue;
				}

				Feld.Found.Add(TPair<float, AUnitBase*>(Abstand2D * Abstand2D, Einheit));
			}
		}
	});

	// Naechste zuerst, dann auf MaxTargets kuerzen - dieselbe Reihenfolge wie in der abgeloesten
	// Kollisionsabfrage, damit sich das Zielverhalten nicht nebenbei aendert.
	for (FFieldWork& Feld : Work)
	{
		Feld.Found.Sort([](const TPair<float, AUnitBase*>& L, const TPair<float, AUnitBase*>& R)
		{
			return L.Key < R.Key;
		});

		TArray<AUnitBase*> Ergebnis;
		Ergebnis.Reserve(Feld.Found.Num());
		for (const TPair<float, AUnitBase*>& Eintrag : Feld.Found)
		{
			if (Feld.Geo.MaxTargets > 0 && Ergebnis.Num() >= Feld.Geo.MaxTargets)
			{
				break;
			}
			Ergebnis.AddUnique(Eintrag.Value);
		}

		Feld.Marker->SetDetectedUnits(Ergebnis);

		if (bDiagnose && (++DiagZaehler % 200 == 1))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[CCFeld] Nr.%d Felder=%d geprueft=%d Entitaeten | Form=%d R=%.0f HH=%.0f Winkel=%.0f CasterTeam=%d -> in Geometrie=%d uebergeben=%d"),
				DiagZaehler, Work.Num(), GeprueftEntitaeten, (int32)Feld.Geo.Shape, Feld.Geo.Radius,
				Feld.Geo.HalfHeight, Feld.Geo.HalfAngleDeg, Feld.Geo.CasterTeamId,
				Feld.Found.Num(), Ergebnis.Num());
		}
	}
}
