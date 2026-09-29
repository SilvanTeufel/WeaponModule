// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Abilities/ShootAbility.h"
#include "Abilities/WeaponAttributeSet.h"
#include "Characters/Unit/UnitBase.h"
#include "Characters/Unit/AbilityUnit.h"
#include "AbilitySystemComponent.h"
#include "MassEntityTypes.h"
#include "Actors/Projectile.h"
#include "Components/WeaponComponent.h"
#include "Controller/PlayerController/ControllerBase.h"
#include "Engine/World.h"
#include "UI/NoAmmoWarningWidget.h"
#include "Animation/AnimMontage.h"

UShootAbility::UShootAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// Schiessen ist KEIN Cast: die Faehigkeit feuert auf einem Timer und endet erst beim Loslassen.
	// Mit bUseCastingFallbackProcessor zwingt UGameplayAbilityBase::ActivateAbility die Einheit in
	// den Casting-Zustand, und AGASUnit::EnforceCastingInvariant zieht sie alle 0,5 s dorthin
	// zurueck, solange die Ability laeuft. Die Einheit steht dann die ganze Feuerdauer in Casting -
	// und Casting sperrt die Bewegung, auch wenn FWeaponData::bCanFireWhileMoving gesetzt ist.
	// Genau das ist am 21.08.2026 passiert (Prologue-Schiff liess sich beim Schiessen nicht mehr
	// bewegen). Hier explizit gesetzt, damit der richtige Wert nicht von einem Kind-Blueprint
	// abhaengt.
	bUseCastingFallbackProcessor = false;
}

