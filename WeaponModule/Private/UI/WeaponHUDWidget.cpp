// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "UI/WeaponHUDWidget.h"
#include "Components/Button.h"
#include "Characters/Camera/ExtendedCameraBase.h"
#include "Abilities/WeaponAttributeSet.h"
#include "Components/WeaponComponent.h"
#include "GAS/AttributeSetBase.h"
#include "AbilitySystemComponent.h"
#include "Hud/HUDBase.h"
#include "Characters/Unit/UnitBase.h"
#include "Kismet/GameplayStatics.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "UI/WeaponSelectionHUDWidget.h"
#include "Components/WeaponHUDComponent.h"

void UWeaponHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (WinConditionButton)
	{
		WinConditionButton->OnClicked.AddUniqueDynamic(this, &UWeaponHUDWidget::HandleWinConditionClicked);
	}
	if (ToggleTalentButton)
	{
		ToggleTalentButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleTalentClicked);
	}

	if (ToggleEffectTalentButton)
	{
		ToggleEffectTalentButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleEffectTalentClicked);
	}

	if (ToggleEffectAreaTalentButton)
	{
		ToggleEffectAreaTalentButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleEffectAreaTalentClicked);
	}

	if (ToggleCrowdControlTalentButton)
	{
		ToggleCrowdControlTalentButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleCrowdControlTalentClicked);
	}

	if (ToggleTalentTreeButton)
	{
		ToggleTalentTreeButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleTalentTreeClicked);
	}

	if (ToggleTalentChooserButton)
	{
		ToggleTalentChooserButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleTalentChooserClicked);
	}

	if (ToggleStoreButton)
	{
		ToggleStoreButton->OnClicked.AddDynamic(this, &UWeaponHUDWidget::OnToggleStoreClicked);
	}
}

