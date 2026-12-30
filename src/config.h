#pragma once

struct Config
{
    // [Features]
    bool pauseMenu      = true;  // neues Pausemenü mit Stadtkarte
    bool escOpensMenu   = true;  // ESC öffnet das neue Menü statt der Beenden-Abfrage
    bool minimap        = true;  // Minimap verfügbar
    bool minimapOnStart = false;
    bool hint           = true;  // Hinweis nach Spielstart
    bool gps            = true;  // Route zum Wegpunkt/Missionsziel auf den Karten
    bool gpsArrow       = true;  // blauer Richtungspfeil oben am Bildschirm
    bool missionArrow   = true;  // gelber Pfeil des Spiels zum Missionsziel
    bool redArrow       = true;  // roter Pfeil des Spiels (zweites Ziel)
    bool coverArrow     = true;  // Pfeil des Spiels auf der Figur unter Brücken und Dächern
    bool waypoints      = true;  // eigene Wegpunkte
    bool twinStick      = true;  // zu Fuß mit WASD laufen und mit der Maus zielen
    bool controller     = true;  // XInput- und DirectInput-Controller
    int  vibration      = 70;    // Stärke der Controller-Vibration in Prozent, 0 = aus
    bool alwaysAim      = false; // Twin-Stick: immer zum Fadenkreuz schauen, seitwärts laufen
    bool walkToCrosshair = false; // Twin-Stick: W läuft zum Fadenkreuz statt im Bild nach oben
    bool showCrosshair  = true;  // Fadenkreuz zeichnen (zielen geht auch ohne)
    int  crosshairDot   = 0;     // draw as a dot instead: 0 off, 1 2x2 pixels, 2 4x4 pixels
    int  crosshairColor = 0;     // 0 white, 1 yellow, 2 green, 3 cyan, 4 pink
    bool wasdDriving    = true;  // Twin-Stick: auch im Auto mit WASD fahren
    bool tankTurret     = false; // Panzerturm folgt dem Fadenkreuz bzw. dem rechten Stick
    bool portraitColors = true;  // Spielfigur passend zum Portrait einfärben
    bool pois           = true;  // Lackierereien, Bombenläden und Autokräne auf der Karte
    int  missions       = 0;     // offene Missionsstarts auf der Karte: 0 aus, 1 Telefone und Autos, 2 auch Kill Frenzies
    bool hearts         = true;  // Lebensenergie als Herzen unter dem Punktestand

    // [Gameplay]
    bool keepMultiplier = true;  // Multiplikator bei Verhaftung nicht halbieren
    bool noTreeCollision = true; // Bäume, Laternen, Pfosten und Schildermasten halten Fahrzeuge nicht mehr auf
    int  steerAssist    = 2;     // Lenkhilfe: Wagen auf die Straßenrichtung ausrichten (0 aus, 1 leicht, 2 mittel, 3 stark)
    bool trams          = true;  // Straßenbahnen in San Andreas fahren lassen (das Spiel hat sie abgeschaltet)
    bool firebomb       = true;  // gestrichene Brandbombe: Kisten, Waffenwechsel, Wurf
    bool helicopter     = true;  // gestrichener Hubschrauber: an vier Plätzen je Stadt abgestellt, fliegt
    bool driveBy        = false; // Drive-by aus GTA London: im Fahrzeug schräg nach vorn schießen
    int  wantedDecay    = 0;     // Fahndung baut sich ab: 0 aus, 1 nur Stufe 1, 2 alle Stufen
    int  wantedDecaySeconds = 30; // Sekunden ohne Straftat und Verfolger je Stufe
    int  extraMissionTime = 0;   // Sekunden mehr für jeden Countdown einer Mission (0 = wie im Spiel)
    bool quickRetry     = true;  // nach gescheiterter Mission ohne lange Wartezeit neu versuchen
    bool allCharacters  = true;  // Frauen im Hauptmenü auch in nicht-englischen Versionen wählbar
    bool extinguish     = true;  // brennend mit der Sprungtaste am Boden wälzen und löschen
    bool autosave       = true;  // nach jeder geschafften Mission automatisch speichern
    int  pistolDamage     = 35;  // Prozent der Lebensenergie je Pistolenkugel auf die Spielfigur (100 = tödlich wie im Original)
    int  machineGunDamage = 20;  // ebenso je Kugel aus der Maschinenpistole
    int  punchDamage      = 10;  // Prozent je Faustschlag, für jede getroffene Figur (0 = kein Schaden wie im Original)

