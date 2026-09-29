// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "Abilities/PotionAbility.h"
#include "Core/RTSDateiMessung.h"
#include "Components/WeaponComponent.h"
#include "Characters/Unit/UnitBase.h"
#include "GAS/AttributeSetBase.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"

UPotionAbility::UPotionAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	// A potion should not root the unit like a cast ability.
	bStopMovementOnActivation = false;
}

namespace
{
	/**
	 * DIAGNOSE (25.09.2026): warum ein Trank nichts auffuellt.
	 *
	 * UPotionAbility hat sechs Stellen, an denen es still aufhoert - keine davon sagte bisher
	 * etwas. Der Nutzer meldet "loest aus, fuellt aber nichts auf"; genau diese Unterscheidung
	 * (ausgeloest / abgebrochen / aufgefuellt) ist ohne diese Zeilen nicht zu treffen.
	 *
	 * Ueber RTSDateiMessung statt UE_LOG, weil im Shipping geprueft wird und UE_LOG dort
	 * wegkompiliert ist. Laeuft nur bei einem Trankeinsatz, also selten.
	 */
	void TrankMeldung(const UObject* WeltKontext, const TCHAR* Vorgang, const FString& Detail)
	{
		const UWorld* Welt = WeltKontext ? WeltKontext->GetWorld() : nullptr;
		RTSDateiMessung::Schreibe(TEXT("AbilityDiag.csv"), FString::Printf(
			TEXT("%.2f;Trank;;;%s;%s;"),
			Welt ? Welt->GetTimeSeconds() : -1.f, Vorgang, *Detail));
	}
}

bool UPotionAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	if (bConsumePotionCharge)
	{
		// Resolve from the passed ActorInfo (valid even for a CDO-time check) rather than the instance avatar.
		UWeaponComponent* WC = nullptr;
		if (ActorInfo && ActorInfo->AvatarActor.IsValid())
		{
			WC = ActorInfo->AvatarActor->FindComponentByClass<UWeaponComponent>();
		}
		if (!WC)
		{
			TrankMeldung(GetAvatarActorFromActorInfo(), TEXT("CanActivate NEIN"),
				TEXT("keine WeaponComponent am Traeger"));
			return false;
		}
		const int32 Count = (PotionKind == EPotionKind::Health) ? WC->GetHealPotions() : WC->GetManaPotions();
		if (Count <= 0)
		{
			TrankMeldung(GetAvatarActorFromActorInfo(), TEXT("CanActivate NEIN"),
				FString::Printf(TEXT("keine Ladung (Art=%d, Bestand=%d)"), (int32)PotionKind, Count));
			return false;
		}
	}
	return true;
}

void UPotionAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	const bool bAuthority = ActorInfo && ActorInfo->IsNetAuthority();

	// Apply FIRST on the authority so a no-op (no charge / no restore possible) does not spend the mana
	// cost or trigger the cooldown - cancel instead so nothing is wasted.
	if (bAuthority)
	{
		if (!ConsumeAndApply())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, /*bWasCancelled=*/true);
			return;
		}
	}

	// Commit cost (base ManaCost via ApplyCost) + cooldown (CooldownGameplayEffectClass, if set).
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (bAuthority)
	{
		OnPotionApplied(); // authority-side hook (server logic / listen-server host FX)
		// The ability instance only exists on the authority, so route cross-client cosmetics through the
		// replicated WeaponComponent multicast.
		if (UWeaponComponent* WC = GetWeaponComponent())
		{
			WC->Multicast_PlayPotionFX(PotionKind == EPotionKind::Health);
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, /*bWasCancelled=*/false);
}

bool UPotionAbility::ConsumeAndApply()
{
	AUnitBase* Unit = Cast<AUnitBase>(GetAvatarActorFromActorInfo());
	if (!Unit)
	{
		TrankMeldung(GetAvatarActorFromActorInfo(), TEXT("Anwenden NEIN"), TEXT("Traeger ist keine AUnitBase"));
		return false;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const UAttributeSetBase* AS = ASC ? ASC->GetSet<UAttributeSetBase>() : nullptr;

	const bool bHealViaGE = (PotionKind == EPotionKind::Health && HealEffectClass != nullptr);

	// Build/validate the heal effect BEFORE consuming a charge so a misconfigured GE never wastes a potion.
	FGameplayEffectSpecHandle SpecHandle;
	if (bHealViaGE)
	{
		SpecHandle = MakeOutgoingGameplayEffectSpec(HealEffectClass);
		if (!SpecHandle.IsValid())
		{
			return false;
		}
	}
	else if (!AS)
	{
		TrankMeldung(Unit, TEXT("Anwenden NEIN"), TEXT("kein UAttributeSetBase - direkter Weg nicht moeglich"));
		return false; // direct restore needs the attribute set
	}

	if (bConsumePotionCharge)
	{
		UWeaponComponent* WC = GetWeaponComponent();
		if (!WC)
		{
			TrankMeldung(Unit, TEXT("Anwenden NEIN"), TEXT("GetWeaponComponent lieferte nichts"));
			return false;
		}
		const bool bConsumed = (PotionKind == EPotionKind::Health) ? WC->ConsumeHealPotion() : WC->ConsumeManaPotion();
		if (!bConsumed)
		{
			TrankMeldung(Unit, TEXT("Anwenden NEIN"), TEXT("Ladung liess sich nicht abbuchen"));
			return false;
		}
	}

	if (PotionKind == EPotionKind::Health)
	{
		if (bHealViaGE)
		{
			ApplyGameplayEffectSpecToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, SpecHandle);
		}
		else
		{
			const float Vorher = AS->GetHealth();
			const float NewHealth = (RestoreAmount > 0.f) ? FMath::Min(Vorher + RestoreAmount, AS->GetMaxHealth()) : AS->GetMaxHealth();
			Unit->SetHealth(NewHealth);
			TrankMeldung(Unit, TEXT("Heilung"), FString::Printf(
				TEXT("Leben %.0f -> %.0f (gewuenscht %.0f, Max %.0f, Betrag %.0f)"),
				Vorher, AS->GetHealth(), NewHealth, AS->GetMaxHealth(), RestoreAmount));
		}
	}
	else // Mana
	{
		const float VorherMana = AS->GetMana();
		const float NewMana = (RestoreAmount > 0.f) ? FMath::Min(VorherMana + RestoreAmount, AS->GetMaxMana()) : AS->GetMaxMana();
		Unit->SetMana(NewMana);
		TrankMeldung(Unit, TEXT("Energie"), FString::Printf(
			TEXT("Mana %.0f -> %.0f (gewuenscht %.0f, Max %.0f, Betrag %.0f)"),
			VorherMana, AS->GetMana(), NewMana, AS->GetMaxMana(), RestoreAmount));
	}

	return true;
}