void UWeaponHUDWidget::UpdateWidget(AUnitBase* Unit)
{
	CurrentUnit = Unit;
	if (!Unit)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	SetVisibility(ESlateVisibility::Visible);

	UAbilitySystemComponent* ASC = Unit->FindComponentByClass<UAbilitySystemComponent>();
	if (ASC)
	{
		// Update Unit Attributes
		const UAttributeSetBase* Attributes = ASC->GetSet<UAttributeSetBase>();
		if (Attributes)
		{
			float Health = Attributes->GetHealth();
			float MaxHealth = Attributes->GetMaxHealth();
			float Shield = Attributes->GetShield();
			float MaxShield = Attributes->GetMaxShield();
			float Mana = Attributes->GetMana();
			float MaxMana = Attributes->GetMaxMana();

			if (HealthBar) HealthBar->SetPercent(MaxHealth > 0 ? Health / MaxHealth : 0);
			if (HealthText) HealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Health, MaxHealth)));

			if (ShieldBar)
			{
				ShieldBar->SetPercent(MaxShield > 0 ? Shield / MaxShield : 0);
				ShieldBar->SetVisibility(MaxShield > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			}
			if (ShieldText)
			{
				ShieldText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Shield, MaxShield)));
				ShieldText->SetVisibility(MaxShield > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			}

			if (ManaBar)
			{
				ManaBar->SetPercent(MaxMana > 0 ? Mana / MaxMana : 0);
				ManaBar->SetVisibility(MaxMana > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			}
			if (ManaText)
			{
				ManaText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Mana, MaxMana)));
				ManaText->SetVisibility(MaxMana > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			}
		}

		// Update Weapon Attributes
		const UWeaponAttributeSet* WeaponAttributes = ASC->GetSet<UWeaponAttributeSet>();
		if (WeaponAttributes)
		{
			float Ammo = WeaponAttributes->GetAmmo();
			float MaxAmmo = WeaponAttributes->GetMaxAmmo();
			float Magazines = WeaponAttributes->GetAmountMagazines();
			float MaxMagazines = WeaponAttributes->GetMaxMagazines();

			if (AmmoBar) AmmoBar->SetPercent(MaxAmmo > 0 ? Ammo / MaxAmmo : 0);
			if (AmmoText) AmmoText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Ammo, MaxAmmo)));
			if (MagazinesText) MagazinesText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Magazines, MaxMagazines)));
		}
	}

	// Update Unit Icon and Name
	if (UnitIconImage && Unit->UnitIcon)
	{
		UnitIconImage->SetBrushFromTexture(Unit->UnitIcon);
	}

	if (UnitNameText)
	{
		UnitNameText->SetText(FText::FromString(Unit->Name));
	}

	if (CharacterLevelText)
	{
		CharacterLevelText->SetText(FText::FromString(FString::Printf(TEXT("Level: %d"), Unit->LevelData.CharacterLevel)));
	}

	// Update Current Weapon Info
	UWeaponComponent* WeaponComp = Unit->FindComponentByClass<UWeaponComponent>();
	if (WeaponComp)
	{
		FWeaponData CurrentWeapon = WeaponComp->GetCurrentWeaponData();
		if (WeaponNameText) WeaponNameText->SetText(FText::FromString(CurrentWeapon.WeaponName));
		if (WeaponIconImage && CurrentWeapon.WeaponIcon)
		{
			WeaponIconImage->SetBrushFromTexture(CurrentWeapon.WeaponIcon);
		}

		TArray<UImage*> IconImages = { WeaponIconImage0, WeaponIconImage1, WeaponIconImage2, WeaponIconImage3, WeaponIconImage4, WeaponIconImage5, WeaponIconImage6, WeaponIconImage7, WeaponIconImage8, WeaponIconImage9, WeaponIconImage10, WeaponIconImage11, WeaponIconImage12, WeaponIconImage13 };
		TArray<UBorder*> IconBorders = { WeaponIconBorder0, WeaponIconBorder1, WeaponIconBorder2, WeaponIconBorder3, WeaponIconBorder4, WeaponIconBorder5, WeaponIconBorder6, WeaponIconBorder7, WeaponIconBorder8, WeaponIconBorder9, WeaponIconBorder10, WeaponIconBorder11, WeaponIconBorder12, WeaponIconBorder13 };

		for (int32 i = 0; i < IconImages.Num(); ++i)
		{
			if (IconImages[i])
			{
				if (WeaponComp->AvailableWeapons.IsValidIndex(i))
				{
					IconImages[i]->SetVisibility(ESlateVisibility::Visible);
					if (WeaponComp->AvailableWeapons[i].WeaponIcon)
					{
						IconImages[i]->SetBrushFromTexture(WeaponComp->AvailableWeapons[i].WeaponIcon);
					}
				}
				else
				{
					IconImages[i]->SetVisibility(ESlateVisibility::Collapsed);
				}
			}

			if (IconBorders[i])
			{
				if (WeaponComp->AvailableWeapons.IsValidIndex(i))
				{
					IconBorders[i]->SetVisibility(ESlateVisibility::Visible);
					if (i == WeaponComp->CurrentWeaponIndex)
					{
						IconBorders[i]->SetBrushColor(HighlightColor);
					}
					else
					{
						IconBorders[i]->SetBrushColor(DefaultColor);
					}
				}
				else
				{
					IconBorders[i]->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
		}

		// Economy: Gold wallet + potion inventory (per-unit, on the WeaponComponent).
		if (GoldText) GoldText->SetText(FText::AsNumber(WeaponComp->GetGold()));
		if (HealPotionsText) HealPotionsText->SetText(FText::AsNumber(WeaponComp->GetHealPotions()));
		if (ManaPotionsText) ManaPotionsText->SetText(FText::AsNumber(WeaponComp->GetManaPotions()));

		if (EffectAreaAmount0 && WeaponComp->EffectAreas.IsValidIndex(0))
			EffectAreaAmount0->SetText(FText::AsNumber(FMath::FloorToInt(WeaponComp->EffectAreas[0].Amount)));
		if (EffectAreaAmount1 && WeaponComp->EffectAreas.IsValidIndex(1)) 
			EffectAreaAmount1->SetText(FText::AsNumber(FMath::FloorToInt(WeaponComp->EffectAreas[1].Amount)));
		if (EffectAreaAmount2 && WeaponComp->EffectAreas.IsValidIndex(2)) 
			EffectAreaAmount2->SetText(FText::AsNumber(FMath::FloorToInt(WeaponComp->EffectAreas[2].Amount)));
		if (EffectAreaAmount3 && WeaponComp->EffectAreas.IsValidIndex(3)) 
			EffectAreaAmount3->SetText(FText::AsNumber(FMath::FloorToInt(WeaponComp->EffectAreas[3].Amount)));
		if (EffectAreaAmount4 && WeaponComp->EffectAreas.IsValidIndex(4)) 
			EffectAreaAmount4->SetText(FText::AsNumber(FMath::FloorToInt(WeaponComp->EffectAreas[4].Amount)));
	}
}

void UWeaponHUDWidget::GetWeaponAttributes(float& Ammo, float& MaxAmmo, float& Magazines, float& MaxMagazines)
{
	Ammo = 0.f;
	MaxAmmo = 0.f;
	Magazines = 0.f;
	MaxMagazines = 0.f;

	UAbilitySystemComponent* ASC = GetSelectedUnitASC();
	if (ASC)
	{
		const UWeaponAttributeSet* WeaponAttributes = ASC->GetSet<UWeaponAttributeSet>();
		if (WeaponAttributes)
		{
			Ammo = WeaponAttributes->GetAmmo();
			MaxAmmo = WeaponAttributes->GetMaxAmmo();
			Magazines = WeaponAttributes->GetAmountMagazines();
			MaxMagazines = WeaponAttributes->GetMaxMagazines();
		}
	}
}

void UWeaponHUDWidget::GetUnitAttributes(float& Health, float& MaxHealth, float& Shield, float& MaxShield, float& Mana, float& MaxMana, float& Experience, float& MaxExperience)
{
	Health = 0.f;
	MaxHealth = 0.f;
	Shield = 0.f;
	MaxShield = 0.f;
	Mana = 0.f;
	MaxMana = 0.f;
	Experience = 0.f;
	MaxExperience = 0.f;

	UAbilitySystemComponent* ASC = GetSelectedUnitASC();
	if (ASC)
	{
		const UAttributeSetBase* Attributes = ASC->GetSet<UAttributeSetBase>();
		if (Attributes)
		{
			Health = Attributes->GetHealth();
			MaxHealth = Attributes->GetMaxHealth();
			Shield = Attributes->GetShield();
			MaxShield = Attributes->GetMaxShield();
			Mana = Attributes->GetMana();
			MaxMana = Attributes->GetMaxMana();
		}

		AUnitBase* Unit = Cast<AUnitBase>(ASC->GetAvatarActor());
		if (Unit)
		{
			Experience = (float)Unit->LevelData.Experience;
			// Using the logic from UnitBaseHealthBar.cpp
			MaxExperience = (float)(Unit->LevelUpData.ExperiencePerLevel * Unit->LevelData.CharacterLevel);
			if (MaxExperience <= 0) MaxExperience = 1.f; // Avoid division by zero in UI
		}
	}
}

void UWeaponHUDWidget::OnToggleTalentClicked()
{
	if (!CurrentUnit) return;

	// Strategy 1: Via registered instance in PlayerController (Safest)
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleTalentWidget(CurrentUnit);
				return;
			}
		}
	}

	// Strategy 2: Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleTalentWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleEffectTalentClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleEffectTalentWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleEffectTalentWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleEffectAreaTalentClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleEffectAreaTalentWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleEffectAreaTalentWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleCrowdControlTalentClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleCrowdControlTalentWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleCrowdControlTalentWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleTalentTreeClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleTalentTreeWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleTalentTreeWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleTalentChooserClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleTalentChooserWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleTalentChooserWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