// ================================================================================================
// LUX-ANPASSUNG (16.08.2026) — pro Waffe entscheiden, ob im Laufen gefeuert werden darf.
// Die Basisklasse haelt die Einheit an, wenn bStopMovementOnActivation gesetzt ist
// (UGameplayAbilityBase::ActivateAbility). Bisher war das eine feste Eigenschaft der
// FAEHIGKEIT - damit galt fuer jede Waffe dasselbe. Jetzt entscheidet die WAFFE:
// FWeaponData::bCanFireWhileMoving. Das Flag wird hier VOR dem Super-Aufruf uebertragen,
// weil Super es unmittelbar auswertet.
// ================================================================================================
void UShootAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
                                    const FGameplayEventData* TriggerEventData)
{
	// LUX-ANPASSUNG (28.08.2026) - nur noch fuer Faehigkeiten, die wirklich die Waffe abfeuern.
	// Silvan: "Ich kann mich immer noch bewegen waehrend die GranatenAbility aktiv ist."
	// Ursache: BP_GranadeAbility_Lux ERBT von UShootAbility (wegen Waffe/Munition/Projektil), ist
	// aber kein Schuss. Die Zuweisung unten hat sein im Blueprint gesetztes
	// bStopMovementOnActivation=true bei jeder Aktivierung auf false gezogen, weil die getragene
	// Waffe (Rifle) bCanFireWhileMoving=true hat - die Bewegungssperre konnte also nie greifen.
	// bMovementRuleFromWeapon steht standardmaessig an, bestehendes Schiessverhalten bleibt gleich.
	if (bMovementRuleFromWeapon)
	{
		if (UWeaponComponent* WeaponComp = GetWeaponComponent())
		{
			const FWeaponData& Data = WeaponComp->GetCurrentWeaponData();
			bStopMovementOnActivation = !Data.bCanFireWhileMoving;
		}
	}

	// Verbose, nicht Log: das feuert bei jedem Schuss-Auslösen. Zum Nachsehen, welcher Wert
	// wirklich gilt: LogTemp auf Verbose stellen (Konsole: "log LogTemp Verbose").
	UE_LOG(LogTemp, Verbose, TEXT("[BewegungsRegel] %s WaffenRegel=%d StopBewegung=%d"),
		*GetClass()->GetName(), bMovementRuleFromWeapon ? 1 : 0, bStopMovementOnActivation ? 1 : 0);

	// ============================================================================================
	// Bei leerem Magazin nicht in Schussrichtung drehen (22.08.2026)
	//
	// Ohne Munition bricht die Faehigkeit sofort wieder ab und wird beim naechsten Tastendruck
	// erneut gestartet. Wer sich dabei vorwaerts bewegt, sieht ein Zittern: die Einheit wird im
	// Wechsel zur Maus gedreht und wieder freigegeben. Deshalb wird das Drehen hier abgeschaltet,
	// solange kein Schuss im Magazin ist.
	//
	// Wie bStopMovementOnActivation oben muss das VOR dem Super-Aufruf stehen - dort wird das
	// Flag ausgewertet und der Mass-Tag gesetzt.
	//
	// Die Vorgabe aus dem Blueprint wird einmalig gesichert, damit sie nach dem Nachladen
	// unveraendert zurueckkehrt.
	// ============================================================================================
	if (!bRotateVorgabeGesichert)
	{
		bRotateUnitsToMouseVorgabe = bRotateUnitsToMouse;
		bRotateVorgabeGesichert = true;
	}
	bRotateUnitsToMouse = bRotateUnitsToMouseVorgabe && HasAmmo();

	WarnIfOutOfAmmo();

	// Vor Super, damit das Zielbild schon steht, wenn das Blueprint seine Arbeit aufnimmt.
	// Ohne gesetzte WindupMontage passiert hier nichts - bestehendes Verhalten bleibt gleich.
	bShootMontageRunning = false;
	if (bAutoPlayWindupMontage)
	{
		PlayWindupMontage();
	}

	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

bool UShootAbility::HasAmmo() const
{
	const UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	return WeaponAttributes && WeaponAttributes->GetAmmo() >= 1.0f;
}
// ===================== ENDE LUX-ANPASSUNG =======================================================

// ================================================================================================
// Warnung bei leerem Magazin.
//
// Bewusst rein zusaetzlich: die Faehigkeit wird NICHT abgebrochen. Was bei leerem Magazin
// passiert (nachladen, nichts tun), entscheidet weiterhin der Blueprint - hier kommt nur die
// Rueckmeldung an den Spieler dazu. Beschraenkt auf die Kamera-Einheit des lokalen Spielers:
// bei KI- oder fremden Einheiten waere eine Bildschirmwarnung sinnlos.
// ================================================================================================
void UShootAbility::WarnIfOutOfAmmo()
{
	const UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	if (!WeaponAttributes || WeaponAttributes->GetAmmo() >= 1.0f)
	{
		return;
	}

	const AActor* Avatar = GetAvatarActorFromActorInfo();
	const UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const AControllerBase* Controller = Cast<AControllerBase>(It->Get());
		if (Controller && Controller->IsLocalController() && Controller->CameraUnitWithTag == Avatar)
		{
			UNoAmmoWarningWidget::ShowForLocalPlayer(Avatar);
			return;
		}
	}
}