    // [Camera]
    bool camera              = true; // Kamera mit Maus/rechtem Stick verschieben
    bool cameraMouseVehicle  = true; // auch im Fahrzeug mit der Maus
    int  cameraRangeFoot     = 50;   // höchstens so viel Prozent der halben Bildgröße
    int  cameraRangeVehicle  = 60;
    int  cameraDeadZone      = 40;   // Prozent: innerer Bereich, in dem die Maus nichts verschiebt
    bool cameraSteady        = true; // custom smooth camera follow instead of the vanilla camera
    bool smoothFrames        = true; // draw in-between frames between game steps
    int  maxFps              = 0;    // frame rate limit for smooth motion, 0 = screen refresh rate
    int  tilt                = 0;    // Kippkamera wie in Chinatown Wars: 0 aus, 1 im Fahrzeug, 2 immer
    int  tiltAngle           = 35;   // Neigung in Grad
    bool tiltRotate          = true; // im Fahrzeug dreht sich das Bild mit (Fahrtrichtung oben)
    int  vehicleView         = 100;  // camera distance in vehicles, percent of the game's view
    int  footView            = 100;  // camera distance on foot, percent of the game's view
    int  trafficRange        = 100;  // Prozent: Sichtbereich, außerhalb dessen Verkehr entsteht und verschwindet

    // [Keys]
    int mapKey          = 'M';
    int minimapKey      = 'N';
    int consoleKey      = 0x79;   // F10, Archipelago console
    int moveUpKey       = 'W';
    int moveLeftKey     = 'A';
    int moveDownKey     = 'S';
    int moveRightKey    = 'D';
    int enterExitKey    = 'F';
    int prevWeaponKey   = 'Q';     // zusätzlich zu den Tasten aus den Spieleinstellungen und dem Mausrad
    int nextWeaponKey   = 'E';
    // Archipelago stock: pistol, machine gun, rocket launcher, flamethrower, armour, jail card, bribe, extra life
    int deployKeys[8]   = { '1', '2', '3', '4', '5', '6', '7', '8' };

    // [PlayerColors] Farbvariante der Spielfigur je Charakter (0 = wie im Original)
    int playerColors[8] = { 0, 1, 31, 35, 40, 44, 0, 50 };

    // [Language]
    wchar_t language[16] = L"auto"; // auto = Sprache des Spiels, sonst de/en/fr/it

    // [Map]
    int  mapStyle       = 0;     // 0 Texturen, 1 Schema
    int  minimapCorner  = 0;     // 0 unten links, 1 unten rechts, 2 oben links, 3 oben rechts
    int  minimapSize    = 26;    // Durchmesser in Prozent der Bildhöhe
    int  minimapZoom    = 100;   // 100 = 30 Blöcke im Durchmesser, 200 = halb so viele
    bool pauseGame      = true;

    // [Display]
    bool frameBuffer    = true;  // Bilder im Arbeitsspeicher fertigstellen, wo der Bildspeicher langsam zu lesen ist
    bool scaleMenu      = true;  // Hauptmenü vergrößern, wo das Spiel es klein in eine Ecke zeichnet
    int  lowColor       = 0;     // 8-Bit-Grafik der DOS-Fassung: 0 aus, 1 an, 2 dazu grobe Pixel, 3 sehr grobe
    int  smoothTextures = 0;     // Texturen und Sprites weich zeichnen wie in GTA2: 0 aus, 1 an, 2 stark
    int  hudScale       = 0;     // HUD des Spiels vergrößern: 0 automatisch nach Bildhöhe, 1 wie im Spiel, 2..4 Faktor

    // [Heading]
    bool showHeading    = true;  // Blickrichtung am Spielermarker
    int  headingOffset  = 0;     // zusätzliche Korrektur für den Winkel aus dem Spiel (0..1023)
    bool headingCcw     = true;  // Spielwinkel wächst gegen den Uhrzeigersinn

    // [Debug]
    bool log            = true;
    bool showInfo       = false;
};

extern Config g_cfg;

void LoadConfig(const wchar_t* iniPath);
// Einen geänderten Wert aus g_cfg (Adresse des Felds) in die INI zurückschreiben
bool SaveConfigValue(const void* value);