void UWeaponHUDWidget::OnToggleStoreClicked()
{
	if (!CurrentUnit) return;

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UWeaponHUDComponent* HUDComp = PC->FindComponentByClass<UWeaponHUDComponent>())
		{
			if (HUDComp->WeaponSelectionWidgetInstance)
			{
				HUDComp->WeaponSelectionWidgetInstance->ToggleStoreWidget(CurrentUnit);
				return;
			}
		}
	}

	// Fallback - Search in the Outer hierarchy
	UObject* CurrentOuter = GetOuter();
	while (CurrentOuter)
	{
		if (UWeaponSelectionHUDWidget* SelectionWidget = Cast<UWeaponSelectionHUDWidget>(CurrentOuter))
		{
			SelectionWidget->ToggleStoreWidget(CurrentUnit);
			return;
		}
		CurrentOuter = CurrentOuter->GetOuter();
	}
}

UAbilitySystemComponent* UWeaponHUDWidget::GetSelectedUnitASC() const
{
	APlayerController* PC = GetOwningPlayer();
	if (PC && PC->GetHUD())
	{
		AHUDBase* HUD = Cast<AHUDBase>(PC->GetHUD());
		if (HUD && HUD->SelectedUnits.Num() > 0 && HUD->SelectedUnits[0])
		{
			AUnitBase* Unit = HUD->SelectedUnits[0];
			return Unit->FindComponentByClass<UAbilitySystemComponent>();
		}
	}
	return nullptr;
}


void UWeaponHUDWidget::ShowWinCondition()
{
	const APlayerController* PC = GetOwningPlayer();
	if (AExtendedCameraBase* Camera = PC ? Cast<AExtendedCameraBase>(PC->GetPawn()) : nullptr)
	{
		Camera->ShowWinConditionWidget(WinConditionDisplaySeconds);
	}
}

void UWeaponHUDWidget::HandleWinConditionClicked()
{
	ShowWinCondition();
}