bool UShootAbility::GetShootInfo(TSubclassOf<class AProjectile>& OutProjectileClass, FWeaponData& OutWeaponData, float& OutExtraDamage, int32& OutMaxPiercedTargets, TSubclassOf<class UGameplayEffect>& OutSelectedEffect, TSubclassOf<class UGameplayEffect>& OutSelectedEffect2, TSubclassOf<class UGameplayEffect>& OutSelectedEffect3)
{
	UWeaponComponent* WeaponComp = GetWeaponComponent();
	if (!WeaponComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] ShootAbility: WeaponComponent missing!"));
		return false;
	}

	WeaponComp->SaveAttributesToWeapon(WeaponComp->CurrentWeaponIndex);
	OutWeaponData = WeaponComp->GetCurrentWeaponData();
	OutProjectileClass = OutWeaponData.ProjectileClass;
	OutExtraDamage = 0.f;
	OutMaxPiercedTargets = 1;
	OutSelectedEffect = nullptr;
	OutSelectedEffect2 = nullptr;
	OutSelectedEffect3 = nullptr;

	UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	if (WeaponAttributes)
	{
		int32 Index1 = FMath::FloorToInt(WeaponAttributes->GetSelectedEffectIndex());
		int32 Index2 = FMath::FloorToInt(WeaponAttributes->GetSelectedEffectIndex2());
		int32 Index3 = FMath::FloorToInt(WeaponAttributes->GetSelectedEffectIndex3());

		if (Index1 != -1 && OutWeaponData.EffectTalents.IsValidIndex(Index1))
			OutSelectedEffect = OutWeaponData.EffectTalents[Index1];

		if (Index2 != -1 && OutWeaponData.EffectTalents.IsValidIndex(Index2))
			OutSelectedEffect2 = OutWeaponData.EffectTalents[Index2];

		if (Index3 != -1 && OutWeaponData.EffectTalents.IsValidIndex(Index3))
			OutSelectedEffect3 = OutWeaponData.EffectTalents[Index3];
	}

	UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: GetShootInfo for WeaponTag: %s, Projectile: %s"), 
		*OutWeaponData.WeaponTag.ToString(), OutProjectileClass ? *OutProjectileClass->GetName() : TEXT("NULL"));

	float CalculatedDamage = OutWeaponData.BaseDamage;
	if (WeaponAttributes)
	{
		CalculatedDamage = OutWeaponData.BaseDamage * WeaponAttributes->GetDamageMultiplier();
		OutMaxPiercedTargets = 1 + FMath::FloorToInt(WeaponAttributes->GetPierceExtraCount());
		OutWeaponData.FireRate *= WeaponAttributes->GetFireRateMultiplier();
	}

	if (OutProjectileClass)
	{
		if (const AProjectile* ProjectileCDO = OutProjectileClass->GetDefaultObject<AProjectile>())
		{
			OutExtraDamage = CalculatedDamage - ProjectileCDO->Damage;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: Calculated - FinalDamage: %.2f (Extra: %.2f), Pierce: %d"), 
		CalculatedDamage, OutExtraDamage, OutMaxPiercedTargets);

	return true;
}

bool UShootAbility::GetEffectAreaInfo(int32 Index, FEffectAreaInfo& OutAreaInfo)
{
	UWeaponComponent* WeaponComp = GetWeaponComponent();
	if (!WeaponComp) return false;

	if (WeaponComp->EffectAreas.IsValidIndex(Index))
	{
		FEffectAreaData& AreaData = WeaponComp->EffectAreas[Index];
		OutAreaInfo.Radius = AreaData.BaseRadius + (AreaData.RadiusInvestments * 50.f);
		OutAreaInfo.Damage = AreaData.BaseDamage + (AreaData.DamageInvestments * 5.f);
		OutAreaInfo.Amount = AreaData.Amount;

		if (AreaData.SelectedTalentIndices.IsValidIndex(0))
		{
			int32 TIndex = AreaData.SelectedTalentIndices[0];
			if (AreaData.PossibleEffects.IsValidIndex(TIndex))
				OutAreaInfo.Effect1 = AreaData.PossibleEffects[TIndex];
		}

		if (AreaData.SelectedTalentIndices.IsValidIndex(1))
		{
			int32 TIndex = AreaData.SelectedTalentIndices[1];
			if (AreaData.PossibleEffects.IsValidIndex(TIndex))
				OutAreaInfo.Effect2 = AreaData.PossibleEffects[TIndex];
		}

		if (AreaData.SelectedTalentIndices.IsValidIndex(2))
		{
			int32 TIndex = AreaData.SelectedTalentIndices[2];
			if (AreaData.PossibleEffects.IsValidIndex(TIndex))
				OutAreaInfo.Effect3 = AreaData.PossibleEffects[TIndex];
		}
		return true;
	}
	return false;
}

