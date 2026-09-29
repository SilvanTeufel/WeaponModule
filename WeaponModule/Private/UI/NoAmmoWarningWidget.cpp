// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#include "UI/NoAmmoWarningWidget.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/WeaponModuleSettings.h"

void UNoAmmoWarningWidget::ShowForLocalPlayer(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return;
	}

	APlayerController* LocalController = nullptr;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* Candidate = It->Get())
		{
			if (Candidate->IsLocalController())
			{
				LocalController = Candidate;
				break;
			}
		}
	}

	if (!LocalController)
	{
		return;
	}

	const UWeaponModuleSettings* Settings = GetDefault<UWeaponModuleSettings>();
	if (!Settings || Settings->NoAmmoWarningWidgetClass.IsNull())
	{
		// Kein Fehler: Projekte ohne konfiguriertes Widget bekommen einfach keine Warnung.
		UE_LOG(LogTemp, Verbose, TEXT("[WeaponModule] NoAmmoWarning: keine Widget-Klasse in den Weapon Module Settings hinterlegt."));
		return;
	}

	TSubclassOf<UUserWidget> WidgetClass = Settings->NoAmmoWarningWidgetClass.LoadSynchronous();
	if (!WidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[WeaponModule] NoAmmoWarning: Widget-Klasse '%s' liess sich nicht laden."),
			*Settings->NoAmmoWarningWidgetClass.ToString());
		return;
	}

	// Laeuft die Warnung schon, nur die Uhr zurueckstellen. Sonst stapeln sich bei
	// mehrfachem Feuern mehrere Kopien uebereinander und das Blinken sieht zerrissen aus.
	TArray<UUserWidget*> Vorhandene;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(LocalController, Vorhandene, UNoAmmoWarningWidget::StaticClass(), false);
	for (UUserWidget* Widget : Vorhandene)
	{
		if (UNoAmmoWarningWidget* Warnung = Cast<UNoAmmoWarningWidget>(Widget))
		{
			if (Warnung->IsInViewport())
			{
				Warnung->RestartWarning();
				return;
			}
		}
	}

	if (UUserWidget* Neu = CreateWidget<UUserWidget>(LocalController, WidgetClass))
	{
		if (UNoAmmoWarningWidget* Warnung = Cast<UNoAmmoWarningWidget>(Neu))
		{
			Warnung->DisplaySeconds = FMath::Max(0.1f, Settings->NoAmmoWarningSeconds);
		}
		Neu->AddToViewport(Settings->NoAmmoWarningZOrder);
	}
}

void UNoAmmoWarningWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ElapsedSeconds = 0.0f;

	if (WarningText)
	{
		WarningText->SetColorAndOpacity(FSlateColor(WarningColor));

		// Den Wortlaut nur setzen, wenn er in den Einstellungen steht. Bleibt das Feld leer,
		// gilt der im Widget-Blueprint gepflegte Text - dort laesst er sich uebersetzen.
		const UWeaponModuleSettings* Settings = GetDefault<UWeaponModuleSettings>();
		if (Settings && !Settings->NoAmmoWarningMessage.IsEmpty())
		{
			WarningText->SetText(Settings->NoAmmoWarningMessage);
		}
	}
}

void UNoAmmoWarningWidget::RestartWarning()
{
	ElapsedSeconds = 0.0f;
}

void UNoAmmoWarningWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ElapsedSeconds += InDeltaTime;

	if (ElapsedSeconds >= DisplaySeconds)
	{
		RemoveFromParent();
		return;
	}

	// Sinus statt hartem An/Aus: das Auge liest ein Pulsieren als Warnung, ein hartes
	// Blinken eher als Darstellungsfehler.
	const float Puls = 0.5f * (1.0f + FMath::Sin(ElapsedSeconds * BlinkFrequency * 2.0f * PI));
	const float Deckkraft = FMath::Lerp(FMath::Clamp(MinBlinkOpacity, 0.0f, 1.0f), 1.0f, Puls);

	if (WarningText)
	{
		FLinearColor Farbe = WarningColor;
		Farbe.A = Deckkraft;
		WarningText->SetColorAndOpacity(FSlateColor(Farbe));
	}
	else
	{
		SetRenderOpacity(Deckkraft);
	}
}
