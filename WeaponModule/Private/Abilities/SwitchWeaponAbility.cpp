// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Abilities/SwitchWeaponAbility.h"
#include "Components/WeaponComponent.h"
#include "Animation/AnimMontage.h"

USwitchWeaponAbility::USwitchWeaponAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void USwitchWeaponAbility::PerformSwitchWeapon()
{
	UWeaponComponent* WeaponComp = GetWeaponComponent();

	if (WeaponComp && WeaponComp->AvailableWeapons.Num() > 1)
	{
		int32 NextIndex = (WeaponComp->CurrentWeaponIndex + 1) % WeaponComp->AvailableWeapons.Num();
		UE_LOG(LogTemp, Log, TEXT("[WeaponModule] SwitchWeaponAbility: Switching to weapon index %d"), NextIndex);
		WeaponComp->Server_SwitchWeapon(NextIndex);
	}
	else
	{
		if (!WeaponComp)
		{
			UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] SwitchWeaponAbility: WeaponComponent not found!"));
		}
		else if (WeaponComp->AvailableWeapons.Num() <= 1)
		{
			UE_LOG(LogTemp, Log, TEXT("[WeaponModule] SwitchWeaponAbility: Not enough weapons to switch (%d)"), WeaponComp->AvailableWeapons.Num());
		}
	}
}

void USwitchWeaponAbility::StartSwitchWeaponMontage()
{
	if (!SwitchWeaponMontage)
	{
		return;
	}

	float PlayRate = SwitchWeaponMontagePlayRate;
	if (bScaleMontageToSwitchTime)
	{
		// Die Montage soll genau die Wechselzeit fuellen - sonst steht die Einheit am Ende
		// noch da und haelt die alte Pose.
		const float MontageSeconds = SwitchWeaponMontage->GetPlayLength();
		if (SwitchWeaponTime > KINDA_SMALL_NUMBER && MontageSeconds > KINDA_SMALL_NUMBER)
		{
			PlayRate = MontageSeconds / SwitchWeaponTime;
		}
	}
	if (PlayRate < KINDA_SMALL_NUMBER)
	{
		PlayRate = 1.f;
	}

	const float StartedDuration =
		PlayMontageOnAvatar(SwitchWeaponMontage, PlayRate, SwitchWeaponMontageStartSection);
	bSwitchMontageRunning = StartedDuration > 0.f;

	UE_LOG(LogTemp, Log,
		TEXT("[WeaponModule] SwitchWeaponAbility: Montage %s Rate=%.2f Dauer=%.2f (Wechselzeit %.2f)"),
		bSwitchMontageRunning ? TEXT("gestartet") : TEXT("NICHT gestartet"),
		PlayRate, StartedDuration, SwitchWeaponTime);
}

void USwitchWeaponAbility::StopSwitchWeaponMontage()
{
	if (!bSwitchMontageRunning)
	{
		// Nicht blind ausblenden: sonst schneidet ein abgebrochener Wechsel eine fremde
		// Montage ab, die gerade auf derselben Einheit laeuft.
		return;
	}
	StopMontageOnAvatar(SwitchWeaponMontageBlendOutTime);
	bSwitchMontageRunning = false;
}

void USwitchWeaponAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo,
                                      const FGameplayAbilityActivationInfo ActivationInfo,
                                      bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bWasCancelled)
	{
		StopSwitchWeaponMontage();
	}
	bSwitchMontageRunning = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
