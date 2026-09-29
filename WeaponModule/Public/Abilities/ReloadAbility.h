// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/WeaponAbilityBase.h"
#include "ReloadAbility.generated.h"

/**
 * 
 */
UCLASS()
class WEAPONMODULE_API UReloadAbility : public UWeaponAbilityBase
{
	GENERATED_BODY()

public:
	UReloadAbility();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void PerformReload();

	/**
	 * Genau die Bedingung, unter der PerformReload wirklich etwas tut: es ist ein Magazin uebrig
	 * UND das aktuelle ist nicht schon voll. Gedacht als Vorabpruefung im Blueprint, damit die
	 * Einheit gar nicht erst in den Casting-Zustand wechselt und die Nachladezeit fuer nichts
	 * absitzt.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool CanReload() const;

	/** Base reload time of the current weapon (FWeaponData.ReloadTime), without the speed multiplier. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetBaseReloadTime() const;

	/** Effective reload time = base ReloadTime * ReloadSpeedMultiplier — matches the duration PerformReload applies. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetReloadTime() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	TSubclassOf<class UGameplayEffect> ReloadEffectClass;

	// ================================================================================================
	// Reload montage - same route as the grenade ability in Lux (UGameplayAbilityBase::PlayMontageOnAvatar).
	// Played through the AbilitySystemComponent, so GAS carries it in RepAnimMontageInfo and replicates
	// it to every client that sees the unit. A hand-rolled multicast would fire once and catch nobody
	// who joins later; the GAS route is state, not an event.
	// ================================================================================================

	/** Montage played on the unit while it reloads. Leave empty to keep reloading silent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	TObjectPtr<class UAnimMontage> ReloadMontage;

	/**
	 * Stretch the montage over the effective reload time (GetReloadTime()) instead of playing it at
	 * ReloadMontagePlayRate. Keeps the animation in step when a talent shortens the reload.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	bool bScaleMontageToReloadTime = true;

	/** Play rate used when bScaleMontageToReloadTime is off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.01"))
	float ReloadMontagePlayRate = 1.f;

	/** Section to start on. NAME_None plays the montage from its beginning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	FName ReloadMontageStartSection = NAME_None;

	/** Blend-out time used when the reload is interrupted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.0"))
	float ReloadMontageBlendOutTime = 0.25f;

	/**
	 * Starts ReloadMontage on the unit, replicated to every client that sees it.
	 *
	 * Call this from EventActivateAbility. NOT from the cast-complete path: PerformReload runs from
	 * EventOnAbilityCastComplete, i.e. at the END of the reload, and a montage started there would
	 * play once the reload was already over. Started on activation it covers the casting window -
	 * which is exactly the span bScaleMontageToReloadTime stretches it to.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StartReloadMontage();

	/**
	 * Blends the reload montage out early. Does nothing if this ability did not start a montage - it
	 * would otherwise cut off whatever else is playing on the unit. EndAbility calls this by itself
	 * when the reload was aborted, so the Blueprint only needs it for an early exit of its own.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StopReloadMontage();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** True between the montage start on activation and the end of the ability. */
	bool bReloadMontageRunning = false;

	/** Set by PerformReload. Tells a finished reload from one that was aborted. */
	bool bReloadCompleted = false;
};
