// Synkglyfens sex ikoner i namnlisten (syncBtn i huvudfönstret), ritade med GlazeUI:s ikonmotor.
// Formen är standardikonen Syncs två bågar med pilspetsar. Färgen visar läget och märket
// i mitten (andra lagret) visar vad som saknas eller är fel. Ikonerna hämtas med
// glaze::drawnIcon("PoleMate…"). De ligger i app-målet (inte i ett statiskt bibliotek),
// så registreringen följer med in i kalkyl.exe.

#include <glaze/glaze.h>

// De två bågarna med pilspetsar, 24 x 24 som Sync i ramverket.
#define KALKYL_PM_BAGAR "A 12 12 7 180 360 M 16.5 9.5 L 19 12 L 21.5 9.5 A 12 12 7 0 180 M 2.5 14.5 L 5 12 L 7.5 14.5"

// Ingen kontakt med PoleMate: grå bågar med ett snedstreck över (strecket i textens färg).
GLAZE_REGISTER_ICON("PoleMateOff",
                    KALKYL_PM_BAGAR " | M 4.5 19.5 L 19.5 4.5",
                    "all deep paper | all ink")

// PoleMate är igång men Kalkyl är inte kopplat: blå bågar med ett grönt plus.
GLAZE_REGISTER_ICON("PoleMateUnlinked",
                    KALKYL_PM_BAGAR " | M 12 8.5 V 15.5 M 8.5 12 H 15.5",
                    "all blue | all green")

// Fel projekt öppet i PoleMate: blå bågar med en gul varningstriangel och ett utropstecken.
// Triangeln är fylld (F) i gult, konturen och utropstecknet i textens färg, och lagrets
// kontrastkrav är släppt (contrast 1) så att gulan behåller sin färg.
GLAZE_REGISTER_ICON("PoleMateWrong",
                    KALKYL_PM_BAGAR " | M 12 8 L 16.5 16 H 7.5 Z M 12 10.8 V 13.2 M 12 14.6 V 14.9",
                    "all blue | contrast 1 amber F M 12 8 L 16.5 16 H 7.5 Z all ink")

// Kopplat och synkat: gröna bågar.
GLAZE_REGISTER_ICON("PoleMateOk",
                    KALKYL_PM_BAGAR,
                    "all green")

// En synk pågår eller väntar: blå bågar.
GLAZE_REGISTER_ICON("PoleMateBusy",
                    KALKYL_PM_BAGAR,
                    "all blue")

// Ett fel hindrar synken: blå bågar med en röd punkt (kontrastkravet släppt som ovan).
GLAZE_REGISTER_ICON("PoleMateProblem",
                    KALKYL_PM_BAGAR " | D 12 12 3",
                    "all blue | contrast 1 all red D 12 12 3")
