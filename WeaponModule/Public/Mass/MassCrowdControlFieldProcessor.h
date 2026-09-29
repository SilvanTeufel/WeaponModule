// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MassProcessor.h"
#include "MassEntityTypes.h"
#include "MassEntityQuery.h"
#include "MassCrowdControlFieldProcessor.generated.h"

/**
 * Tastet die Mass-Entitaeten gegen die Geometrie aller laufenden Crowd-Control-Felder ab.
 *
 * Warum ueberhaupt ein Prozessor: die Erkennung lief bisher ueber SphereOverlapActors. Die
 * Einheiten laufen aber mit ABGESCHALTETER Kollision - und das soll so bleiben. Damit findet
 * eine Kollisionsabfrage grundsaetzlich niemanden, unabhaengig von den eingetragenen
 * Objekttypen. Gemessen: 359 Feldtakte mit detected=0, waehrend gleichzeitig vier bis fuenf
 * Gegner innerhalb des Radius standen (Aktor- und Mass-Position stimmten dabei ueberein).
 *
 * Der Prozessor arbeitet deshalb direkt auf den Entitaeten: Position aus dem
 * FTransformFragment, Team aus dem FMassCombatStatsFragment, Tote ueber FMassStateDeadTag.
 * Den Aktor holt er nur fuer die Uebergabe aus dem FMassActorFragment - das Einfrieren selbst
 * bleibt unveraendert beim Marker und seiner UCrowdControlStateComponent.
 *
 * Laeuft nur auf dem Server; das Feld ist serverautoritativ.
 */
UCLASS()
class WEAPONMODULE_API UMassCrowdControlFieldProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UMassCrowdControlFieldProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery UnitQuery;
};