void UShootAbility::ApplyGlobalCooldown()
{
	UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: ApplyGlobalCooldown called manually."));
	ApplyCooldown(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
}

void UShootAbility::ModifyAmmo(float Amount)
{
	UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	if (WeaponAttributes)
	{
		float NewAmmo = WeaponAttributes->GetAmmo() + Amount;
		WeaponAttributes->SetAttributeAmmo(NewAmmo);
		UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: Modified Ammo by %.1f. New Ammo: %.1f"), Amount, NewAmmo);

		if (UWeaponComponent* WeaponComp = GetWeaponComponent())
		{
			WeaponComp->SaveAttributesToWeapon(WeaponComp->CurrentWeaponIndex);
		}
	}
}

void UShootAbility::ReduceEffectAreaAmount(int32 Index, float AmountToReduce)
{
	if (UWeaponComponent* WeaponComp = GetWeaponComponent())
	{
		if (WeaponComp->EffectAreas.IsValidIndex(Index))
		{
			WeaponComp->EffectAreas[Index].Amount = FMath::Max(0.0f, WeaponComp->EffectAreas[Index].Amount - AmountToReduce);
		}
	}
}


int32 UShootAbility::GetProjectileCount() const
{
	UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
	if (WeaponAttributes)
	{
		return 1 + FMath::FloorToInt(WeaponAttributes->GetProjectileExtraCount());
	}
	return 1;
}

UGameplayEffect* UShootAbility::GetCooldownGameplayEffect() const
{
	return CooldownGameplayEffectClass ? CooldownGameplayEffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
}

void UShootAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	UGameplayEffect* CooldownGE = GetCooldownGameplayEffect();
	if (CooldownGE && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(CooldownGameplayEffectClass, GetAbilityLevel());
		
		if (SpecHandle.IsValid())
		{
			UWeaponComponent* WeaponComp = GetWeaponComponent();
			if (WeaponComp)
			{
				const FWeaponData& Data = WeaponComp->GetCurrentWeaponData();
				// Eigene Abklingzeit der Faehigkeit geht vor der Waffenzeit. Siehe
				// AbilityCooldownOverrideSeconds in der .h.
				float Duration = (AbilityCooldownOverrideSeconds > 0.f)
					? AbilityCooldownOverrideSeconds
					: Data.CooldownTime;

				UWeaponAttributeSet* WeaponAttributes = GetWeaponAttributeSet();
				if (WeaponAttributes)
				{
					Duration *= WeaponAttributes->GetCooldownMultiplier();
				}
				
				// Eigener Tag der Faehigkeit geht vor dem WaffenTag - siehe AbilityCooldownTag.
				const FGameplayTag EffectiveCooldownTag =
					AbilityCooldownTag.IsValid() ? AbilityCooldownTag : Data.WeaponTag;
				if (EffectiveCooldownTag.IsValid())
				{
					SpecHandle.Data->DynamicGrantedTags.AddTag(EffectiveCooldownTag);
				}

				if (SpecHandle.Data->Def && SpecHandle.Data->Def->DurationPolicy != EGameplayEffectDurationType::Instant)
				{
					SpecHandle.Data->SetDuration(Duration, true);
				}
				
				UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: Applying Cooldown. Weapon: %s, Duration: %.2fs"), 
					*WeaponComp->GetCurrentWeaponData().WeaponTag.ToString(), Duration);

				FActiveGameplayEffectHandle AppliedHandle = ActorInfo->AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
				
				if (AppliedHandle.IsValid())
				{
					// Optional: Log the actual duration from the active effect to verify
					const FActiveGameplayEffect* ActiveGE = ActorInfo->AbilitySystemComponent->GetActiveGameplayEffect(AppliedHandle);
					if (ActiveGE)
					{
						UE_LOG(LogTemp, Log, TEXT("[WeaponModule] ShootAbility: Successfully applied Active GE with Duration: %.2fs"), ActiveGE->GetDuration());
					}
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] ShootAbility: ApplyCooldown - WeaponComponent missing!"));
				ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] ShootAbility: ApplyCooldown - No Cooldown GE or ASC found."));
	}
}

