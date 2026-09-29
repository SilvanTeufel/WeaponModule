// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Abilities/ReloadAbility.h"
#include "Abilities/WeaponAttributeSet.h"
#include "Components/WeaponComponent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"

UReloadAbility::UReloadAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

float UReloadAbility::GetBaseReloadTime() const
{
	if (UWeaponComponent* WeaponComp = GetWeaponComponent())
	{
		return WeaponComp->GetCurrentWeaponData().ReloadTime;
	}
	return 0.f;
}

float UReloadAbility::GetReloadTime() const
{
	float ReloadTime = GetBaseReloadTime();
	if (UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet())
	{
		const float Mult = WeaponAttributes->GetReloadSpeedMultiplier();
		if (Mult > 0.f)
		{
			ReloadTime *= Mult;
		}
	}
	return ReloadTime;
}

bool UReloadAbility::CanReload() const
{
	const UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	return WeaponAttributes
		&& WeaponAttributes->GetAmountMagazines() > 0.0f
		&& WeaponAttributes->GetAmmo() < WeaponAttributes->GetMaxAmmo();
}

void UReloadAbility::PerformReload()
{
	UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();

	if (WeaponAttributes && WeaponAttributes->GetAmountMagazines() > 0 && WeaponAttributes->GetAmmo() < WeaponAttributes->GetMaxAmmo())
	{
		UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ReloadAbility: Starting reload. Magazines left: %f"), WeaponAttributes->GetAmountMagazines());

		// Marks the reload as actually carried out. EndAbility reads this to tell a finished reload
		// from one that was aborted, and blends the montage out only in the second case.
		bReloadCompleted = true;

		if (ReloadEffectClass)
		{
			FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ReloadEffectClass);
			if (SpecHandle.IsValid())
			{
				UWeaponComponent* WeaponComp = GetWeaponComponent();
				if (WeaponComp)
				{
					float Duration = WeaponComp->GetCurrentWeaponData().ReloadTime;
					if (WeaponAttributes->GetReloadSpeedMultiplier() > 0.0f)
					{
						Duration *= WeaponAttributes->GetReloadSpeedMultiplier();
					}

					if (SpecHandle.Data->Def && SpecHandle.Data->Def->DurationPolicy != EGameplayEffectDurationType::Instant)
					{
						SpecHandle.Data->SetDuration(Duration, true);
					}
				}

				ApplyGameplayEffectSpecToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, SpecHandle);
			}
		}
		else
		{
			// Fallback: Manually update attributes if no effect class provided
			UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] ReloadAbility: No ReloadEffectClass, performing manual attribute update."));
			WeaponAttributes->SetAttributeAmmo(WeaponAttributes->GetMaxAmmo());
			WeaponAttributes->SetAttributeAmountMagazines(WeaponAttributes->GetAmountMagazines() - 1);
		}
	}
	else
	{
		if (!WeaponAttributes)
		{
			UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] ReloadAbility: WeaponAttributeSet missing!"));
		}
		else if (WeaponAttributes->GetAmountMagazines() <= 0)
		{
			UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ReloadAbility: No magazines left!"));
		}
		else if (WeaponAttributes->GetAmmo() >= WeaponAttributes->GetMaxAmmo())
		{
			UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ReloadAbility: Ammo already full!"));
		}
	}
}

// ================================================================================================
// Reload montage. Runs through UGameplayAbilityBase::PlayMontageOnAvatar, the same helper the
// grenade ability in Lux uses (BP_GranadeAbility_Lux calls it from the Blueprint): the AbilitySystemComponent records the montage in RepAnimMontageInfo and
// replicates it, so every client that sees the unit plays it via OnRep_ReplicatedAnimMontage.
// Calling PlayAnimMontage on the character instead would stay local to the machine that ran it.
//
// The helper itself refuses on non-authority, so this is safe to reach on a client - a predicting
// client would otherwise start a second montage next to the replicated one.
// ================================================================================================
void UReloadAbility::StartReloadMontage()
{
	if (!ReloadMontage)
	{
		return;
	}

	float PlayRate = ReloadMontagePlayRate;
	if (bScaleMontageToReloadTime)
	{
		// GetReloadTime() already carries the talent multiplier, so the animation follows a
		// shortened reload instead of finishing early and leaving the unit standing still.
		const float TargetSeconds = GetReloadTime();
		const float MontageSeconds = ReloadMontage->GetPlayLength();
		if (TargetSeconds > KINDA_SMALL_NUMBER && MontageSeconds > KINDA_SMALL_NUMBER)
		{
			PlayRate = MontageSeconds / TargetSeconds;
		}
	}

	if (PlayRate < KINDA_SMALL_NUMBER)
	{
		PlayRate = 1.f;
	}

	const float StartedDuration = PlayMontageOnAvatar(ReloadMontage, PlayRate, ReloadMontageStartSection);
	bReloadMontageRunning = StartedDuration > 0.f;

	UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ReloadAbility: montage %s rate=%.2f duration=%.2f (reload time %.2f)"),
		bReloadMontageRunning ? TEXT("started") : TEXT("NOT started"),
		PlayRate, StartedDuration, GetReloadTime());
}

void UReloadAbility::StopReloadMontage()
{
	// Only stop what this ability started. StopMontageOnAvatar goes through CurrentMontageStop,
	// which ends whatever montage is current - without this guard an unrelated animation on the
	// same unit would be cut off.
	if (!bReloadMontageRunning)
	{
		return;
	}

	StopMontageOnAvatar(ReloadMontageBlendOutTime);
	bReloadMontageRunning = false;
}

void UReloadAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Blend out whenever the reload did NOT go through: a cancel, but also the Blueprint's own
	// early exit when the unit is already casting. bWasCancelled alone would miss that second case
	// and leave the animation running with nothing behind it.
	//
	// Only reaches anything if a montage was actually started - StopReloadMontage guards on that.
	if (!bReloadCompleted)
	{
		StopReloadMontage();
	}
	bReloadMontageRunning = false;
	bReloadCompleted = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
