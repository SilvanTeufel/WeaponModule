// Copyright 2026 Silvan Teufel / Teufel-Engineering.com All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/DataTable.h"
#include "WeaponModuleSettings.generated.h"

class UUserWidget;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Weapon Module Settings"))
class WEAPONMODULE_API UWeaponModuleSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    // ============================================================================================
    // Warnung bei leerem Magazin
    //
    // Die Klasse steht als weiche Referenz hier, damit das Plugin ohne Content beider Projekte
    // baut: AstraHelix und Lux zeigen jeweils ihr eigenes Widget mit ihrer eigenen Schriftart.
    // Ist nichts gesetzt, erscheint schlicht keine Warnung.
    // ============================================================================================

    /** Widget-Blueprint (Kind von UNoAmmoWarningWidget), das die Warnung darstellt. */
    UPROPERTY(Config, EditAnywhere, Category = "Ammo Warning", meta = (MetaClass = "/Script/WeaponModule.NoAmmoWarningWidget", AllowedClasses = "/Script/Engine.UserWidget"))
    TSoftClassPtr<UUserWidget> NoAmmoWarningWidgetClass;

    /** Wie lange die Warnung stehen bleibt. */
    UPROPERTY(Config, EditAnywhere, Category = "Ammo Warning", meta = (ClampMin = "0.1", UIMin = "0.5", UIMax = "10.0"))
    float NoAmmoWarningSeconds = 3.0f;

    /** Zeichenreihenfolge im Viewport - hoch genug, um ueber dem uebrigen HUD zu liegen. */
    UPROPERTY(Config, EditAnywhere, Category = "Ammo Warning")
    int32 NoAmmoWarningZOrder = 100;

    /**
     * Wortlaut der Warnung. Leer lassen, wenn der Text im Widget-Blueprint gepflegt
     * (und dort uebersetzt) werden soll.
     */
    UPROPERTY(Config, EditAnywhere, Category = "Ammo Warning")
    FText NoAmmoWarningMessage = NSLOCTEXT("WeaponModule", "NoAmmoWarning", "OUT OF AMMO - RELOAD");

    // ============================================================================================
    // Camps (UMassWeaponSpawnProcessor)
    //
    // Ein Camp erwacht, sobald ein Gegner naeher als CampActivationRadius am Wegpunkt ist, und
    // verschwindet wieder, sobald keiner mehr innerhalb von CampActivationRadius +
    // CampDespawnExtraRadius ist.
    //
    // Der zweite Wert IST die Hysterese. Er stand fruher bei 200 - bei einem Aktivierungsradius
    // von 5000 also 4 Prozent. Wer sich zweihundert Einheiten vom Rand wegbewegte, liess das
    // ganze Camp verschwinden; ein Schritt zurueck liess es neu entstehen. Das kostet nicht nur
    // Atmosphaere, es setzt die Einheiten auch jedes Mal neu auf (frische Attribute, frische
    // Position).
    //
    // Zur Groessenordnung: die Kamera steht standardmaessig 1500 ueber der Spielfigur und laesst
    // sich bis 10000 herauszoomen (CameraBase::CameraDistanceToCharacter bzw. ZoomOutPosition).
    // Ein Aktivierungsradius unterhalb dieser Zoomweite laesst Camps im Bild aufpoppen - deshalb
    // liegt der Standard darueber.
    // ============================================================================================

    /** Entfernung, ab der ein Camp seine Einheiten spawnt. Sollte ueber der maximalen Zoomweite liegen. */
    UPROPERTY(Config, EditAnywhere, Category = "Camps", meta = (ClampMin = "500.0", UIMin = "2000.0", UIMax = "30000.0"))
    float CampActivationRadius = 12000.f;

    /** Zusatzabstand fuer das Despawnen - das ist die Hysterese zwischen Erwachen und Verschwinden. */
    UPROPERTY(Config, EditAnywhere, Category = "Camps", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "20000.0"))
    float CampDespawnExtraRadius = 8000.f;

    /** Wie oft die Camps geprueft werden (Sekunden). Groesser = weniger Last, traegeres Erwachen. */
    UPROPERTY(Config, EditAnywhere, Category = "Camps", meta = (ClampMin = "0.05", UIMin = "0.1", UIMax = "5.0"))
    float CampCheckInterval = 1.0f;
};