void UShootAbility::GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, float& TimeRemaining, float& Duration) const
{
	TimeRemaining = 0.f;
	Duration = 0.f;

	if (!ActorInfo || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		return;
	}

	UAbilitySystemComponent* const ASC = ActorInfo->AbilitySystemComponent.Get();
	AActor* AvatarActor = ActorInfo->AvatarActor.Get();
	UWeaponComponent* WeaponComp = AvatarActor ? AvatarActor->FindComponentByClass<UWeaponComponent>() : nullptr;

	if (ASC && WeaponComp)
	{
		const FWeaponData& Data = WeaponComp->GetCurrentWeaponData();
		// Muss dieselbe Quelle benutzen wie ApplyCooldown, sonst zeigt das HUD eine andere
		// Zahl an, als tatsaechlich laeuft.
		Duration = (AbilityCooldownOverrideSeconds > 0.f)
			? AbilityCooldownOverrideSeconds
			: Data.CooldownTime;

		UWeaponAttributeSet* WeaponAttributes = const_cast<UWeaponAttributeSet*>(ASC->GetSet<UWeaponAttributeSet>());
		if (WeaponAttributes)
		{
			Duration *= WeaponAttributes->GetCooldownMultiplier();
		}

		// Muss denselben Tag abfragen, den ApplyCooldown vergeben hat.
		FGameplayTag WeaponTag = AbilityCooldownTag.IsValid() ? AbilityCooldownTag : Data.WeaponTag;
		if (WeaponTag.IsValid())
		{
			// Wir suchen gezielt nach Effekten, die das Tag dieser spezifischen Waffe haben
			FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(WeaponTag));
			TArray<float> TimesRemaining = ASC->GetActiveEffectsTimeRemaining(Query);

			for (float T : TimesRemaining)
			{
				if (T > TimeRemaining) TimeRemaining = T;
			}
		}

		UE_LOG(LogTemp, Verbose, TEXT("[WeaponModule] ShootAbility: Querying Cooldown for %s. Remaining: %.2fs"), 
			*WeaponTag.ToString(), TimeRemaining);
	}
	else
	{
		Super::GetCooldownTimeRemainingAndDuration(Handle, ActorInfo, TimeRemaining, Duration);
	}
}

const FGameplayTagContainer* UShootAbility::GetCooldownTags() const
{
	TempCooldownTags.Reset();
	if (IsInstantiated())
	{
		// Eigener Tag zuerst: nur so sperren zwei Faehigkeiten derselben Waffe getrennt.
		if (AbilityCooldownTag.IsValid())
		{
			TempCooldownTags.AddTag(AbilityCooldownTag);
			return &TempCooldownTags;
		}
		if (UWeaponComponent* WeaponComp = GetWeaponComponent())
		{
			FGameplayTag WeaponTag = WeaponComp->GetCurrentWeaponData().WeaponTag;
			if (WeaponTag.IsValid())
			{
				TempCooldownTags.AddTag(WeaponTag);
				return &TempCooldownTags; // NUR das Waffentag zurückgeben, Super ignorieren
			}
		}
	}
	return Super::GetCooldownTags();
}

bool UShootAbility::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		AActor* AvatarActor = ActorInfo->AvatarActor.Get();
		UWeaponComponent* WeaponComp = AvatarActor ? AvatarActor->FindComponentByClass<UWeaponComponent>() : nullptr;
		
		if (WeaponComp)
		{
			FGameplayTag WeaponTag = WeaponComp->GetCurrentWeaponData().WeaponTag;
			if (WeaponTag.IsValid())
			{
				bool bHasTag = ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(WeaponTag);
				
				// Debug Log für den Cooldown-Status
				UE_LOG(LogTemp, Log, TEXT("[WeaponModule] CheckCooldown: Waffe %s, Cooldown aktiv: %s"), 
					*WeaponTag.ToString(), bHasTag ? TEXT("JA") : TEXT("NEIN"));
				
				return !bHasTag; // Erlaubt Aktivierung, wenn das Tag NICHT vorhanden ist
			}
		}
	}
	return Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags);
}

