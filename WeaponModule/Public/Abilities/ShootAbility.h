// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/WeaponAbilityBase.h"
#include "Components/WeaponComponent.h"
#include "ShootAbility.generated.h"

/**
 * 
 */
UCLASS()
class WEAPONMODULE_API UShootAbility : public UWeaponAbilityBase
{
	GENERATED_BODY()

public:
	UShootAbility();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool GetShootInfo(TSubclassOf<class AProjectile>& OutProjectileClass, FWeaponData& OutWeaponData, float& OutExtraDamage, int32& OutMaxPiercedTargets, TSubclassOf<class UGameplayEffect>& OutSelectedEffect, TSubclassOf<class UGameplayEffect>& OutSelectedEffect2, TSubclassOf<class UGameplayEffect>& OutSelectedEffect3);

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool GetEffectAreaInfo(int32 Index, FEffectAreaInfo& OutAreaInfo);

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ApplyGlobalCooldown();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ModifyAmmo(float Amount);

	/** Zeigt dem lokalen Spieler die Warnung, wenn seine Kamera-Einheit ohne Munition feuert. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void WarnIfOutOfAmmo();

	/** True, wenn noch mindestens ein Schuss im Magazin ist. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasAmmo() const;

	// ============================================================================================
	// Bei leerem Magazin nicht in Schussrichtung drehen (22.08.2026)
	//
	// Beim Feuern dreht sich die Einheit zur Maus (bRotateUnitsToMouse). Ist das Magazin leer,
	// wird die Faehigkeit sofort wieder abgebrochen und beim naechsten Tastendruck erneut
	// gestartet - wer sich dabei vorwaerts bewegt, sieht ein Zittern, weil die Einheit im
	// Wechsel zur Maus gedreht und wieder freigegeben wird.
	//
	// Die Faehigkeit wird bewusst NICHT unterdrueckt (siehe WarnIfOutOfAmmo): was bei leerem
	// Magazin passiert, entscheidet weiterhin der Blueprint. Nur das Drehen entfaellt.
	//
	// Der im Blueprint eingestellte Wert wird beim ersten Aktivieren gesichert, damit er nach
	// dem Nachladen unveraendert zurueckkehrt - die Faehigkeit ist InstancedPerActor, das Feld
	// ueberlebt also mehrere Aktivierungen.
	// ============================================================================================
	bool bRotateUnitsToMouseVorgabe = false;
	bool bRotateVorgabeGesichert = false;

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void ReduceEffectAreaAmount(int32 Index, float AmountToReduce);


	UFUNCTION(BlueprintCallable, Category = "Weapon")
	int32 GetProjectileCount() const;

	void SynchronizeContinuousCooldown();

	virtual UGameplayEffect* GetCooldownGameplayEffect() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, float& TimeRemaining, float& Duration) const override;

	/**
	 * Eigene Abklingzeit dieser Faehigkeit in Sekunden. 0 = die der Waffe benutzen.
	 *
	 * Wofuer: mehrere Faehigkeiten teilen sich eine Waffe. Die beiden Granaten haengen am selben
	 * "Grenade Launcher" (FWeaponData::CooldownTime = 1), sollen aber 20 s und 40 s haben.
	 * ApplyCooldown ueberschreibt die Dauer des Cooldown-Effekts grundsaetzlich mit der
	 * Waffenzeit - ein am GameplayEffect eingetragener Wert bleibt deshalb wirkungslos. Erst
	 * dieser Wert macht die Abklingzeit je Faehigkeit einstellbar.
	 *
	 * Der Talent-Multiplikator (CooldownMultiplier) wirkt wie bisher auch hierauf.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponModule|Cooldown", meta = (ClampMin = "0.0"))
	float AbilityCooldownOverrideSeconds = 0.f;

	/**
	 * Eigener Cooldown-Tag dieser Faehigkeit. Leer = der WeaponTag der Waffe.
	 *
	 * Wofuer: GetCooldownTags() liefert sonst den WaffenTag, und den teilen sich ALLE
	 * Faehigkeiten derselben Waffe. Beide Granaten haengen am "Grenade Launcher" - die eine
	 * sperrte deshalb die andere mit, und beide zeigten dieselbe Restzeit. Mit einem eigenen
	 * Tag laufen die Abklingzeiten getrennt.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponModule|Cooldown")
	FGameplayTag AbilityCooldownTag;

	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const override;

	// ============================================================================================
	// LUX-ANPASSUNG (16.08.2026) — Waffe entscheidet ueber Bewegung beim Feuern.
	// Liest FWeaponData::bCanFireWhileMoving und setzt danach bStopMovementOnActivation,
	// BEVOR Super::ActivateAbility laeuft (dort wird das Flag ausgewertet).
	// Muss beim Uebernehmen ins Original-WeaponModule mitwandern.
	// ============================================================================================
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	/**
	 * Ob diese Faehigkeit die Bewegungsregel der WAFFE uebernimmt
	 * (FWeaponData::bCanFireWhileMoving -> bStopMovementOnActivation).
	 *
	 * An (Vorgabe) ist richtig fuer das Schiessen selbst: dort soll die Waffe entscheiden.
	 * AUS gehoert es fuer Faehigkeiten, die zwar von UShootAbility ERBEN (um an Waffe, Munition
	 * und Projektilkram zu kommen), aber kein Schuss sind - Wurf-Faehigkeiten zum Beispiel.
	 * Fuer die wurde das im Blueprint gesetzte bStopMovementOnActivation sonst bei JEDER
	 * Aktivierung ueberschrieben: BP_GranadeAbility_Lux hatte true stehen, bekam wegen
	 * Rifle.bCanFireWhileMoving == true aber false und liess den Helden weiterlaufen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bMovementRuleFromWeapon = true;
	// ===================== ENDE LUX-ANPASSUNG ===================================================

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	TSubclassOf<class UGameplayEffect> AmmoCostEffectClass;

	// ============================================================================================
	// Montages, wie sie BP_GranadeAbility_Lux benutzt - dort haengen sie aber als Blueprint-
	// Variablen in genau diesem einen Blueprint. Hier stehen sie an UShootAbility, damit sie in
	// JEDER abgeleiteten Faehigkeit im Detailpanel auswaehlbar sind, ohne dass ein Blueprint dafuer
	// eigene Variablen und Graph-Knoten braucht.
	//
	// Abgespielt wird ueber UGameplayAbilityBase::PlayMontageOnAvatar, also ueber GAS: die Montage
	// steht in RepAnimMontageInfo und wird an jeden Client repliziert, der die Einheit sieht.
	// Beide Montages teilen sich denselben Slot - die zweite loest die erste ab, genau so ist der
	// Wechsel vom Ziel- auf das Wurfbild gedacht.
	// ============================================================================================

	/** Beim Aktivieren gespielt: Zielen bzw. Ausholen. Leer lassen = kein Bild, Verhalten unveraendert. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	TObjectPtr<class UAnimMontage> WindupMontage;

	/** Zum Schuss bzw. Wurf selbst. Loest WindupMontage im selben Slot ab. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	TObjectPtr<class UAnimMontage> FireMontage;

	/**
	 * WindupMontage automatisch bei ActivateAbility starten. Aus, wenn das Blueprint den Zeitpunkt
	 * selbst bestimmen will - dann PlayWindupMontage von Hand rufen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	bool bAutoPlayWindupMontage = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.01"))
	float WindupMontagePlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.01"))
	float FireMontagePlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	FName WindupMontageStartSection = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	FName FireMontageStartSection = NAME_None;

	/** Ausblendzeit, wenn die Faehigkeit abgebrochen wird. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.0"))
	float ShootMontageBlendOutTime = 0.25f;

	/** Startet WindupMontage. ActivateAbility tut das bereits selbst, solange bAutoPlayWindupMontage an ist. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void PlayWindupMontage();

	/** Startet FireMontage - im Blueprint an die Stelle haengen, an der das Projektil entsteht. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void PlayFireMontage();

	/**
	 * Blendet aus, was diese Faehigkeit gestartet hat. Tut nichts, wenn sie keine Montage gestartet
	 * hat - CurrentMontageStop wuerde sonst eine fremde Animation der Einheit kappen. Bei einem
	 * Abbruch ruft EndAbility das von selbst.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StopShootMontage();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** True zwischen dem ersten Montage-Start dieser Aktivierung und dem Ende der Faehigkeit. */
	bool bShootMontageRunning = false;

	mutable FGameplayTagContainer TempCooldownTags;
};
