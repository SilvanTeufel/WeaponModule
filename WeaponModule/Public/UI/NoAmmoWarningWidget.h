// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NoAmmoWarningWidget.generated.h"

class UTextBlock;

/**
 * Kurze rot blinkende Warnung, wenn die Kamera-Einheit ohne Munition feuern will.
 *
 * Aufbau bewusst zweigeteilt: das VERHALTEN (Blinken, Anzeigedauer, Text) steckt hier im Plugin,
 * das AUSSEHEN (Schriftart, Position, Groesse) im Widget-Blueprint des jeweiligen Projekts.
 * So kann AstraHelix seine ChakraPetch-Schrift verwenden und Lux seine eigene, ohne dass das
 * Plugin Content aus einem der Projekte kennt. Welche Blueprint-Klasse benutzt wird, steht in den
 * Projekteinstellungen -> Plugins -> Weapon Module Settings.
 *
 * Der Textblock heisst per Konvention "WarningText" und ist optional: fehlt er, blinkt das
 * gesamte Widget statt nur der Text.
 */
UCLASS()
class WEAPONMODULE_API UNoAmmoWarningWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Zeigt die Warnung fuer den lokalen Spieler an - oder frischt eine bereits sichtbare auf,
	 * statt eine zweite darueberzulegen (schnelles Klicken erzeugt sonst einen Stapel).
	 * Ohne konfigurierte Widget-Klasse passiert nichts (nur ein Log-Hinweis).
	 */
	static void ShowForLocalPlayer(const UObject* WorldContextObject);

	/** Anzeigedauer in Sekunden - danach entfernt sich das Widget selbst. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|UI")
	float DisplaySeconds = 3.0f;

	/** Blinkfrequenz in Hz (2.5 = zweieinhalb Mal pro Sekunde hell/dunkel). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|UI")
	float BlinkFrequency = 3.0f;

	/** Deckkraft im dunklen Teil des Blinkens - nicht 0, sonst wirkt es wie ein Flackerfehler. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|UI")
	float MinBlinkOpacity = 0.15f;

	/** Farbe des Warntextes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|UI")
	FLinearColor WarningColor = FLinearColor(1.0f, 0.12f, 0.12f, 1.0f);

	/** Setzt die Anzeigedauer zurueck, wenn die Warnung erneut ausgeloest wird. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|UI")
	void RestartWarning();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional: fehlt der Textblock, blinkt das ganze Widget. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> WarningText;

private:
	float ElapsedSeconds = 0.0f;
};