void UShootAbility::SynchronizeContinuousCooldown()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	UWeaponComponent* WeaponComp = GetWeaponComponent();
	
	if (ASC && WeaponComp)
	{
		FGameplayTag WeaponTag = WeaponComp->GetCurrentWeaponData().WeaponTag;
		if (WeaponTag.IsValid())
		{
			// Prüfen, wie viel Restzeit der GAS-Cooldown für diese spezifische Waffe noch hat
			FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(WeaponTag));
			TArray<float> TimesRemaining = ASC->GetActiveEffectsTimeRemaining(Query);
			
			float MaxTimeRemaining = 0.f;
			for (float T : TimesRemaining) if (T > MaxTimeRemaining) MaxTimeRemaining = T;

			if (AAbilityUnit* Unit = Cast<AAbilityUnit>(GetAvatarActorFromActorInfo()))
			{
				// Wir manipulieren ActivationStartTime so, dass die interne Prüfung in GameplayAbilityBase
				// exakt die verbleibende Zeit des GAS-Cooldowns berücksichtigt.
				float ContinuousDuration = Unit->ContinuousAttackDuration;
				ActivationStartTime = GetWorld()->GetTimeSeconds() - (ContinuousDuration - MaxTimeRemaining);
			}
		}
	}
}

// ================================================================================================
// Montages fuer Schuss- und Wurf-Faehigkeiten.
//
// Der Weg ist derselbe wie beim Nachladen und bei der GranatenAbility in Lux:
// UGameplayAbilityBase::PlayMontageOnAvatar spielt ueber den AbilitySystemComponent, GAS traegt
// die Montage in RepAnimMontageInfo ein und repliziert sie an jeden Client, der die Einheit sieht.
// PlayAnimMontage am Character bliebe rein lokal, ein eigener Multicast waere ein Ereignis statt
// eines Zustands und wuerde spaeter dazukommende Clients nicht erreichen.
//
// Beide Montages laufen im selben Slot, die zweite loest die erste also ab - das ist der Wechsel
// vom Ziel- auf das Wurfbild und braucht kein Stoppen dazwischen.
// ================================================================================================
void UShootAbility::PlayWindupMontage()
{
	if (!WindupMontage)
	{
		return;
	}
	const float Dauer = PlayMontageOnAvatar(WindupMontage, WindupMontagePlayRate, WindupMontageStartSection);
	bShootMontageRunning = bShootMontageRunning || Dauer > 0.f;
}

void UShootAbility::PlayFireMontage()
{
	if (!FireMontage)
	{
		return;
	}
	const float Dauer = PlayMontageOnAvatar(FireMontage, FireMontagePlayRate, FireMontageStartSection);
	bShootMontageRunning = bShootMontageRunning || Dauer > 0.f;
}

void UShootAbility::StopShootMontage()
{
	// Nur abbrechen, was diese Faehigkeit selbst gestartet hat: StopMontageOnAvatar geht ueber
	// CurrentMontageStop und wuerde sonst eine beliebige andere Animation der Einheit kappen.
	if (!bShootMontageRunning)
	{
		return;
	}
	StopMontageOnAvatar(ShootMontageBlendOutTime);
	bShootMontageRunning = false;
}

void UShootAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Nur beim Abbruch ausblenden. Bei einem regulaeren Ende ist das Wurf- bzw. Schussbild
	// entweder durch, oder das Blueprint beendet die Faehigkeit direkt nach dem Ausloesen -
	// dann wuerde ein Ausblenden hier die Animation in dem Moment kappen, in dem sie beginnt.
	if (bWasCancelled)
	{
		StopShootMontage();
	}
	bShootMontageRunning = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
