// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/WeaponAbilityBase.h"
#include "SwitchWeaponAbility.generated.h"

/**
 * 
 */
UCLASS()
class WEAPONMODULE_API USwitchWeaponAbility : public UWeaponAbilityBase
{
	GENERATED_BODY()

public:
	USwitchWeaponAbility();

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void PerformSwitchWeapon();

	// ================================================================================================
	// Waffenwechsel-Montage - derselbe Weg wie beim Nachladen (UGameplayAbilityBase::PlayMontageOnAvatar).
	// Ueber das AbilitySystemComponent gespielt, damit GAS sie in RepAnimMontageInfo traegt und an
	// jeden Client repliziert, der die Einheit sieht. Ein eigener Multicast wuerde einmal feuern und
	// jeden verpassen, der spaeter dazukommt.
	// ================================================================================================

	/** Montage, die waehrend des Waffenwechsels laeuft. Leer lassen = stiller Wechsel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	TObjectPtr<class UAnimMontage> SwitchWeaponMontage;

	/** Die Montage auf die Wechseldauer strecken statt mit SwitchWeaponMontagePlayRate zu spielen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	bool bScaleMontageToSwitchTime = true;

	/** Dauer des Wechsels in Sekunden - auch die Zielzeit, auf die die Montage gestreckt wird. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.05"))
	float SwitchWeaponTime = 0.8f;

	/** Abspielrate, wenn bScaleMontageToSwitchTime aus ist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.01"))
	float SwitchWeaponMontagePlayRate = 1.f;

	/** Startabschnitt. NAME_None spielt die Montage von vorn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage")
	FName SwitchWeaponMontageStartSection = NAME_None;

	/** Ausblendzeit, wenn der Wechsel abgebrochen wird. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Montage", meta = (ClampMin = "0.0"))
	float SwitchWeaponMontageBlendOutTime = 0.25f;

	/**
	 * Startet SwitchWeaponMontage auf der Einheit, repliziert an alle Beobachter.
	 *
	 * Gehoert in EventActivateAbility - also an den ANFANG des Wechsels. Aus dem Abschlusspfad
	 * gestartet liefe sie erst, wenn der Wechsel schon vorbei ist.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StartSwitchWeaponMontage();

	/** Blendet die Wechsel-Montage vorzeitig aus; tut nichts, wenn diese Faehigkeit keine gestartet hat. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	void StopSwitchWeaponMontage();

	/** Dauer des Wechsels - fuer den Cast-Timer im Blueprint. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetSwitchWeaponTime() const { return SwitchWeaponTime; }

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** Nur wahr, wenn DIESE Faehigkeit eine Montage gestartet hat. */
	bool bSwitchMontageRunning = false;
};
