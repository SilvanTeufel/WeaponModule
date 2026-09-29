// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/WeaponHUDWidget.h"
#include "Components/PanelWidget.h"
#include "Layout/Margin.h"
#include "WeaponSelectionHUDWidget.generated.h"

class ACustomControllerBase;

/**
 * 
 */
UCLASS()
class WEAPONMODULE_API UWeaponSelectionHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;
	virtual void SynchronizeProperties() override;

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void InitWidget(ACustomControllerBase* InController);

	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UWeaponHUDWidget> WeaponHUDWidgetClass;

	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UWeaponTalentWidget> WeaponTalentWidgetClass;

	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UWeaponEffectTalentWidget> WeaponEffectTalentWidgetClass;

	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UEffectAreaTalentWidget> WeaponEffectAreaTalentWidgetClass;

	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UCrowdControlTalentWidget> CrowdControlTalentWidgetClass;

	/** Optional: BP subclass of the radial talent-tree widget. If unset, the C++ UTalentTreeWidget is used. */
	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UTalentTreeWidget> TalentTreeWidgetClass;

	/** BP widget class of the RTSUnitTemplate TalentChooser (e.g. BP_TalentChooser) to embed. */
	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UTalentChooser> TalentChooserWidgetClass;

	/** Default store widget class. Opened by AWeaponStore (which may override it per-store). */
	UPROPERTY(EditAnywhere, Category = "Config")
	TSubclassOf<class UWeaponStoreWidget> StoreWidgetClass;

	UPROPERTY(EditAnywhere, Category = "Config")
	int32 MaxDisplayedUnits = 3;

	UPROPERTY(EditAnywhere, Category = "Config")
	int32 MaxColumns = 3;

	UPROPERTY(EditAnywhere, Category = "Config")
	FMargin WidgetPadding = FMargin(5.f);

	UPROPERTY(EditAnywhere, Category = "Config")
	float UpdateInterval = 0.1f;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Weapon|UI")
	ACustomControllerBase* ControllerBase;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* WeaponHUDContainer;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* WeaponTalentContainer;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* WeaponEffectTalentContainer;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* EffectAreaTalentContainer;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* CrowdControlTalentContainer;

	UPROPERTY(meta = (BindWidget))
	class UPanelWidget* TalentTreeContainer;

	UPROPERTY(meta = (BindWidget, OptionalWidget = true))
	class UPanelWidget* TalentChooserContainer;

	UPROPERTY(meta = (BindWidget, OptionalWidget = true))
	class UPanelWidget* StoreContainer;

	UPROPERTY()
	TArray<UWeaponHUDWidget*> WeaponHUDWidgets;

	UPROPERTY()
	class UWeaponTalentWidget* TalentWidgetInstance;

	UPROPERTY()
	class UWeaponEffectTalentWidget* EffectTalentWidgetInstance;

	UPROPERTY()
	class UEffectAreaTalentWidget* EffectAreaTalentWidgetInstance;

	UPROPERTY()
	class UCrowdControlTalentWidget* CrowdControlTalentWidgetInstance;

	UPROPERTY()
	class UTalentTreeWidget* TalentTreeWidgetInstance;

	UPROPERTY()
	class UTalentChooser* TalentChooserWidgetInstance;

	UPROPERTY()
	class UWeaponStoreWidget* StoreWidgetInstance;

public:
	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleTalentWidget(class AUnitBase* Unit);

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleEffectTalentWidget(class AUnitBase* Unit);

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleEffectAreaTalentWidget(class AUnitBase* Unit);

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleCrowdControlTalentWidget(class AUnitBase* Unit);

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleTalentTreeWidget(class AUnitBase* Unit);

	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void ToggleTalentChooserWidget(class AUnitBase* Unit);

	// --- Store ---
	/** Open the store widget for a unit at a specific store (called by AWeaponStore on the owning client). */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Store")
	void OpenStoreForUnit(class AUnitBase* Unit, class AWeaponStore* Store);

	/** Close the store widget if it is currently showing this unit + store (called on overlap end). */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Store")
	void CloseStoreForUnit(class AUnitBase* Unit, class AWeaponStore* Store);

	/** Toggle the store for a unit using the store it is currently standing in (WeaponComponent::CurrentStore). */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Store")
	void ToggleStoreWidget(class AUnitBase* Unit);

protected:

	void CreateHUDWidgets();
	void UpdateSelection();

	FTimerHandle UpdateTimerHandle;
};
